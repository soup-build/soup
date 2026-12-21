// <copyright file="linux-monitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "linux-system-access-monitor.h"
#include "linux-system-logger-monitor.h"
#include "linux-system-monitor-fork.h"
#include "linux-trace-event-listener.h"

namespace Monitor::Linux {
	/// <summary>
	/// A Linux platform specific process executable using system
	/// </summary>
	export class LinuxMonitorProcess : public Opal::System::IProcess {
	private:
		// Input
		Path m_executable;
		std::vector<std::string> m_arguments;
		Path m_workingDirectory;
		LinuxTraceEventListener m_eventListener;
		bool m_partialMonitor;

		// Runtime
		pid_t m_processId;
		int m_stdOutReadHandle;
		int m_stdErrReadHandle;

		// Result
		bool m_isFinished;
		std::stringstream m_stdOut;
		std::stringstream m_stdErr;
		std::atomic<bool> m_stopOutputReader;
		int m_exitCode;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='LinuxMonitorProcess'/> class.
		/// </summary>
		LinuxMonitorProcess(
			const Path &executable,
			std::vector<std::string> arguments,
			const Path &workingDirectory,
			std::shared_ptr<ISystemAccessMonitor> monitor,
			bool partialMonitor)
			: m_executable(executable),
			  m_arguments(std::move(arguments)),
			  m_workingDirectory(workingDirectory),
#ifdef TRACE_DETOUR_SERVER
			  m_eventListener(
				  std::make_shared<LinuxSystemMonitorFork>(
					  std::make_shared<LinuxSystemLoggerMonitor>(std::cout),
					  std::make_shared<LinuxSystemAccessMonitor>(std::move(monitor)))),
#else
			  m_eventListener(std::make_shared<LinuxSystemAccessMonitor>(std::move(monitor))),
#endif
			  m_partialMonitor(partialMonitor),
			  m_processId(),
			  m_stdOutReadHandle(),
			  m_stdErrReadHandle(),
			  m_isFinished(false),
			  m_stopOutputReader(false),
			  m_exitCode(-1) {
		}

		/// <summary>
		/// Execute a process for the provided
		/// </summary>
		void Start() override final {
			// Create a pipe to send stdout to parent
			int stdOutPipe[2];
			if (pipe2(stdOutPipe, 0) < 0)
				throw std::runtime_error("Failed to create stdOutPipe");

			// Create a pipe to send stderr to parent
			int stdErrPipe[2];
			if (pipe2(stdErrPipe, 0) < 0)
				throw std::runtime_error("Failed to create stdErrPipe");

			// Create a child process
			DebugTrace("Fork");
			pid_t processId = fork();
			if (processId == 0) {
				SetupChildProcess(stdOutPipe, stdErrPipe);
			} else {
				// Parent process still
				DebugTrace("Parent");

				m_processId = processId;

				// Close our handle on the write end
				close(stdOutPipe[1]);
				close(stdErrPipe[1]);
				m_stdOutReadHandle = stdOutPipe[0];
				m_stdErrReadHandle = stdErrPipe[0];

				// Only the read ends are non-blocking, the child keeps normal blocking writes
				// and a dedicated thread drains both streams so a chatty child can never
				// fill a pipe and stall while we are waiting on trace events
				SetNonBlocking(m_stdOutReadHandle);
				SetNonBlocking(m_stdErrReadHandle);
				m_stopOutputReader = false;
				auto outputReader = std::thread([this]() { OutputReaderThread(); });

				try {
					WorkerThread();
				} catch (...) {
					m_stopOutputReader = true;
					outputReader.join();
					throw;
				}

				m_stopOutputReader = true;
				outputReader.join();

				DebugTrace("Parent done");
			}
		}

		/// <summary>
		/// Wait for the process to exit
		/// </summary>
		void WaitForExit() override final {
			// The output reader thread has already drained both streams
			close(m_stdOutReadHandle);
			close(m_stdErrReadHandle);

			m_isFinished = true;
		}

		/// <summary>
		/// Get the exit code
		/// </summary>
		int GetExitCode() override final {
			if (!m_isFinished)
				throw std::runtime_error("Process has not finished.");
			return m_exitCode;
		}

		/// <summary>
		/// Get the standard output
		/// </summary>
		std::string GetStandardOutput() override final {
			if (!m_isFinished)
				throw std::runtime_error("Process has not finished.");
			return m_stdOut.str();
		}

		/// <summary>
		/// Get the standard error output
		/// </summary>
		std::string GetStandardError() override final {
			if (!m_isFinished)
				throw std::runtime_error("Process has not finished.");
			return m_stdErr.str();
		}

	private:
		static void SetNonBlocking(int handle) {
			int flags = fcntl(handle, F_GETFL, 0);
			if (flags < 0 || fcntl(handle, F_SETFL, flags | O_NONBLOCK) < 0)
				throw std::runtime_error("Failed to set pipe non-blocking");
		}

		/// <summary>
		/// Drain stdout and stderr of the child until both are closed, or until the
		/// trace loop has finished and there is nothing left to read
		/// </summary>
		void OutputReaderThread() {
			const int BufferSize = 4096;
			char buffer[BufferSize];
			int handles[2] = {m_stdOutReadHandle, m_stdErrReadHandle};
			std::stringstream *streams[2] = {&m_stdOut, &m_stdErr};
			bool isOpen[2] = {true, true};

			while (isOpen[0] || isOpen[1]) {
				bool stopping = m_stopOutputReader.load();

				struct pollfd descriptors[2];
				for (int i = 0; i < 2; i++) {
					descriptors[i].fd = isOpen[i] ? handles[i] : -1;
					descriptors[i].events = POLLIN;
					descriptors[i].revents = 0;
				}

				int ready = poll(descriptors, 2, stopping ? 0 : 20);
				if (ready < 0) {
					if (errno == EINTR)
						continue;
					break;
				}

				bool readAny = false;
				for (int i = 0; i < 2; i++) {
					if ((descriptors[i].revents & (POLLIN | POLLHUP | POLLERR)) == 0)
						continue;

					auto count = read(handles[i], buffer, BufferSize);
					if (count > 0) {
						*streams[i] << std::string_view(buffer, count);
						readAny = true;
					} else if (count == 0) {
						isOpen[i] = false;
					} else if (errno != EAGAIN && errno != EINTR) {
						isOpen[i] = false;
					}
				}

				// Once the main process has exited stop as soon as the pipes are empty,
				// a lingering child may still hold the write ends open
				if (stopping && !readAny)
					break;
			}
		}

		void SetupChildProcess(int stdOutPipe[2], int stdErrPipe[2]) {
			try {
				// We are the child process
				DebugTrace("Child");

				// Close the read pipe
				close(stdOutPipe[0]);
				close(stdErrPipe[0]);

				// Set current working directory that will be inherited by the child process
				if (chdir(m_workingDirectory.ToString().c_str()) == -1)
					throw std::runtime_error("Failed to set working directory");

				// Redirect stdout to the pipe write
				if (dup2(stdOutPipe[1], STDOUT_FILENO) != STDOUT_FILENO)
					throw std::runtime_error("dup2 error to stdout");

				// Redirect stderr to the pipe write
				if (dup2(stdErrPipe[1], STDERR_FILENO) != STDERR_FILENO)
					throw std::runtime_error("dup2 error to stderr");

				// Close our handle on the write end
				close(stdOutPipe[1]);
				close(stdErrPipe[1]);

				auto environment = std::vector<std::string>();

				environment.push_back("HOME=/");
				environment.push_back("USER=user1");
				environment.push_back("PATH=/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin");

				scmp_filter_ctx ctx;
				try {
					scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_ALLOW);
					if (ctx == NULL)
						throw std::runtime_error("seccomp_init failed");

					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(open), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(openat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(openat2), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(creat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(link), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(linkat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(rename), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(renameat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(renameat2), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(unlink), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(mkdir), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(mkdirat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(rmdir), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(fork), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(vfork), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(clone), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(clone3), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");
					// TODO: Allow first execve when the parent has not connected yet to allow it
					// Maybe try to filter to the known exe and only allow that and trace others
					// https://lore.kernel.org/lkml/20201029075841.GB29881@ircssh-2.c.rugged-nimbus-611.internal/T/
					// if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(execve), 0) < 0)
					// 	throw std::runtime_error("seccomp_rule_add failed");
					if (seccomp_rule_add(ctx, SCMP_ACT_TRACE(1), SCMP_SYS(execveat), 0) < 0)
						throw std::runtime_error("seccomp_rule_add failed");

					if (seccomp_load(ctx) < 0)
						throw std::runtime_error("seccomp_load failed");

					seccomp_release(ctx);
				} catch (const std::exception &e) {
					// Ensure we cleanup nicely
					seccomp_release(ctx);
					throw;
				}

				ptrace(PTRACE_TRACEME, 0, 0, 0);

				std::vector<const char *> arguments;
				arguments.push_back(m_executable.ToString().c_str());
				for (auto &argument : m_arguments)
					arguments.push_back(argument.c_str());
				arguments.push_back(nullptr);

				auto environmentArray = std::vector<const char *>();
				for (auto &value : environment)
					environmentArray.push_back(value.c_str());
				environmentArray.push_back(nullptr);

				// Replace runtime with child program
				DebugTrace("child exec");
				auto result = execve(
					m_executable.ToString().c_str(),
					const_cast<char **>(arguments.data()),
					const_cast<char **>(environmentArray.data()));
				if (result == -1)
					throw std::runtime_error("Failed to start child");
			} catch (const std::exception &e) {
				std::cerr << e.what() << '\n';
				exit(1234);
			}

			// Running in other program now
		}

		/// <summary>
		/// The main entry point for the worker thread that will monitor incoming messages from all
		/// client connections.
		/// </summary>

		struct ProcessTraceState {
			pid_t ProcessId;
			bool IsRunning;
			bool InSystemCall;
		};

		ProcessTraceState &InitializeProcess(
			std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			activeProcesses.push_back(
				{
					processId,
					true,
					false,
				});

			return activeProcesses.at(activeProcesses.size() - 1);
		}

		bool HasProcess(std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			auto result = std::find_if(
				activeProcesses.begin(),
				activeProcesses.end(),
				[processId](const ProcessTraceState &value) {
					return value.ProcessId == processId;
				});

			return result != activeProcesses.end();
		}

		ProcessTraceState &FindProcess(
			std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			auto result = std::find_if(
				activeProcesses.begin(),
				activeProcesses.end(),
				[processId](const ProcessTraceState &value) {
					return value.ProcessId == processId;
				});

			if (result == activeProcesses.end()) {
				throw std::runtime_error("Missing process trace state");
			} else {
				return *result;
			}
		}

		void WorkerThread() {
			Log::Diag("WorkerThread Start");

			auto activeProcesses = std::vector<ProcessTraceState>();
			InitializeProcess(activeProcesses, m_processId);

			// Wait for the first notification from the child
			int status;
			auto currentProcessId = waitpid(m_processId, &status, 0);
			DebugTrace("WaitPID:", currentProcessId);
			if (currentProcessId == -1)
				throw std::runtime_error("Wait failed");

			// Enable SecComp filtering
			unsigned int ptraceOptions =
				// Make it easier to track our SIGTRAP events
				PTRACE_O_TRACESYSGOOD |
				// Trace Secure Compute
				PTRACE_O_TRACESECCOMP |
				// Auto attach to children
				PTRACE_O_TRACECLONE | PTRACE_O_TRACEFORK | PTRACE_O_TRACEVFORK |
				// Prevent children from running beyond our lifetime
				PTRACE_O_EXITKILL |
				// Monitor execve
				PTRACE_O_TRACEEXEC |
				// Monitor child exit
				PTRACE_O_TRACEEXIT;

			if (ptrace(PTRACE_SETOPTIONS, m_processId, 0, ptraceOptions) < 0)
				throw std::runtime_error(std::format("ptrace PTRACE_SETOPTIONS failed {0}", errno));
			if (ptrace(PTRACE_CONT, m_processId, 0, 0) < 0)
				throw std::runtime_error(std::format("ptrace PTRACE_CONT failed {0}", errno));

			int eventCount = 0;
			while (true) {
				eventCount++;
				DebugTrace("Waiting...");
				currentProcessId = waitpid(-1, &status, __WALL | __WNOTHREAD);
				int wait_errno = errno;

				DebugTrace("Wait:", currentProcessId);
				DebugTrace("Status:", status);

				if (currentProcessId == -1)
					throw std::runtime_error(std::format("Wait failed {0}", wait_errno));

				if (WIFEXITED(status)) {
					int exitCode = WEXITSTATUS(status);
					auto &currentProcess = FindProcess(activeProcesses, currentProcessId);
					currentProcess.IsRunning = false;
					if (currentProcessId == m_processId) {
						m_exitCode = exitCode;
						DebugTrace("Main exit:", m_exitCode);
						return;
					} else {
						DebugTrace("Child exit:", currentProcessId);
					}
				} else if (WIFSTOPPED(status)) {
					__ptrace_request continueRequest = PTRACE_CONT;
					int continueSignal = 0;

					auto signal = WSTOPSIG(status);
					DebugTrace("Signal:", signal);
					switch (signal) {
						case (SIGTRAP | 0x80): {
							DebugTrace("TRACESYSGOOD");

							// Complete system call
							auto &currentProcess = FindProcess(activeProcesses, currentProcessId);
							if (currentProcess.InSystemCall) {
								// Process the completed system call
								m_eventListener.ProcessSysCall(currentProcessId);
								currentProcess.InSystemCall = false;
							} else {
								throw std::runtime_error("Expected to be in a system call");
							}

							break;
						}
						case SIGTRAP: {
							auto event = (unsigned int)status >> 16;
							DebugTrace("Event:", event);

							switch (event) {
								case PTRACE_EVENT_SECCOMP: {
									DebugTrace("PTRACE_EVENT_SECCOMP");
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);

									// Ignore all messages if partial monitor is enabled
									if (!m_partialMonitor) {
										if (!currentProcess.InSystemCall) {
											// Continue to the end of the next system call
											// so we can monitor the return result
											continueRequest = PTRACE_SYSCALL;
											currentProcess.InSystemCall = true;
										} else {
											throw std::runtime_error(
												"Process was already in a system call");
										}
									}

									break;
								}
								case PTRACE_EVENT_FORK: {
									DebugTrace("PTRACE_EVENT_FORK");
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);
									if (currentProcess.InSystemCall) {
										currentProcess.InSystemCall = false;
									} else {
										throw std::runtime_error(
											"Clone expected to be in a system call");
									}

									break;
								}
								case PTRACE_EVENT_VFORK: {
									DebugTrace("PTRACE_EVENT_VFORK");
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);
									if (currentProcess.InSystemCall) {
										currentProcess.InSystemCall = false;
									} else {
										throw std::runtime_error(
											"Clone expected to be in a system call");
									}

									break;
								}
								case PTRACE_EVENT_CLONE: {
									DebugTrace("PTRACE_EVENT_CLONE");
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);
									if (currentProcess.InSystemCall) {
										currentProcess.InSystemCall = false;
									} else {
										throw std::runtime_error(
											"Clone expected to be in a system call");
									}

									break;
								}
								case PTRACE_EVENT_EXEC: {
									DebugTrace("PTRACE_EVENT_EXEC");
									break;
								}
								case PTRACE_EVENT_EXIT: {
									DebugTrace("PTRACE_EVENT_EXIT");
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);
									currentProcess.IsRunning = false;

									break;
								}
								default: {
									throw std::runtime_error(
										std::format("UNKNOWN PTRACE EVENT: {0}", event));
								}
							}

							break;
						}
						case SIGSTOP: {
							DebugTrace("SIGSTOP");

							// Check if this is the signal that a child process has started
							if (HasProcess(activeProcesses, currentProcessId)) {
								// Tracee received or was stopped by a signal
								// Restart the tracee with that signal
								continueSignal = signal;
							} else {
								// Ignore the signal and initialize the new process
								DebugTrace("Initialize Process");
								InitializeProcess(activeProcesses, currentProcessId);
							}

							break;
						}
						default: {
							DebugTrace("Unknown Signal", signal);

							// Tracee received or was stopped by a signal
							// Restart the tracee with that signal
							continueSignal = signal;

							break;
						}
					}

					DebugTrace("CONTINUE");
					if (ptrace(
							continueRequest, currentProcessId, 0, (unsigned long)continueSignal) <
						0)
						throw std::runtime_error(
							std::format("ptrace PTRACE_SYSCALL failed {0}", errno));
				} else {
					Log::Warning("WARNING: Unknown Status {0}", status);
					break;
				}
			}
		}

		void DebugTrace(std::string_view message, uint32_t value) {
#ifdef TRACE_MONITOR_HOST
			std::cout << "Monitor-HOST: " << message << " " << value << std::endl;
#endif
		}

		void DebugTrace(std::string_view message) {
#ifdef TRACE_MONITOR_HOST
			std::cout << "Monitor-HOST: " << message << std::endl;
#endif
		}
	};
}
