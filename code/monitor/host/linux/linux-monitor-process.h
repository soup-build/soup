// <copyright file="linux-monitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../imonitor-process.h"
#include "linux-system-access-monitor.h"
#include "linux-system-logger-monitor.h"
#include "linux-system-monitor-fork.h"
#include "linux-trace-event-listener.h"

namespace Monitor::Linux {
	/// <summary>
	/// A Linux platform specific process executable using system
	/// </summary>
	export class LinuxMonitorProcess : public IMonitorProcess {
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
		std::vector<LeftBehindProcess> m_leftBehindProcesses;

		// The executable name by process id, not set when it could not be identified
		std::map<pid_t, std::optional<std::string>> m_leftBehind;
		bool m_isLeftBehindIncomplete;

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
			  m_stdOutReadHandle(-1),
			  m_stdErrReadHandle(-1),
			  m_isFinished(false),
			  m_stopOutputReader(false),
			  m_exitCode(-1),
			  m_leftBehindProcesses(),
			  m_leftBehind(),
			  m_isLeftBehindIncomplete(false) {
		}

		/// <summary>
		/// Execute a process for the provided
		/// </summary>
		void Start() override final {
			// Everything the child needs is prepared before the fork. The child is a copy
			// of a multi-threaded build client: it must not allocate or throw, an
			// exception there would unwind into a second copy of the client.
			const std::string workingDirectory = m_workingDirectory.ToString();
			const std::string executable = m_executable.ToString();

			std::vector<const char *> arguments;
			arguments.reserve(m_arguments.size() + 2);
			arguments.push_back(executable.c_str());
			for (auto &argument : m_arguments)
				arguments.push_back(argument.c_str());
			arguments.push_back(nullptr);

			const char *environment[] = {
				"HOME=/",
				"USER=user1",
				"PATH=/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
				nullptr,
			};

			// The filter is built here as well, the child only has to load it
			auto filter = CreateSystemCallFilter();

			// Create a pipe to send stdout to parent
			int stdOutPipe[2];
			if (pipe2(stdOutPipe, 0) < 0)
				throw std::runtime_error("Failed to create stdOutPipe");

			// Create a pipe to send stderr to parent
			int stdErrPipe[2];
			if (pipe2(stdErrPipe, 0) < 0) {
				close(stdOutPipe[0]);
				close(stdOutPipe[1]);
				throw std::runtime_error("Failed to create stdErrPipe");
			}

			// Create a child process
			DebugTrace("Fork");
			pid_t processId = fork();
			if (processId == 0) {
				SetupChildProcess(
					stdOutPipe,
					stdErrPipe,
					workingDirectory.c_str(),
					executable.c_str(),
					arguments.data(),
					environment,
					filter.get());
			} else if (processId < 0) {
				auto error = errno;
				close(stdOutPipe[0]);
				close(stdOutPipe[1]);
				close(stdErrPipe[0]);
				close(stdErrPipe[1]);
				throw std::runtime_error(std::format("Failed to fork child process {0}", error));
			} else {
				// Parent process still
				DebugTrace("Parent");

				m_processId = processId;

				// The child has its own copy of the filter
				filter.reset();

				// Close our handle on the write end
				close(stdOutPipe[1]);
				close(stdErrPipe[1]);
				m_stdOutReadHandle = stdOutPipe[0];
				m_stdErrReadHandle = stdErrPipe[0];

				// The child is running so we need to take extra care to ensure all errors
				// perform the required cleanup so the child does not outlive this context
				auto activeProcesses = std::vector<ProcessTraceState>();
				bool mainProcessExited = false;
				std::thread outputReader;
				try {
					InitializeProcess(activeProcesses, m_processId);

					// Only the read ends are non-blocking, the child keeps normal blocking
					// writes and a dedicated thread drains both streams so a chatty child can
					// never fill a pipe and stall while we are waiting on trace events
					SetNonBlocking(m_stdOutReadHandle);
					SetNonBlocking(m_stdErrReadHandle);
					m_stopOutputReader = false;
					outputReader = std::thread([this]() { OutputReaderThread(); });

					TraceProcesses(activeProcesses, mainProcessExited);
				} catch (...) {
					StopRemainingProcesses(activeProcesses, mainProcessExited);
					StopOutputReader(outputReader);
					throw;
				}

				// The remaining processes are ended first so that they let go of the pipes
				bool stoppedAll = StopRemainingProcesses(activeProcesses, mainProcessExited);
				StopOutputReader(outputReader);

				if (!stoppedAll) {
					// A process that cannot be ended is still traced by this thread. Its
					// accesses would be recorded for every operation that runs here later
					throw std::runtime_error(
						std::format(
							"Processes of the operation could not be ended, the build cannot "
							"continue: {}",
							ToString(m_leftBehindProcesses)));
				}

				if (m_isLeftBehindIncomplete)
					throw std::runtime_error(
						"Failed to record the processes the operation left running");

				DebugTrace("Parent done");
			}
		}

		/// <summary>
		/// Wait for the process to exit
		/// </summary>
		void WaitForExit() override final {
			// Start has already traced the process to its end and drained both streams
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

		/// <summary>
		/// Get the processes the main process left running
		/// </summary>
		std::vector<LeftBehindProcess> GetLeftBehindProcesses() override final {
			if (!m_isFinished)
				throw std::runtime_error("Process has not finished.");
			return m_leftBehindProcesses;
		}

	private:
		static void SetNonBlocking(int handle) {
			int flags = fcntl(handle, F_GETFL, 0);
			if (flags < 0 || fcntl(handle, F_SETFL, flags | O_NONBLOCK) < 0)
				throw std::runtime_error("Failed to set pipe non-blocking");
		}

		/// <summary>
		/// End the output reader, when it was started, and close the read ends of the
		/// pipes. Runs on every way out of Start, so it never throws.
		/// </summary>
		void StopOutputReader(std::thread &outputReader) noexcept {
			m_stopOutputReader = true;
			if (outputReader.joinable()) {
				try {
					outputReader.join();
				} catch (...) {
				}
			}

			if (m_stdOutReadHandle != -1) {
				close(m_stdOutReadHandle);
				m_stdOutReadHandle = -1;
			}

			if (m_stdErrReadHandle != -1) {
				close(m_stdErrReadHandle);
				m_stdErrReadHandle = -1;
			}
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

		struct SystemCallFilterDeleter {
			void operator()(void *filter) const noexcept {
				seccomp_release(filter);
			}
		};

		using SystemCallFilter = std::unique_ptr<void, SystemCallFilterDeleter>;

		/// <summary>
		/// Build the filter that stops the traced program at the system calls that are
		/// recorded. It is loaded by the child, the rules are added here in the parent
		/// where a failure can still be reported as an exception.
		/// </summary>
		static SystemCallFilter CreateSystemCallFilter() {
			auto filter = SystemCallFilter(seccomp_init(SCMP_ACT_ALLOW));
			if (filter == nullptr)
				throw std::runtime_error("seccomp_init failed");

			const int tracedSystemCalls[] = {
				SCMP_SYS(open),
				SCMP_SYS(openat),
				SCMP_SYS(openat2),
				SCMP_SYS(creat),
				SCMP_SYS(link),
				SCMP_SYS(linkat),
				SCMP_SYS(symlink),
				SCMP_SYS(symlinkat),
				SCMP_SYS(rename),
				SCMP_SYS(renameat),
				SCMP_SYS(renameat2),
				SCMP_SYS(unlink),
				SCMP_SYS(unlinkat),
				SCMP_SYS(mkdir),
				SCMP_SYS(mkdirat),
				SCMP_SYS(rmdir),

				// Calls that ask about a path without opening it. fstat is left out, it
				// takes a file descriptor that was opened through a traced call.
				SCMP_SYS(stat),
				SCMP_SYS(lstat),
				SCMP_SYS(newfstatat),
				SCMP_SYS(statx),
				SCMP_SYS(access),
				SCMP_SYS(faccessat),
				SCMP_SYS(faccessat2),
				SCMP_SYS(readlink),
				SCMP_SYS(readlinkat),

				SCMP_SYS(fork),
				SCMP_SYS(vfork),
				SCMP_SYS(clone),
				SCMP_SYS(clone3),
				// TODO: Allow first execve when the parent has not connected yet to allow it
				// Maybe try to filter to the known exe and only allow that and trace others
				// https://lore.kernel.org/lkml/20201029075841.GB29881@ircssh-2.c.rugged-nimbus-611.internal/T/
				// SCMP_SYS(execve),
				SCMP_SYS(execveat),
			};
			for (auto systemCall : tracedSystemCalls) {
				if (seccomp_rule_add(filter.get(), SCMP_ACT_TRACE(1), systemCall, 0) < 0)
					throw std::runtime_error("seccomp_rule_add failed");
			}

			return filter;
		}

		/// <summary>
		/// Write text to the stderr of the forked child with nothing but write, which is
		/// safe to call between fork and exec.
		/// </summary>
		static void WriteChildError(const char *text) noexcept {
			if (text == nullptr)
				return;

			size_t size = 0;
			while (text[size] != '\0')
				size++;

			size_t written = 0;
			while (written < size) {
				auto count = write(STDERR_FILENO, text + written, size - written);
				if (count <= 0) {
					if (count < 0 && errno == EINTR)
						continue;
					break;
				}

				written += (size_t)count;
			}
		}

		/// <summary>
		/// End the forked child when the program could not be started. The message is
		/// written straight to the stderr pipe and the process ends without running the
		/// exit handlers or flushing the buffers it inherited from the build client.
		/// Only async-signal-safe calls are made: another thread of the build client may
		/// have held the locale or the allocator lock at the time of the fork, and a
		/// child that waits for it would block the parent forever.
		/// </summary>
		[[noreturn]] static void FailChildProcess(
			const char *message, const char *detail = nullptr, int error = 0) noexcept {
			WriteChildError(message);
			if (detail != nullptr) {
				WriteChildError(": ");
				WriteChildError(detail);
				if (error != 0) {
					WriteChildError(": ");

					// The description is a constant of the C library: no locale, no buffer
					const char *description = strerrordesc_np(error);
					if (description != nullptr) {
						WriteChildError(description);
					} else {
						char number[16];
						auto position = sizeof(number);
						number[--position] = '\0';
						auto value = (unsigned int)(error < 0 ? -error : error);
						do {
							number[--position] = (char)('0' + (value % 10));
							value /= 10;
						} while (value != 0 && position > 0);
						WriteChildError("error ");
						WriteChildError(number + position);
					}
				}
			}

			WriteChildError("\n");

			// The conventional exit code of a command that could not be started
			_exit(127);
		}

		/// <summary>
		/// Runs in the forked child until the program replaces it. Every string and array
		/// was built by the parent before the fork: nothing here allocates, apart from
		/// what the seccomp library does to load the filter, and nothing can throw.
		/// </summary>
		[[noreturn]] static void SetupChildProcess(
			int stdOutPipe[2],
			int stdErrPipe[2],
			const char *workingDirectory,
			const char *executable,
			const char *const *arguments,
			const char *const *environment,
			scmp_filter_ctx filter) noexcept {
			// Close the read pipe
			close(stdOutPipe[0]);
			close(stdErrPipe[0]);

			// Redirect stderr to the pipe write first so every later failure is
			// reported as output of the operation
			if (dup2(stdErrPipe[1], STDERR_FILENO) != STDERR_FILENO)
				FailChildProcess("dup2 error to stderr");

			// Redirect stdout to the pipe write
			if (dup2(stdOutPipe[1], STDOUT_FILENO) != STDOUT_FILENO)
				FailChildProcess("dup2 error to stdout");

			// Close our handle on the write end
			close(stdOutPipe[1]);
			close(stdErrPipe[1]);

			// Set current working directory that will be inherited by the child process
			if (chdir(workingDirectory) == -1)
				FailChildProcess("Failed to set working directory", workingDirectory, errno);

			if (seccomp_load(filter) < 0)
				FailChildProcess("seccomp_load failed");

			// The filter is not released, that would only free memory that the exec or
			// the exit below gives back anyway

			ptrace(PTRACE_TRACEME, 0, 0, 0);

			// Replace runtime with child program
			execve(executable, const_cast<char **>(arguments), const_cast<char **>(environment));

			// Only reached when the program could not be started
			FailChildProcess("Failed to start child", executable, errno);
		}

		/// <summary>
		/// The main entry point for the worker thread that will monitor incoming messages from all
		/// client connections.
		/// </summary>

		struct ProcessTraceState {
			pid_t ProcessId;
			bool IsRunning;
			bool InSystemCall;

			// The initial stop of the task was seen
			bool HasStarted;

			// The process has replaced the program it was forked with. Kept on the main
			// thread.
			bool HasExecuted;

			// The process was sent a signal that is meant to end it and has not called exec
			// since. Kept on the main thread.
			bool IsSignaled;

			// The task is known to the settle phase
			bool IsSettling;
		};

		ProcessTraceState &InitializeProcess(
			std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			activeProcesses.push_back(
				{
					processId,
					true,
					false,
					true,
					false,
					false,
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

		/// <summary>
		/// Forget a task that is gone so a reused id starts with clean state
		/// </summary>
		void RemoveProcess(std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			std::erase_if(activeProcesses, [processId](const ProcessTraceState &value) {
				return value.ProcessId == processId;
			});
		}

		/// <summary>
		/// What the kernel says about a task
		/// </summary>
		struct TaskStatus {
			pid_t ProcessId;
			pid_t TracerId;
			char State;
			unsigned long long PendingSignals;
			unsigned long long IgnoredSignals;
			unsigned long long CaughtSignals;

			bool IsPending(int signal) const {
				return (PendingSignals & (1ull << (signal - 1))) != 0;
			}

			bool HasExited() const {
				return State == 'Z' || State == 'X' || State == 'x';
			}

			/// <summary>
			/// The signals that were sent but not delivered yet and that end the process
			/// when they are, unless it catches them
			/// </summary>
			unsigned long long GetTerminatingSignals() const {
				auto result = PendingSignals & ~IgnoredSignals;
				for (auto signal :
					 {SIGCHLD, SIGCONT, SIGURG, SIGWINCH, SIGSTOP, SIGTSTP, SIGTTIN, SIGTTOU})
					result &= ~(1ull << (signal - 1));
				return result;
			}

			/// <summary>
			/// Check for a signal that ends the process as soon as it is delivered
			/// </summary>
			bool HasFatalSignal() const {
				return (GetTerminatingSignals() & ~CaughtSignals) != 0;
			}
		};

		/// <summary>
		/// A process that was still traced when the main process was gone
		/// </summary>
		struct RemainingProcess {
			// It was running after everything the operation did to it had taken effect
			bool WasAlive;

			// It is stopped, and in the list with the name of its program
			bool IsSettled;

			// The SIGSTOP was seen
			bool HasStopped;
		};

		using RemainingProcessMap = std::map<pid_t, RemainingProcess>;

		/// <summary>
		/// Add the new task of a fork or clone before its first stop is seen. The main
		/// process can be gone by then and nothing else would tell that there is a task.
		/// </summary>
		void AddCreatedTask(std::vector<ProcessTraceState> &activeProcesses, pid_t parentId) {
			unsigned long taskId = 0;
			if (ptrace(PTRACE_GETEVENTMSG, parentId, 0, &taskId) != 0 || taskId == 0)
				return;

			// What a shell starts in the handler of the signal that ends it, before it has
			// called exec, belongs to its end
			auto isSignaled = IsSignaled(activeProcesses, parentId);
			if (HasProcess(activeProcesses, (pid_t)taskId)) {
				FindProcess(activeProcesses, (pid_t)taskId).IsSignaled = isSignaled;
				return;
			}

			// It can have come and gone before this event was read. The id is then free,
			// or that of a process that has nothing to do with the operation.
			auto status = TryReadTaskStatus((pid_t)taskId);
			if (status.has_value() && status->TracerId == gettid()) {
				auto &process = InitializeProcess(activeProcesses, (pid_t)taskId);
				process.HasStarted = false;
				process.IsSignaled = isSignaled;
			}
		}

		/// <summary>
		/// Find out which processes the operation left running, and what they run.
		///
		/// The main process can exit while a signal it sent to a child is still on its way,
		/// and while a child it forked still runs the program of its parent. So the tasks are
		/// traced for a little longer, with everything they do still recorded:
		/// - Every process is sent a SIGSTOP. It never takes effect, the monitor sees it first
		///   and drops it. A process that gets that far without a fatal signal waiting for it
		///   was left running. One the operation killed ends instead.
		/// - A process that has not called exec since its fork goes on until it does. The
		///   handlers for signals are still those of its parent then. When it was sent a
		///   signal to end, it counts as left running only if it does not end.
		/// A process is stopped for good as soon as both are known, before the new program
		/// has run any code. Only one that never calls exec takes the whole time, it stays
		/// without a name: nothing tells it from one that is about to.
		/// </summary>
		void SettleRemainingProcesses(std::vector<ProcessTraceState> &activeProcesses) {
			auto remaining = RemainingProcessMap();
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
			while (true) {
				TrackRemainingProcesses(activeProcesses, remaining);
				auto isSettled = std::all_of(remaining.begin(), remaining.end(), [](auto &value) {
					return value.second.IsSettled;
				});
				if (isSettled || std::chrono::steady_clock::now() > deadline)
					break;

				int status;
				auto taskId = waitpid(-1, &status, __WALL | __WNOTHREAD | WNOHANG);
				if (taskId == -1) {
					if (errno == EINTR)
						continue;
					if (errno == ECHILD)
						break;
					throw std::runtime_error(std::format("Wait failed {0}", errno));
				}

				if (taskId == 0) {
					std::this_thread::sleep_for(std::chrono::microseconds(200));
					continue;
				}

				if (WIFSTOPPED(status) && WSTOPSIG(status) == SIGSTOP &&
					HasProcess(activeProcesses, taskId) &&
					FindProcess(activeProcesses, taskId).HasStarted) {
					if (!TrySettle(activeProcesses, taskId, remaining))
						ContinueTask(taskId, {PTRACE_CONT, 0});
					continue;
				}

				auto action = HandleTraceStatus(activeProcesses, taskId, status);
				if (!action.has_value()) {
					// The process is gone. One that was seen running stays in the list.
					remaining.erase(taskId);
				} else {
					// After an exec the SIGSTOP can still be on its way, it then stops the
					// new program before its first instruction
					auto isExec = WSTOPSIG(status) == SIGTRAP &&
								  ((unsigned int)status >> 16) == PTRACE_EVENT_EXEC;
					if (!isExec || !remaining[taskId].HasStopped ||
						!TrySettle(activeProcesses, taskId, remaining))
						ContinueTask(taskId, action.value());
				}
			}

			AddUnsettledProcesses(activeProcesses, remaining);
		}

		/// <summary>
		/// Send the SIGSTOP to each process that is not known yet
		/// </summary>
		void TrackRemainingProcesses(
			std::vector<ProcessTraceState> &activeProcesses, RemainingProcessMap &remaining) {
			for (auto &process : activeProcesses) {
				if (process.IsSettling || process.ProcessId == m_processId)
					continue;

				process.IsSettling = true;
				auto status = TryReadTaskStatus(process.ProcessId);
				auto processId = status.has_value() ? status->ProcessId : process.ProcessId;
				if (remaining.try_emplace(processId, RemainingProcess{false, false, false}).second)
					kill(processId, SIGSTOP);
			}
		}

		/// <summary>
		/// Keep that a process is about to receive a signal that is meant to end it
		/// </summary>
		static void SetSignaled(
			std::vector<ProcessTraceState> &activeProcesses, pid_t taskId, int signal) {
			auto status = TryReadTaskStatus(taskId);
			if (!status.has_value())
				return;

			// The signal is not pending any more once it is about to be delivered
			status->PendingSignals = 1ull << (signal - 1);
			if (status->GetTerminatingSignals() == 0)
				return;

			for (auto &process : activeProcesses) {
				if (process.ProcessId == status->ProcessId)
					process.IsSignaled = true;
			}
		}

		/// <summary>
		/// Decide about the process of a task that has seen the SIGSTOP. Returns true when
		/// everything is known about it, the task must not be continued then.
		/// </summary>
		bool TrySettle(
			std::vector<ProcessTraceState> &activeProcesses,
			pid_t taskId,
			RemainingProcessMap &remaining) {
			auto status = TryReadTaskStatus(taskId);
			if (!status.has_value())
				return false;

			auto processId = status->ProcessId;
			auto hasExecuted = HasExecuted(activeProcesses, processId);
			auto isSignaled = IsSignaled(activeProcesses, processId);
			auto &process = remaining[processId];
			process.HasStopped = true;

			auto isEnding = hasExecuted ? status->HasFatalSignal()
										: isSignaled || status->GetTerminatingSignals() != 0;
			if (!isEnding && !process.WasAlive) {
				// Left behind, whatever happens to it from here on
				process.WasAlive = true;
				m_leftBehind.try_emplace(processId, std::nullopt);
			}

			if (!process.WasAlive || !hasExecuted)
				return false;

			process.IsSettled = true;
			m_leftBehind[processId] = TryGetExecutableName(taskId);
			return true;
		}

		/// <summary>
		/// Add the processes that did not get to the SIGSTOP in time. They are stuck in the
		/// kernel, or hold back a signal that would end them.
		/// </summary>
		void AddUnsettledProcesses(
			std::vector<ProcessTraceState> &activeProcesses, RemainingProcessMap &remaining) {
			for (auto &task : activeProcesses) {
				// A task that reported its exit is on its way out already
				if (!task.IsRunning || task.ProcessId == m_processId)
					continue;

				auto status = TryReadTaskStatus(task.ProcessId);
				auto processId = status.has_value() ? status->ProcessId : task.ProcessId;
				auto process = remaining.find(processId);
				if (process != remaining.end() && process->second.WasAlive)
					continue;

				// Any other failure to read it than that it is gone says nothing about it
				auto isEnding = status.has_value()
									? status->HasExited() || status->IsPending(SIGKILL)
									: kill(task.ProcessId, 0) < 0 && errno == ESRCH;
				if (isEnding)
					continue;

				auto &name = m_leftBehind.try_emplace(processId, std::nullopt).first->second;
				if (!name.has_value() && HasExecuted(activeProcesses, processId))
					name = TryGetExecutableName(task.ProcessId);
			}
		}

		static bool HasExecuted(
			const std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			return std::any_of(
				activeProcesses.begin(),
				activeProcesses.end(),
				[processId](const ProcessTraceState &value) {
					return value.ProcessId == processId && value.HasExecuted;
				});
		}

		static bool IsSignaled(
			const std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			return std::any_of(
				activeProcesses.begin(),
				activeProcesses.end(),
				[processId](const ProcessTraceState &value) {
					return value.ProcessId == processId && value.IsSignaled;
				});
		}

		/// <summary>
		/// Add the process of a task that shows up while the remaining ones are ended. It was
		/// created in the last moment and has not run anything.
		/// </summary>
		void AddLateProcess(const std::vector<ProcessTraceState> &activeProcesses, pid_t taskId) {
			auto status = TryReadTaskStatus(taskId);
			auto processId = status.has_value() ? status->ProcessId : taskId;
			auto isThread = std::any_of(
				activeProcesses.begin(),
				activeProcesses.end(),
				[processId](const ProcessTraceState &value) {
					return value.ProcessId == processId;
				});
			if (!isThread)
				m_leftBehind.try_emplace(processId, std::nullopt);
		}

		/// <summary>
		/// Get the file name of the executable a task runs. The name in the status file is
		/// not used, it is cut off at 15 characters and the program can change it.
		/// The task id is used and not the process id, the main thread can be gone while
		/// others still run and has no executable then.
		/// </summary>
		static std::optional<std::string> TryGetExecutableName(pid_t taskId) {
			auto link = std::format("/proc/{}/exe", taskId);
			char buffer[PATH_MAX];
			auto length = readlink(link.c_str(), buffer, sizeof(buffer));
			if (length <= 0 || (size_t)length >= sizeof(buffer))
				return std::nullopt;

			auto path = std::string(buffer, (size_t)length);

			// The kernel marks an executable that was deleted or replaced, unless this is
			// the real name of the file
			constexpr std::string_view DeletedSuffix = " (deleted)";
			if (path.ends_with(DeletedSuffix)) {
				struct stat linked;
				struct stat named;
				bool isRealName = stat(link.c_str(), &linked) == 0 &&
								  stat(path.c_str(), &named) == 0 &&
								  linked.st_dev == named.st_dev && linked.st_ino == named.st_ino;
				if (!isRealName)
					path.resize(path.size() - DeletedSuffix.size());
			}

			auto name = path.substr(path.find_last_of('/') + 1);
			if (name.empty())
				return std::nullopt;
			return name;
		}

		/// <summary>
		/// Read the status of a task
		/// </summary>
		static std::optional<TaskStatus> TryReadTaskStatus(pid_t taskId) {
			auto file = fopen(std::format("/proc/{}/status", taskId).c_str(), "r");
			if (file == nullptr)
				return std::nullopt;

			auto status = TaskStatus();
			char line[256];
			while (fgets(line, sizeof(line), file) != nullptr) {
				auto value = std::string_view(line);
				if (value.starts_with("State:\t") && value.size() > 7)
					status.State = value[7];
				else if (value.starts_with("Tgid:\t"))
					status.ProcessId = (pid_t)atoi(line + 6);
				else if (value.starts_with("TracerPid:\t"))
					status.TracerId = (pid_t)atoi(line + 11);
				else if (value.starts_with("SigPnd:\t") || value.starts_with("ShdPnd:\t"))
					status.PendingSignals |= strtoull(line + 8, nullptr, 16);
				else if (value.starts_with("SigIgn:\t"))
					status.IgnoredSignals = strtoull(line + 8, nullptr, 16);
				else if (value.starts_with("SigCgt:\t"))
					status.CaughtSignals = strtoull(line + 8, nullptr, 16);
			}

			fclose(file);

			if (status.ProcessId <= 0 || status.State == '\0')
				return std::nullopt;
			return status;
		}

		/// <summary>
		/// The operation is over when its main process is gone. Anything it left behind
		/// is still traced by this thread and would be mistaken for part of the next
		/// operation that runs here, so end it and collect every remaining task.
		/// This also runs when tracing is abandoned with an error, the main process is
		/// then ended too. Never throws and gives up waiting after a while: returns false
		/// when a task could not be ended, it is then still traced by this thread.
		/// </summary>
		bool StopRemainingProcesses(
			std::vector<ProcessTraceState> &activeProcesses, bool mainProcessExited) noexcept {
			// The processes that outlived a finished operation are known by now, apart from
			// one that was created in the last moment
			auto addLateProcess = [&](pid_t taskId) noexcept {
				try {
					if (mainProcessExited)
						AddLateProcess(activeProcesses, taskId);
				} catch (...) {
					// The cleanup has to finish, the caller fails the operation after it
					m_isLeftBehindIncomplete = true;
				}
			};

			if (!mainProcessExited && m_processId > 0)
				kill(m_processId, SIGKILL);

			for (auto &process : activeProcesses) {
				if (process.ProcessId > 0 && process.ProcessId != m_processId)
					kill(process.ProcessId, SIGKILL);
			}

			// The tasks that are not collected yet. The main process is only waited for
			// when it was ended here.
			pid_t fixedRemaining[64];
			size_t remainingCount = 0;
			bool remainingOverflow = false;
			auto addRemaining = [&](pid_t taskId) noexcept {
				for (size_t i = 0; i < remainingCount; i++) {
					if (fixedRemaining[i] == taskId)
						return;
				}

				if (remainingCount < std::size(fixedRemaining))
					fixedRemaining[remainingCount++] = taskId;
				else
					remainingOverflow = true;
			};
			auto removeRemaining = [&](pid_t taskId) noexcept {
				for (size_t i = 0; i < remainingCount; i++) {
					if (fixedRemaining[i] == taskId) {
						fixedRemaining[i] = fixedRemaining[--remainingCount];
						return;
					}
				}
			};
			for (auto &process : activeProcesses) {
				if (process.ProcessId <= 0)
					continue;
				if (process.ProcessId == m_processId && mainProcessExited)
					continue;
				addRemaining(process.ProcessId);
			}

			bool gaveUp = false;
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
			int status;
			while (true) {
				auto processId = waitpid(-1, &status, __WALL | __WNOTHREAD | WNOHANG);
				if (processId == -1) {
					if (errno == EINTR)
						continue;

					// Nothing is left to collect
					break;
				}

				if (processId == 0) {
					// Killed tasks are still on their way out
					if (std::chrono::steady_clock::now() > deadline) {
						gaveUp = true;
						break;
					}

					std::this_thread::sleep_for(std::chrono::milliseconds(1));
					continue;
				}

				// A task that had not reported yet shows up stopped, end it as well. A task
				// that is already dying waits in its exit stop until it is continued.
				if (WIFSTOPPED(status)) {
					bool isExitStop = WSTOPSIG(status) == SIGTRAP &&
									  ((unsigned int)status >> 16) == PTRACE_EVENT_EXIT;
					if (!isExitStop && !HasProcess(activeProcesses, processId))
						addLateProcess(processId);
					addRemaining(processId);
					kill(processId, SIGKILL);
					ptrace(PTRACE_CONT, processId, 0, 0);
				} else {
					removeRemaining(processId);
				}
			}

			activeProcesses.clear();

			if (gaveUp) {
				// A task that does not die is stuck in the kernel. It cannot be detached
				// either, that needs a stop it no longer reaches, so the caller has to
				// stop using this thread for tracing
				try {
					auto remaining = std::string();
					for (size_t i = 0; i < remainingCount; i++) {
						if (!remaining.empty())
							remaining += ", ";
						remaining += std::to_string(fixedRemaining[i]);
					}

					Log::Warning(
						"Gave up waiting for the remaining processes of an operation to end, "
						"they are still traced: [{}]{}",
						remaining,
						remainingOverflow ? " and more" : "");
				} catch (...) {
					// Cleanup runs while an error may already be on its way out
				}
			}

			try {
				for (auto &[processId, name] : m_leftBehind)
					m_leftBehindProcesses.push_back({processId, std::move(name)});
			} catch (...) {
				m_isLeftBehindIncomplete = true;
			}

			return !gaveUp;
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
				// A thread that is killed by exit_group before it reports its initial
				// stop shows up here for the first time with an exit event, track it now
				return InitializeProcess(activeProcesses, processId);
			} else {
				return *result;
			}
		}

		void TraceProcesses(
			std::vector<ProcessTraceState> &activeProcesses, bool &mainProcessExited) {
			// Wait for the first notification from the child
			int status;
			pid_t currentProcessId;
			do {
				currentProcessId = waitpid(m_processId, &status, 0);
			} while (currentProcessId == -1 && errno == EINTR);
			DebugTrace("WaitPID:", currentProcessId);
			if (currentProcessId == -1)
				throw std::runtime_error("Wait failed");

			if (!WIFSTOPPED(status)) {
				// The child ended before it ran the program: the working directory or the
				// executable is missing. It has written the reason to stderr, report this
				// as a failed operation.
				mainProcessExited = true;
				if (WIFEXITED(status))
					m_exitCode = WEXITSTATUS(status);
				else if (WIFSIGNALED(status))
					m_exitCode = 128 + WTERMSIG(status);
				DebugTrace("Main exit before exec:", m_exitCode);
				return;
			}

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

			while (!mainProcessExited) {
				DebugTrace("Waiting...");
				currentProcessId = waitpid(-1, &status, __WALL | __WNOTHREAD);
				int wait_errno = errno;

				DebugTrace("Wait:", currentProcessId);
				DebugTrace("Status:", status);

				if (currentProcessId == -1)
					throw std::runtime_error(std::format("Wait failed {0}", wait_errno));

				auto action = HandleTraceStatus(activeProcesses, currentProcessId, status);
				if (action.has_value())
					ContinueTask(currentProcessId, action.value());
				else if (currentProcessId == m_processId)
					mainProcessExited = true;
			}

			SettleRemainingProcesses(activeProcesses);
		}

		/// <summary>
		/// How a stopped task goes on
		/// </summary>
		struct ContinueAction {
			__ptrace_request Request;
			int Signal;
		};

		void ContinueTask(pid_t taskId, ContinueAction action) {
			DebugTrace("CONTINUE");
			if (ptrace(action.Request, taskId, 0, (unsigned long)action.Signal) < 0) {
				// The tracee can be killed between the stop and the continue
				if (errno != ESRCH)
					throw std::runtime_error(
						std::format("ptrace PTRACE_SYSCALL failed {0}", errno));
			}
		}

		/// <summary>
		/// Record what a task reported. Returns how it goes on, or nothing when it is gone.
		/// </summary>
		std::optional<ContinueAction> HandleTraceStatus(
			std::vector<ProcessTraceState> &activeProcesses, pid_t currentProcessId, int status) {
			if (WIFEXITED(status)) {
				int exitCode = WEXITSTATUS(status);
				auto &currentProcess = FindProcess(activeProcesses, currentProcessId);
				currentProcess.IsRunning = false;
				if (currentProcessId == m_processId) {
					m_exitCode = exitCode;
					DebugTrace("Main exit:", m_exitCode);
				} else {
					DebugTrace("Child exit:", currentProcessId);
					RemoveProcess(activeProcesses, currentProcessId);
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
							try {
								m_eventListener.ProcessSysCall(currentProcessId);
							} catch (const TraceeGoneException &) {
								// Killed by exit_group of another thread, nothing to record
								DebugTrace("Tracee gone:", currentProcessId);
							}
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

								AddCreatedTask(activeProcesses, currentProcessId);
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

								AddCreatedTask(activeProcesses, currentProcessId);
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

								AddCreatedTask(activeProcesses, currentProcessId);
								break;
							}
							case PTRACE_EVENT_EXEC: {
								DebugTrace("PTRACE_EVENT_EXEC");

								// The task that called exec takes over the thread group id and
								// every other thread is gone, so no system call is pending
								unsigned long formerThreadId = 0;
								if (ptrace(
										PTRACE_GETEVENTMSG, currentProcessId, 0, &formerThreadId) ==
										0 &&
									(pid_t)formerThreadId != currentProcessId) {
									RemoveProcess(activeProcesses, (pid_t)formerThreadId);
								}

								// When another thread called exec the former main thread has
								// reported its exit, the id now belongs to the new program
								auto &currentProcess =
									FindProcess(activeProcesses, currentProcessId);
								currentProcess.IsRunning = true;
								currentProcess.HasExecuted = true;
								currentProcess.IsSignaled = false;
								currentProcess.InSystemCall = false;
								m_eventListener.ProcessExec(currentProcessId);
								break;
							}
							case PTRACE_EVENT_EXIT: {
								DebugTrace("PTRACE_EVENT_EXIT");
								auto &currentProcess =
									FindProcess(activeProcesses, currentProcessId);
								currentProcess.IsRunning = false;

								break;
							}
							case 0: {
								// Not a trace event, a real SIGTRAP sent to the tracee
								DebugTrace("SIGTRAP delivery");
								continueSignal = signal;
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
						if (HasProcess(activeProcesses, currentProcessId) &&
							FindProcess(activeProcesses, currentProcessId).HasStarted) {
							// Tracee received or was stopped by a signal
							// Restart the tracee with that signal
							continueSignal = signal;
						} else {
							// Ignore the signal and initialize the new process
							DebugTrace("Initialize Process");
							FindProcess(activeProcesses, currentProcessId).HasStarted = true;
						}

						break;
					}
					default: {
						DebugTrace("Unknown Signal", signal);

						// Tracee received or was stopped by a signal
						// Restart the tracee with that signal
						continueSignal = signal;
						SetSignaled(activeProcesses, currentProcessId, signal);

						break;
					}
				}

				return ContinueAction{continueRequest, continueSignal};
			} else if (WIFSIGNALED(status)) {
				auto &currentProcess = FindProcess(activeProcesses, currentProcessId);
				currentProcess.IsRunning = false;
				if (currentProcessId == m_processId) {
					// Report the conventional shell exit code for a fatal signal
					m_exitCode = 128 + WTERMSIG(status);
					DebugTrace("Main signaled:", m_exitCode);
				} else {
					DebugTrace("Child signaled:", currentProcessId);
					RemoveProcess(activeProcesses, currentProcessId);
				}
			} else {
				throw std::runtime_error(std::format("Unknown wait status {0}", status));
			}

			return std::nullopt;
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
