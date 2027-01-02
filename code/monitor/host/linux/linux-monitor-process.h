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
			  m_stdOutReadHandle(-1),
			  m_stdErrReadHandle(-1),
			  m_isFinished(false),
			  m_stopOutputReader(false),
			  m_exitCode(-1) {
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

			// The child waits on this for the parent to attach. A socket, so that writing
			// to a child that was killed is an error and not a SIGPIPE.
			int attachSocket[2];
			if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, attachSocket) < 0) {
				close(stdOutPipe[0]);
				close(stdOutPipe[1]);
				close(stdErrPipe[0]);
				close(stdErrPipe[1]);
				throw std::runtime_error("Failed to create attachSocket");
			}

			// Create a child process
			DebugTrace("Fork");
			auto parentId = getpid();
			pid_t processId = fork();
			if (processId == 0) {
				SetupChildProcess(
					parentId,
					attachSocket,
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
				close(attachSocket[0]);
				close(attachSocket[1]);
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
				close(attachSocket[1]);
				m_stdOutReadHandle = stdOutPipe[0];
				m_stdErrReadHandle = stdErrPipe[0];

				// The child is running so we need to take extra care to ensure all errors
				// perform the required cleanup so the child does not outlive this context
				auto activeProcesses = std::vector<ProcessTraceState>();
				bool mainProcessExited = false;
				std::thread outputReader;
				try {
					InitializeProcess(activeProcesses, m_processId);
					AttachProcess(attachSocket[0]);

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
						"Processes of the operation could not be ended, the build cannot continue");
				}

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

				// Calls that create or change a file by path without opening it. The mode,
				// owner and attribute calls are left out, the build compares none of them.
				SCMP_SYS(truncate),
				SCMP_SYS(utime),
				SCMP_SYS(utimes),
				SCMP_SYS(utimensat),
				SCMP_SYS(futimesat),
				SCMP_SYS(mknod),
				SCMP_SYS(mknodat),
				SCMP_SYS(bind),

				// Reading the entries of a directory, which is what makes them an input
				SCMP_SYS(getdents),
				SCMP_SYS(getdents64),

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
			pid_t parentId,
			int attachSocket[2],
			int stdOutPipe[2],
			int stdErrPipe[2],
			const char *workingDirectory,
			const char *executable,
			const char *const *arguments,
			const char *const *environment,
			scmp_filter_ctx filter) noexcept {
			// End with the parent while waiting for it. Another child that was forked at
			// the same moment holds the parent's end of the socket too, so the read below
			// would not end when the parent is gone.
			prctl(PR_SET_PDEATHSIG, SIGKILL);
			if (getppid() != parentId)
				_exit(127);

			// Wait for the parent to attach before anything else, so that every failure
			// below is seen by the trace loop. Without the byte the parent could not
			// attach or is gone, and nobody is left to read a message.
			close(attachSocket[0]);
			char attached;
			ssize_t count;
			do {
				count = read(attachSocket[1], &attached, 1);
			} while (count < 0 && errno == EINTR);
			if (count != 1)
				_exit(127);
			close(attachSocket[1]);

			// Traced from here: the parent ends what it traces, and the program must not
			// get a signal of its own when the thread that started it ends
			prctl(PR_SET_PDEATHSIG, 0);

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

		/// <summary>
		/// Forget a task that is gone so a reused id starts with clean state
		/// </summary>
		void RemoveProcess(std::vector<ProcessTraceState> &activeProcesses, pid_t processId) {
			std::erase_if(activeProcesses, [processId](const ProcessTraceState &value) {
				return value.ProcessId == processId;
			});
		}

		/// <summary>
		/// Check if a traced task is a process that is still running after the main
		/// process ended, and get its process id and name for the warning.
		/// Returns false for threads of the main process and for tasks that have
		/// already exited, they are not reported.
		/// </summary>
		bool TryGetLeftBehindProcess(pid_t taskId, pid_t &processId, std::string &name) {
			auto file = fopen(std::format("/proc/{}/status", taskId).c_str(), "r");
			if (file == nullptr)
				return false;

			char line[256];
			char state = '\0';
			processId = 0;
			name.clear();
			while (fgets(line, sizeof(line), file) != nullptr) {
				auto value = std::string_view(line);
				if (value.ends_with('\n'))
					value.remove_suffix(1);
				if (value.starts_with("Name:\t")) {
					name = std::string(value.substr(6));
				} else if (value.starts_with("State:\t") && value.size() > 7) {
					state = value[7];
				} else if (value.starts_with("Tgid:\t")) {
					processId = (pid_t)atoi(line + 6);
				}
			}

			fclose(file);

			bool hasExited = state == 'Z' || state == 'X' || state == 'x';
			return processId > 0 && processId != m_processId && !hasExited;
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
			// Report processes that outlived a finished operation.
			auto leftBehind = std::map<pid_t, std::string>();
			auto checkLeftBehind = [&](pid_t taskId) noexcept {
				try {
					pid_t processId;
					std::string name;
					if (mainProcessExited && TryGetLeftBehindProcess(taskId, processId, name))
						leftBehind.emplace(processId, std::move(name));
				} catch (...) {
					// The report is useful, but is not required.
				}
			};

			if (!mainProcessExited && m_processId > 0)
				kill(m_processId, SIGKILL);

			for (auto &process : activeProcesses) {
				if (process.ProcessId <= 0 || process.ProcessId == m_processId)
					continue;

				// A task that reported its exit is on its way out already. The others are
				// described before they are killed, afterwards it can no longer be told
				// whether a task was still alive.
				if (process.IsRunning)
					checkLeftBehind(process.ProcessId);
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
						checkLeftBehind(processId);
					addRemaining(processId);
					kill(processId, SIGKILL);
					ptrace(PTRACE_CONT, processId, 0, 0);
				} else {
					removeRemaining(processId);

					// A process that had exited by itself, but whose exit was not seen yet
					// when it was described, keeps its own final status. Only one that was
					// ended here was left behind.
					bool wasKilled = WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL;
					if (!wasKilled)
						leftBehind.erase(processId);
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
				if (!leftBehind.empty()) {
					auto names = std::string();
					for (auto &[processId, name] : leftBehind) {
						if (!names.empty())
							names += ", ";
						names += std::format("{} ({})", name, processId);
					}

					// After giving up it is not known that every one of them is gone
					Log::Warning(
						"{} process(es) of the operation had not exited when the main process "
						"ended and {}: {}",
						leftBehind.size(),
						gaveUp ? "were sent SIGKILL" : "were killed",
						names);
				}
			} catch (...) {
				// Cleanup runs while an error may already be on its way out
			}

			return !gaveUp;
		}

		/// <summary>
		/// Start tracing the child and let it go on to the program. Seized and not
		/// attached with PTRACE_TRACEME: only a seized process can be left stopped.
		/// </summary>
		void AttachProcess(int attachSocket) {
			unsigned long ptraceOptions =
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

			auto result = ptrace(PTRACE_SEIZE, m_processId, 0, ptraceOptions);
			auto error = errno;

			// A child that ends after this is traced, the trace loop sees how it ended.
			// Closing without the byte ends a child that is not traced.
			if (result == 0)
				(void)!send(attachSocket, "", 1, MSG_NOSIGNAL);
			close(attachSocket);

			if (result < 0) {
				// The kernel refuses when tracing is restricted, when this program is not
				// dumpable, or when the child was killed first
				throw std::runtime_error(
					std::format(
						"ptrace PTRACE_SEIZE failed {0}{1}",
						error,
						error == EPERM ? ", the program could not be traced" : ""));
			}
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
				// A new task is tracked from its first event. That is its initial stop, or
				// an exit event when exit_group killed a thread before it reported one
				return InitializeProcess(activeProcesses, processId);
			} else {
				return *result;
			}
		}

		void TraceProcesses(
			std::vector<ProcessTraceState> &activeProcesses, bool &mainProcessExited) {
			int status;
			pid_t currentProcessId;

			// The start of the program of the operation is not an access of the operation
			bool isProgramStarted = false;

			// A stopped process waits for something to continue it, say so once
			bool isStopReported = false;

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
						mainProcessExited = true;
						return;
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

									// The task that called exec takes over the thread group id and
									// every other thread is gone, so no system call is pending
									unsigned long formerThreadId = 0;
									if (ptrace(PTRACE_GETEVENTMSG, currentProcessId, 0, &formerThreadId) == 0 &&
										(pid_t)formerThreadId != currentProcessId) {
										RemoveProcess(activeProcesses, (pid_t)formerThreadId);
									}

									// When another thread called exec the former main thread has
									// reported its exit, the id now belongs to the new program
									auto &currentProcess =
										FindProcess(activeProcesses, currentProcessId);
									currentProcess.IsRunning = true;
									currentProcess.InSystemCall = false;
									if (currentProcessId == m_processId && !isProgramStarted)
										isProgramStarted = true;
									else
										m_eventListener.ProcessExec(currentProcessId);
									break;
								}
								case PTRACE_EVENT_STOP: {
									// The first stop of a new process, which is now known, or
									// the notice that a stopped one was continued
									DebugTrace("PTRACE_EVENT_STOP");
									FindProcess(activeProcesses, currentProcessId);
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
						case SIGSTOP:
						case SIGTSTP:
						case SIGTTIN:
						case SIGTTOU: {
							if (((unsigned int)status >> 16) == PTRACE_EVENT_STOP) {
								// The signal has stopped the process. It is left stopped and
								// reports again when it is continued, which PTRACE_CONT would
								// do right here.
								DebugTrace("Group stop");
								FindProcess(activeProcesses, currentProcessId);
								continueRequest = PTRACE_LISTEN;
								if (!isStopReported) {
									isStopReported = true;
									Log::Warning(
										"Process {0} was stopped by signal {1} and waits to be "
										"continued",
										currentProcessId,
										signal);
								}
							} else {
								// The signal is on its way to the tracee, it stops once it
								// is delivered
								continueSignal = signal;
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
						0) {
						// The tracee can be killed between the stop and the continue
						if (errno != ESRCH)
							throw std::runtime_error(
								std::format("ptrace failed to continue a process {0}", errno));
					}

				} else if (WIFSIGNALED(status)) {
					auto &currentProcess = FindProcess(activeProcesses, currentProcessId);
					currentProcess.IsRunning = false;
					if (currentProcessId == m_processId) {
						// Report the conventional shell exit code for a fatal signal
						m_exitCode = 128 + WTERMSIG(status);
						DebugTrace("Main signaled:", m_exitCode);
						mainProcessExited = true;
						return;
					} else {
						DebugTrace("Child signaled:", currentProcessId);
						RemoveProcess(activeProcesses, currentProcessId);
					}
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
