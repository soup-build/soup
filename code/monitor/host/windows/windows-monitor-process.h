// <copyright file="windows-monitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../imonitor-process.h"
#include "windows-detour-event-listener.h"
#include "windows-system-access-monitor.h"
#include "windows-system-logger-monitor.h"
#include "windows-system-monitor-fork.h"

namespace Monitor::Windows {
	/// <summary>
	/// The Pipe Server Instance that keeps track of the required state for each individual
	/// connection to a client.
	/// </summary>
	struct ServerPipeInstance {
		OVERLAPPED Overlap;
		Opal::System::SmartHandle EventHandle;
		Opal::System::SmartHandle PipeHandle;
		Message Message;

		// The content received so far of a message that is sent in several parts
		std::vector<uint8_t> PartialContent;
		bool IsConnected;
		bool HasPendingIO;
	};

	/// <summary>
	/// A windows platform specific monitor process executable
	/// </summary>
	class WindowsMonitorProcess : public IMonitorProcess {
	private:
		static std::atomic<int32_t> s_uniqueChildId;

		// Input
		Path m_executable;
		std::vector<std::string> m_arguments;
		Path m_workingDirectory;
		std::map<std::string, std::string> m_environmentVariables;
		WindowsDetourEventListener m_eventListener;

		bool m_enableAccessChecks;
		bool m_partialMonitor;
		std::vector<Path> m_allowedReadAccess;
		std::vector<Path> m_allowedWriteAccess;

		// Runtime
		std::thread m_workerThread;
		std::array<ServerPipeInstance, 4> m_pipes;
		std::array<HANDLE, 4> m_rawEventHandles;
		bool m_hasAnyClients;
		int m_activeClientCount;

		std::atomic<bool> m_processRunning;
		std::atomic<bool> m_workerFailed;

		// The remaining processes were ended, no one needs the pipes any more
		std::atomic<bool> m_canClosePipes = false;
		std::exception_ptr m_workerException = nullptr;

		// Holds the process and everything it starts
		Opal::System::SmartHandle m_jobHandle;

		// The exit code of a process the monitor ended, one no tool returns by itself
		static constexpr UINT KilledExitCode = 0x534F5550;
		Opal::System::SmartHandle m_processHandle;
		Opal::System::SmartHandle m_threadHandle;
		Opal::System::SmartHandle m_stdOutReadHandle;
		Opal::System::SmartHandle m_stdOutWriteHandle;
		Opal::System::SmartHandle m_stdErrReadHandle;
		Opal::System::SmartHandle m_stdErrWriteHandle;
		Opal::System::SmartHandle m_stdInReadHandle;
		Opal::System::SmartHandle m_stdInWriteHandle;

		// Result
		bool m_startFailed;
		bool m_isFinished;
		std::stringstream m_stdOut;
		std::stringstream m_stdErr;
		int m_exitCode;
		std::vector<LeftBehindProcess> m_leftBehindProcesses;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='WindowsMonitorProcess'/> class.
		/// </summary>
		WindowsMonitorProcess(
			const Path &executable,
			std::vector<std::string> arguments,
			const Path &workingDirectory,
			const std::map<std::string, std::string> &environmentVariables,
			std::shared_ptr<ISystemAccessMonitor> monitor,
			bool enableAccessChecks,
			bool partialMonitor,
			std::vector<Path> allowedReadAccess,
			std::vector<Path> allowedWriteAccess)
			: m_executable(executable),
			  m_arguments(std::move(arguments)),
			  m_workingDirectory(workingDirectory),
			  m_environmentVariables(environmentVariables),
#ifdef TRACE_DETOUR_SERVER
			  m_eventListener(
				  std::make_shared<WindowsSystemMonitorFork>(
					  std::make_shared<WindowsSystemLoggerMonitor>(std::cout),
					  std::make_shared<WindowsSystemAccessMonitor>(std::move(monitor)))),
#else
			  m_eventListener(std::make_shared<WindowsSystemAccessMonitor>(std::move(monitor))),
#endif
			  m_enableAccessChecks(enableAccessChecks),
			  m_partialMonitor(partialMonitor),
			  m_allowedReadAccess(std::move(allowedReadAccess)),
			  m_allowedWriteAccess(std::move(allowedWriteAccess)),
			  m_pipes(),
			  m_rawEventHandles(),
			  m_workerThread(),
			  m_workerFailed(false),
			  m_jobHandle(),
			  m_threadHandle(),
			  m_processHandle(),
			  m_stdOutReadHandle(),
			  m_stdOutWriteHandle(),
			  m_stdErrReadHandle(),
			  m_stdErrWriteHandle(),
			  m_stdInReadHandle(),
			  m_stdInWriteHandle(),
			  m_startFailed(false),
			  m_isFinished(false),
			  m_stdOut(),
			  m_stdErr(),
			  m_exitCode(-1),
			  m_leftBehindProcesses() {
		}

		/// <summary>
		/// Execute a process for the provided
		/// </summary>
		void Start() override final {
			DebugTrace("Start");
			std::stringstream argumentsValue;
			argumentsValue << "\"" << m_executable.ToAlternateString() << "\"";
			for (auto &argument : m_arguments) {
				// TODO: Handle quotes better, for now do not add wrapper when double quotes exist
				if (argument.find('"') != std::string::npos)
					argumentsValue << " " << argument;
				else
					argumentsValue << " \"" << argument << "\"";
			}

			std::string argumentsString = argumentsValue.str();

			// Setup the input/output streams
			// Allow non-blocking reads so we can check content in worker thread
			int pipeBufferSize = 64 * 1024;
			DWORD pipeMode = PIPE_NOWAIT;

			// Set the bInheritHandle flag so pipe handles are inherited.
			SECURITY_ATTRIBUTES securityAttributes;
			securityAttributes.nLength = sizeof(SECURITY_ATTRIBUTES);
			securityAttributes.bInheritHandle = true;
			securityAttributes.lpSecurityDescriptor = nullptr;

			// Create a pipe for the child process's STDOUT.
			HANDLE childStdOutRead;
			HANDLE childStdOutWrite;
			if (!CreatePipe(
					&childStdOutRead, &childStdOutWrite, &securityAttributes, pipeBufferSize))
				throw std::runtime_error("Execute CreatePipe Failed");
			if (!SetNamedPipeHandleState(childStdOutRead, &pipeMode, nullptr, nullptr))
				throw std::runtime_error("Execute SetNamedPipeHandleState Failed");
			m_stdOutReadHandle = Opal::System::SmartHandle(childStdOutRead);
			m_stdOutWriteHandle = Opal::System::SmartHandle(childStdOutWrite);

			// Ensure the read handle to the pipe for STDOUT is not inherited.
			if (!SetHandleInformation(m_stdOutReadHandle.Get(), HANDLE_FLAG_INHERIT, 0))
				throw std::runtime_error("Execute SetHandleInformation Failed");

			// Create a pipe for the child process's STDERR.
			HANDLE childStdErrRead;
			HANDLE childStdErrWrite;
			if (!CreatePipe(
					&childStdErrRead, &childStdErrWrite, &securityAttributes, pipeBufferSize))
				throw std::runtime_error("Execute CreatePipe Failed");
			if (!SetNamedPipeHandleState(childStdErrRead, &pipeMode, nullptr, nullptr))
				throw std::runtime_error("Execute SetNamedPipeHandleState Failed");
			m_stdErrReadHandle = Opal::System::SmartHandle(childStdErrRead);
			m_stdErrWriteHandle = Opal::System::SmartHandle(childStdErrWrite);

			// Ensure the read handle to the pipe for STDERR is not inherited.
			if (!SetHandleInformation(m_stdErrReadHandle.Get(), HANDLE_FLAG_INHERIT, 0))
				throw std::runtime_error("Execute SetHandleInformation Failed");

			// Create a pipe for the child process's STDIN.
			HANDLE childStdInRead;
			HANDLE childStdInWrite;
			if (!CreatePipe(&childStdInRead, &childStdInWrite, &securityAttributes, 0))
				throw std::runtime_error("Execute CreatePipe Failed");
			m_stdInReadHandle = Opal::System::SmartHandle(childStdInRead);
			m_stdInWriteHandle = Opal::System::SmartHandle(childStdInWrite);

			// Ensure the write handle to the pipe for STDIN is not inherited.
			if (!SetHandleInformation(m_stdInWriteHandle.Get(), HANDLE_FLAG_INHERIT, 0))
				throw std::runtime_error("Execute SetHandleInformation Failed");

			// Build up the Monitor dlls absolute path
			auto moduleName = System::IProcessManager::Current().GetCurrentProcessFileName();
			auto moduleFolder = moduleName.GetParent();
			auto dllPath = moduleFolder + Path("./monitor-client.64.dll");
			auto dllPathString = dllPath.ToAlternateString();

			// Build up the new environment
			auto environmentBuilder = std::stringstream();
			for (const auto &[key, value] : m_environmentVariables) {
				environmentBuilder << key << '=' << value << (char)'\0';
			}

			// Add the required windows environment
			environmentBuilder << "ALLUSERSPROFILE" << '=' << "C:\\ProgramData" << '\0';
			environmentBuilder << "APPDATA" << '=' << "C:\\Users\\USERNAME\\AppData\\Roaming"
							   << '\0';
			environmentBuilder << "CommonProgramFiles" << '=' << "C:\\Program Files\\Common Files"
							   << '\0';
			environmentBuilder << "CommonProgramFiles(x86)" << '='
							   << "C:\\Program Files (x86)\\Common Files" << '\0';
			environmentBuilder << "CommonProgramW6432" << '=' << "C:\\Program Files\\Common Files"
							   << '\0';
			environmentBuilder << "ComSpec" << '=' << "C:\\Windows\\system32\\cmd.exe" << '\0';
			environmentBuilder << "HOMEDRIVE" << '=' << "C:" << '\0';
			environmentBuilder << "HOMEPATH" << '=' << "C:\\Users\\USERNAME" << '\0';
			environmentBuilder << "LOCALAPPDATA" << '=' << "C:\\Users\\USERNAME\\AppData\\Local"
							   << '\0';
			environmentBuilder << "ProgramData" << '=' << "C:\\ProgramData" << '\0';
			environmentBuilder << "ProgramFiles(x86)" << '=' << "C:\\Program Files (x86)" << '\0';
			environmentBuilder << "ProgramFiles" << '=' << "C:\\Program Files" << '\0';
			environmentBuilder << "PUBLIC" << '=' << "C:\\Users\\Public" << '\0';
			environmentBuilder << "SystemDrive" << '=' << "C:" << '\0';
			environmentBuilder << "SystemRoot" << '=' << "C:\\Windows" << '\0';
			// %TEMP% and %TMP%	C:\Users\USERNAME\AppData\Local\Temp
			environmentBuilder << "USERPROFILE" << '=' << "C:\\Users\\USERNAME" << '\0';
			environmentBuilder << "WINDIR" << '=' << "C:\\Windows" << '\0';

			auto environment = environmentBuilder.str();

			// Setup the process creation parameters
			LPSECURITY_ATTRIBUTES processAttributes = nullptr;
			LPSECURITY_ATTRIBUTES threadAttributes = nullptr;
			bool inheritHandles = true;
			DWORD creationFlags = CREATE_DEFAULT_ERROR_MODE | CREATE_SUSPENDED;

			STARTUPINFOA startupInfo = {};
			ZeroMemory(&startupInfo, sizeof(STARTUPINFOA));
			startupInfo.cb = sizeof(startupInfo);
			startupInfo.hStdError = m_stdErrWriteHandle.Get();
			startupInfo.hStdOutput = m_stdOutWriteHandle.Get();
			startupInfo.hStdInput = m_stdInReadHandle.Get();
			startupInfo.dwFlags |= STARTF_USESTDHANDLES;

			PROCESS_INFORMATION processInfo = {};
			ZeroMemory(&processInfo, sizeof(PROCESS_INFORMATION));

			// Create the requested process with our Monitor dll loaded
			if (!DetourCreateProcessWithDllExA(
					m_executable.ToString().c_str(),
					argumentsString.data(),
					processAttributes,
					threadAttributes,
					inheritHandles,
					creationFlags,
					(LPTSTR)environment.c_str(),
					m_workingDirectory.IsEmpty() ? nullptr : m_workingDirectory.ToString().c_str(),
					&startupInfo,
					&processInfo,
					dllPathString.c_str(),
					nullptr)) {
				auto error = GetLastError();
				switch (error) {
					case ERROR_FILE_NOT_FOUND:
					case ERROR_PATH_NOT_FOUND:
					case ERROR_DIRECTORY:
					case ERROR_ACCESS_DENIED:
					case ERROR_BAD_EXE_FORMAT:
						break;
					default:
						// The monitor had an error attaching.
						throw std::runtime_error(
							std::format("Execute DetourCreateProcessWithDllExA Failed: {}", error));
				}

				// A program that cannot be started is a failed operation, not a failed build
				auto workingDirectory = m_workingDirectory.ToString();
				auto isWorkingDirectoryMissing = false;
				if (!m_workingDirectory.IsEmpty()) {
					auto attributes = GetFileAttributesA(workingDirectory.c_str());
					isWorkingDirectoryMissing = attributes == INVALID_FILE_ATTRIBUTES ||
												(attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
				}

				if (error == ERROR_DIRECTORY || isWorkingDirectoryMissing) {
					m_stdErr << "Failed to set working directory: " << workingDirectory
							 << ": error " << error << "\n";
				} else {
					m_stdErr << "Failed to start child: " << m_executable.ToString() << ": error "
							 << error << "\n";
				}

				m_startFailed = true;
				return;
			}

			// Store the runtime handles
			m_processHandle = Opal::System::SmartHandle(processInfo.hProcess);
			m_threadHandle = Opal::System::SmartHandle(processInfo.hThread);

			AssignProcessToJob();

			// Set the child process payload
			ProcessPayload payload;
			ZeroMemory(&payload, sizeof(payload));
			payload.nParentProcessId = GetCurrentProcessId();
			payload.nTraceProcessId = GetCurrentProcessId();
			payload.nTraceChildId = s_uniqueChildId++;
			payload.nGenealogy = 1;
			payload.rGenealogy[0] = 0;
			payload.wzParents[0] = 0;

			// Copy over the working directory
			auto workingDirectoryString = m_workingDirectory.ToString();
			workingDirectoryString.copy(payload.zWorkingDirectory, workingDirectoryString.length());
			payload.zWorkingDirectory[workingDirectoryString.length()] = 0;

			// Pass along the read/write access lists
			payload.EnableAccessChecks = m_enableAccessChecks;
			LoadStringList(
				m_allowedReadAccess,
				payload.zReadAccessDirectories,
				payload.cReadAccessDirectories,
				4096);
			LoadStringList(
				m_allowedWriteAccess,
				payload.zWriteAccessDirectories,
				payload.cWriteAccessDirectories,
				4096);

			if (!DetourCopyPayloadToProcess(
					m_processHandle.Get(), ProcessPayloadResourceId, &payload, sizeof(payload))) {
				throw std::runtime_error(
					std::format("DetourCopyPayloadToProcess failed: {}", GetLastError()));
			}

			// Initialize the pipes so they are ready for the process and the worker thread
			InitializePipes(payload.nTraceProcessId, payload.nTraceChildId);

			// Create the worker thread that will act as the pipe server
			m_processRunning = true;
			m_workerFailed = false;
			m_workerThread = std::thread(&WindowsMonitorProcess::WorkerThread, std::ref(*this));

			// Restart the process
			auto hr = ResumeThread(m_threadHandle.Get());
			(hr);
		}

		/// <summary>
		/// Wait for the process to exit
		/// </summary>
		void WaitForExit() override final {
			// Wait until child process exits.
			DebugTrace("WaitForExit");
			if (m_startFailed) {
				// The conventional exit code of a command that could not be started
				m_exitCode = 127;
				m_isFinished = true;
				return;
			}

			auto waitResult = WaitForSingleObject(m_processHandle.Get(), INFINITE);

			DebugTrace("WaitForExit Signal");
			m_processRunning = false;
			switch (waitResult) {
				case WAIT_OBJECT_0:
					// All good
					break;
				case WAIT_ABANDONED:
					throw std::runtime_error("Execute WaitForSingleObject Abandoned");
					break;
				case WAIT_TIMEOUT:
					throw std::runtime_error("Execute WaitForSingleObject Timeout");
					break;
				case WAIT_FAILED:
					throw std::runtime_error(
						std::format("Execute WaitForSingleObject Failed: {}", GetLastError()));
					break;
				default:
					throw std::runtime_error("Execute WaitForSingleObject Failed Unknown");
			}

			// Get the exit code
			DWORD exitCode;
			if (!GetExitCodeProcess(m_processHandle.Get(), &exitCode)) {
				auto error = GetLastError();
				throw std::runtime_error(
					std::format("Execute GetExitCodeProcess Failed: {}", error));
			}
			m_exitCode = exitCode;

			// Anything still running would write files no one records
			auto isAllEnded = EndRemainingProcesses();
			m_canClosePipes = true;
			m_canClosePipes.notify_one();

			// Close the child write handle to ensure we stop reading
			m_stdOutWriteHandle.Close();
			m_stdErrWriteHandle.Close();

			ReadAllAvailableStandardOutput();

			// Wait for the worker thread to exit
			m_workerThread.join();

			if (m_workerFailed) {
				std::rethrow_exception(m_workerException);
			}

			if (!isAllEnded) {
				throw std::runtime_error(
					std::format(
						"Processes of the operation could not be ended, the build cannot "
						"continue: {}",
						ToString(m_leftBehindProcesses)));
			}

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
		/// <summary>
		/// Put the still suspended process in a new job. Everything it starts then
		/// belongs to the job too.
		/// </summary>
		void AssignProcessToJob() {
			try {
				auto jobHandle = CreateJobObjectA(nullptr, nullptr);
				if (jobHandle == NULL) {
					throw std::runtime_error(
						std::format("CreateJobObject failed: {}", GetLastError()));
				}

				m_jobHandle = Opal::System::SmartHandle(jobHandle);

				// Closing the job kills its processes, so they cannot outlive the monitor
				SetJobLimits(JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE);

				if (!AssignProcessToJobObject(m_jobHandle.Get(), m_processHandle.Get())) {
					throw std::runtime_error(
						std::format(
							"AssignProcessToJobObject failed: {}. Soup may be running inside a "
							"job that does not allow nested jobs.",
							GetLastError()));
				}
			} catch (...) {
				// Still suspended, do not leave it behind
				TerminateProcess(m_processHandle.Get(), 1);
				throw;
			}
		}

		/// <summary>
		/// Set the limits of the job, they replace the ones it had
		/// </summary>
		void SetJobLimits(DWORD limitFlags) {
			JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
			limits.BasicLimitInformation.LimitFlags = limitFlags;

			// Only used with JOB_OBJECT_LIMIT_ACTIVE_PROCESS. A job that is at or over the
			// limit keeps its processes and refuses new ones.
			limits.BasicLimitInformation.ActiveProcessLimit = 1;
			if (!SetInformationJobObject(
					m_jobHandle.Get(),
					JobObjectExtendedLimitInformation,
					&limits,
					sizeof(limits))) {
				throw std::runtime_error(
					std::format("SetInformationJobObject failed: {}", GetLastError()));
			}
		}

		struct RemainingProcess {
			DWORD Id;

			// Not set when the process could not be identified
			std::optional<std::string> Name;
			Opal::System::SmartHandle Handle;
		};

		/// <summary>
		/// End whatever the operation left running after its main process exited and keep
		/// the list for the caller. Returns false when it could not be ended.
		/// </summary>
		bool EndRemainingProcesses() {
			// Must not throw: the caller still has the worker thread to join
			auto isEnded = true;
			try {
				if (!GetJobProcessIds().empty()) {
					// Nothing can join the job from here on. Every process there is to end is
					// then in the list before the first one is ended.
					SetJobLimits(
						JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS);

					// Names are gone once the processes are
					auto processIds = GetJobProcessIds();
					auto remaining = FindRemainingProcesses(processIds);

					// Terminate on every pass: a process that was being created during
					// the last one can still show up
					const DWORD GiveUpMilliseconds = 10000;
					auto start = GetTickCount64();
					DWORD terminateError = 0;
					auto isDone = false;
					while (!isDone) {
						if (!TerminateJobObject(m_jobHandle.Get(), KilledExitCode))
							terminateError = GetLastError();

						auto activeProcessIds = GetJobProcessIds();
						for (auto processId : activeProcessIds) {
							// Not expected, the job is closed for new processes. It is too
							// late to identify it, but it must not go missing.
							if (!Contains(processIds, processId)) {
								processIds.push_back(processId);
								remaining.push_back(RemainingProcess{processId, std::nullopt, {}});
							}
						}

						if (activeProcessIds.empty()) {
							isDone = true;
						} else if (GetTickCount64() - start > GiveUpMilliseconds) {
							isEnded = false;
							isDone = true;
						} else {
							Sleep(10);
						}
					}

					if (!isEnded) {
						Log::Warning(
							"Gave up waiting for the remaining processes of an operation to end "
							"(error {})",
							terminateError);
					}

					// The job can be empty a moment before the last process is signaled
					const DWORD ExitMilliseconds = 1000;
					auto exitStart = GetTickCount64();
					for (auto &process : remaining) {
						auto elapsed = GetTickCount64() - exitStart;
						auto timeout = elapsed < ExitMilliseconds
										   ? ExitMilliseconds - static_cast<DWORD>(elapsed)
										   : 0;
						if (!HasExitedByItself(process, timeout)) {
							m_leftBehindProcesses.push_back(
								LeftBehindProcess{process.Id, std::move(process.Name)});
						}
					}
				}
			} catch (const std::exception &error) {
				Log::Error(
					"Failed to end the remaining processes of an operation: {}", error.what());
				isEnded = false;
			}

			return isEnded;
		}

		/// <summary>
		/// Open and name the processes that are still running. A process that has already
		/// exited is left out: Windows keeps it in the job's list for a moment afterwards.
		/// </summary>
		std::vector<RemainingProcess> FindRemainingProcesses(std::vector<DWORD> processIds) {
			auto result = std::vector<RemainingProcess>();
			const DWORD GiveUpMilliseconds = 100;
			auto start = GetTickCount64();
			while (!processIds.empty()) {
				auto failed = std::vector<DWORD>();
				for (auto processId : processIds) {
					auto handle = OpenProcess(
						PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, processId);
					if (handle != NULL) {
						auto processHandle = Opal::System::SmartHandle(handle);
						if (IsInJob(handle) && WaitForSingleObject(handle, 0) != WAIT_OBJECT_0) {
							result.push_back(
								RemainingProcess{
									processId,
									TryGetProcessName(handle),
									std::move(processHandle),
								});
						}
					} else if (GetLastError() != ERROR_INVALID_PARAMETER) {
						// Any other error than that there is no such process
						failed.push_back(processId);
					}
				}

				// A process that cannot be opened may only be on its way out. It is left
				// behind when it stays in the job.
				processIds.clear();
				if (!failed.empty()) {
					Sleep(1);
					auto isTimeout = GetTickCount64() - start > GiveUpMilliseconds;
					auto activeProcessIds = GetJobProcessIds();
					for (auto processId : failed) {
						if (Contains(activeProcessIds, processId)) {
							if (isTimeout)
								result.push_back(RemainingProcess{processId, std::nullopt, {}});
							else
								processIds.push_back(processId);
						}
					}
				}
			}

			return result;
		}

		/// <summary>
		/// Check that an opened process is the one from the job's list. When that one has
		/// ended in between, Windows can give its id to a process that has nothing to do
		/// with the operation. True when it cannot be told.
		/// </summary>
		bool IsInJob(HANDLE processHandle) {
			BOOL isInJob = FALSE;
			return !IsProcessInJob(processHandle, m_jobHandle.Get(), &isInJob) || isInJob;
		}

		/// <summary>
		/// Check if a process ended with an exit code of its own before it was terminated.
		/// False when it has not ended after the timeout.
		/// </summary>
		static bool HasExitedByItself(RemainingProcess &process, DWORD timeoutMilliseconds) {
			// Nothing is known about a process that could not be opened
			if (!process.Handle.IsValid())
				return false;

			DWORD exitCode;
			if (WaitForSingleObject(process.Handle.Get(), timeoutMilliseconds) != WAIT_OBJECT_0 ||
				!GetExitCodeProcess(process.Handle.Get(), &exitCode) || exitCode == KilledExitCode)
				return false;

			Log::Diag("Remaining process {} ended by itself: {:#x}", process.Id, exitCode);
			return true;
		}

		static bool Contains(const std::vector<DWORD> &processIds, DWORD processId) {
			return std::find(processIds.begin(), processIds.end(), processId) != processIds.end();
		}

		/// <summary>
		/// The running processes of the job, without the main process
		/// </summary>
		std::vector<DWORD> GetJobProcessIds() {
			auto result = std::vector<DWORD>();
			auto capacity = size_t(64);
			auto isComplete = false;
			while (!isComplete) {
				auto buffer = std::vector<ULONG_PTR>(
					(sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) / sizeof(ULONG_PTR)) + 1 + capacity);
				auto list = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST *>(buffer.data());
				auto isQueried = QueryInformationJobObject(
					m_jobHandle.Get(),
					JobObjectBasicProcessIdList,
					list,
					static_cast<DWORD>(buffer.size() * sizeof(ULONG_PTR)),
					nullptr);
				if (!isQueried && GetLastError() != ERROR_MORE_DATA) {
					throw std::runtime_error(
						std::format("QueryInformationJobObject failed: {}", GetLastError()));
				}

				if (isQueried &&
					list->NumberOfAssignedProcesses <= list->NumberOfProcessIdsInList) {
					// The job can still list the main process for a moment after it exits
					auto mainProcessId = GetProcessId(m_processHandle.Get());
					for (DWORD i = 0; i < list->NumberOfProcessIdsInList; i++) {
						auto processId = static_cast<DWORD>(list->ProcessIdList[i]);
						if (processId != mainProcessId)
							result.push_back(processId);
					}

					isComplete = true;
				} else {
					// Did not fit, try again with more room
					capacity =
						(std::max)((size_t)list->NumberOfAssignedProcesses + 64, capacity * 2);
				}
			}

			return result;
		}

		/// <summary>
		/// Get the file name of the executable of a process, in UTF-8 like the names it is
		/// compared with
		/// </summary>
		static std::optional<std::string> TryGetProcessName(HANDLE processHandle) {
			auto path = std::wstring(32768, L'\0');
			auto length = static_cast<DWORD>(path.size());
			if (!QueryFullProcessImageNameW(processHandle, 0, path.data(), &length))
				return std::nullopt;

			auto name = std::wstring_view(path.data(), length);
			auto separator = name.find_last_of(L"\\/");
			if (separator != std::wstring_view::npos)
				name = name.substr(separator + 1);

			auto nameLength = static_cast<int>(name.size());
			auto size = WideCharToMultiByte(
				CP_UTF8,
				WC_ERR_INVALID_CHARS,
				name.data(),
				nameLength,
				nullptr,
				0,
				nullptr,
				nullptr);
			if (size <= 0)
				return std::nullopt;

			auto result = std::string(size, '\0');
			size = WideCharToMultiByte(
				CP_UTF8,
				WC_ERR_INVALID_CHARS,
				name.data(),
				nameLength,
				result.data(),
				size,
				nullptr,
				nullptr);
			if (size <= 0)
				return std::nullopt;

			return result;
		}

		void ReadAllAvailableStandardOutput() {
			// Read all and write to stdout
			DWORD dwRead;
			const int BufferSize = 1024;
			char buffer[BufferSize + 1];

			// Read on output
			while (true) {
				if (!ReadFile(m_stdOutReadHandle.Get(), buffer, BufferSize, &dwRead, nullptr))
					break;
				if (dwRead == 0)
					break;

				m_stdOut << std::string_view(buffer, dwRead);
			}

			// Read all errors
			while (true) {
				if (!ReadFile(m_stdErrReadHandle.Get(), buffer, BufferSize, &dwRead, nullptr))
					break;
				if (dwRead == 0)
					break;

				// Make the string null terminated
				m_stdErr << std::string_view(buffer, dwRead);
			}
		}

		static void LoadStringList(
			const std::vector<Path> &values,
			char *rawValues,
			unsigned long &length,
			uint64_t maxLength) {
			length = 0;
			rawValues[0] = 0;

			auto set = PathSet::Build(values);

			// TODO: Serialize directly to the buffer
			auto stream = std::stringstream();
			set.Serialize(stream);

			length = static_cast<unsigned long>(stream.str().size());
			if (length > maxLength)
				throw std::runtime_error("Ran out of space in payload string list");
			stream.str().copy(rawValues, length);
		}

		static std::string ToHex(std::string_view s, bool upper_case = true) {
			std::ostringstream ret;
			for (std::string::size_type i = 0; i < s.length(); ++i) {
				int z = static_cast<unsigned char>(s[i]) & 0xff;
				ret << std::hex << std::setfill('0') << std::setw(2) 
					<< (upper_case ? std::uppercase : std::nouppercase) << z;
			}
			return ret.str();
		}

		/// <summary>
		/// The main entry point for the worker thread that will monitor incoming messages from all
		/// client connections.
		/// </summary>
		void WorkerThread() {
			try {
				DebugTrace("WorkerThread Start");

				// Read until we get a client and then all clients disconnect
				m_hasAnyClients = false;
				m_activeClientCount = 0;
				while ((!m_hasAnyClients || m_activeClientCount > 0) && m_processRunning) {
					// Wait for any of the pipe instances to signal
					// This indicates that either a client connected to wrote to
					// and open connection.
					// Check every once in awhile if the process has terminated unexpectedly
					bool waitForAll = false;
					DWORD timeoutMilliseconds = 1000;
					DebugTrace("WorkerThread WaitForMultipleObjects");
					auto waitResult = WaitForMultipleObjects(
						static_cast<DWORD>(m_rawEventHandles.size()),
						m_rawEventHandles.data(),
						waitForAll,
						timeoutMilliseconds);
					switch (waitResult) {
						case WAIT_TIMEOUT:
							if (!m_processRunning) {
								if (m_hasAnyClients)
									m_eventListener.LogError(
										"Main process exited while children still running");
								else
									m_eventListener.LogError("Main process never connected");
								continue;
							} else {
								// Check for any standard output
								// TODO: Look into using events or peeking
								ReadAllAvailableStandardOutput();

								// The process hasn't done anything for awhile.
								// Continue waiting...
								continue;
							}

						case WAIT_FAILED:
							throw std::runtime_error(
								std::format("WaitForMultipleObjects failed: {}", GetLastError()));
					}

					// Determine which pipe completed the operation.
					auto pipeIndex = waitResult - WAIT_OBJECT_0;
					if (pipeIndex < 0 || pipeIndex > (m_rawEventHandles.size() - 1)) {
						throw std::runtime_error("The event signaled outside the range of pipes");
					}

					// Handle the event
					DebugTrace("Handle Event ", pipeIndex);
					HandlePipeEvent(m_pipes[pipeIndex]);
				}
			} catch (...) {
				DebugTrace("WorkerThread Failed");
				m_workerException = std::current_exception();
				m_workerFailed = true;

				// Nothing listens to the process from here on. End it, so the wait for it
				// returns and passes the error on, and it cannot do work that goes
				// unrecorded.
				TerminateProcess(m_processHandle.Get(), 1);
			}

			// A process that is still starting waits for a pipe and ends with an error when
			// there is none. It would then look like it had ended by itself.
			m_canClosePipes.wait(false);

			// Cleanup
			CleanupConnections();
		}

		/// <summary>
		/// Initialize the default set of connections
		/// </summary>
		void InitializePipes(int32_t traceProcessId, int32_t traceChildId) {
			DebugTrace("InitializePipes");
			for (auto i = 0u; i < m_pipes.size(); i++) {
				// Create an unamed event object for this instance that is in the signaled state
				SECURITY_ATTRIBUTES *eventAttributes = nullptr;
				bool isManualReset = true;
				bool initialState = true;
				const char *eventName = nullptr;
				auto eventHandle =
					CreateEventA(eventAttributes, isManualReset, initialState, eventName);
				if (eventHandle == NULL) {
					throw std::runtime_error(
						std::format("CreateEventA failed: {}", GetLastError()));
				}

				// Save the event handle on the pipe instance and register it in the raw array to
				// allow for wait all calls and finally register this event in he overlap object
				// so it will be signaled during overlapped calls to the pipe object
				m_pipes[i].EventHandle = Opal::System::SmartHandle(eventHandle);
				m_rawEventHandles[i] = m_pipes[i].EventHandle.Get();
				m_pipes[i].Overlap.hEvent = m_pipes[i].EventHandle.Get();

				// Create the new pipe object instance
				m_pipes[i].PipeHandle = CreateNamedPipeInstance(traceProcessId, traceChildId);

				// Create the connection so the clients can connect
				// Note: This call will either connect to a client or initialize the event to notify
				// when a client is connected.
				ConnectToNewClient(m_pipes[i]);
			}
		}

		/// <summary>
		/// Create a single instance of the named pipe that will allow a
		/// single client to connect to the pipe server.
		/// </summary>
		Opal::System::SmartHandle CreateNamedPipeInstance(
			int32_t traceProcessId, int32_t traceChildId) {
			// Create a name for the pipe
			DebugTrace("CreateNamedPipeInstance");
			std::stringstream pipeName;
			pipeName << TBLOG_PIPE_NAMEA << "." << traceProcessId << "." << traceChildId;
			std::string pipeNameString = pipeName.str();

			// Open in Read-Only mode with overlapped operations enabled
			// Turn on message type pipe in read mode with blocking waits
			DWORD openMode = PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED;
			DWORD pipeMode = PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT;
			DWORD maxInstances = PIPE_UNLIMITED_INSTANCES;
			DWORD outBufferSize = 0;
			DWORD inBufferSize = 0;
			DWORD defaultTimeOut = 20000;
			HANDLE hPipe = CreateNamedPipeA(
				pipeNameString.c_str(),
				openMode,
				pipeMode,
				maxInstances,
				outBufferSize,
				inBufferSize,
				defaultTimeOut,
				nullptr);
			if (hPipe == INVALID_HANDLE_VALUE) {
				DWORD error = GetLastError();
				throw std::runtime_error(std::format("CreateNamedPipeA failed: {}", error));
			}

			return Opal::System::SmartHandle(hPipe);
		}

		/// <summary>
		/// Attempt to connect to a new client or register the event callback when a client
		/// connects in the future.
		/// </summary>
		void ConnectToNewClient(ServerPipeInstance &pipe) {
			// Connect to the pipe
			DebugTrace("ConnectNamedPipe");
			if (ConnectNamedPipe(pipe.PipeHandle.Get(), &pipe.Overlap)) {
				// Asynchronous call to Connect Named Pipe always return zero
				throw std::runtime_error("ConnectNamedPipe should not succeed.");
			}

			// Check the error to determine the actual result
			auto error = GetLastError();
			switch (error) {
				case ERROR_PIPE_CONNECTED:
					// The client connected in the time between create named pipe and connect
					// Rare, but possible.
					DebugTrace("ConnectNamedPipe - Connected");
					pipe.IsConnected = true;
					pipe.HasPendingIO = false;
					m_hasAnyClients = true;
					m_activeClientCount++;

					// Signal the event manually to force the update loop to signal on wait all
					// events
					if (!SetEvent(pipe.EventHandle.Get())) {
						throw std::runtime_error(
							std::format(
								"Client already connected -> SetEvent failed: {}", GetLastError()));
					}

					break;
				case ERROR_IO_PENDING:
					DebugTrace("ConnectNamedPipe - Pending");
					pipe.IsConnected = false;
					pipe.HasPendingIO = true;
					break;
				default:
					throw std::runtime_error(std::format("ConnectNamedPipe failed: {}", error));
			}
		}

		/// <summary>
		/// Disconnect from a client and reset the pipe to prepare for a new client to connect.
		/// </summary>
		VOID DisconnectAndReconnect(ServerPipeInstance &pipe) {
			// Disconnect the old pipe instance
			DebugTrace("DisconnectAndReconnect");
			if (!DisconnectNamedPipe(pipe.PipeHandle.Get())) {
				throw std::runtime_error(
					std::format("DisconnectNamedPipe failed: {}", GetLastError()));
			}

			m_activeClientCount--;
			pipe.PartialContent.clear();

			// Connect to a new client
			ConnectToNewClient(pipe);
		}

		void HandlePipeEvent(ServerPipeInstance &pipe) {
			// Check if a pending IO operation requires a call to get Overlapped result
			DebugTrace("HandlePipeEvent");
			if (pipe.HasPendingIO) {
				bool shouldWait = false;
				DWORD bytesTransferred = 0;
				DebugTrace("HandlePipeEvent - GetOverlappedResult");
				bool overlappedResult = GetOverlappedResult(
					pipe.PipeHandle.Get(), &pipe.Overlap, &bytesTransferred, shouldWait);

				if (!pipe.IsConnected) {
					if (!overlappedResult) {
						throw std::runtime_error(
							std::format(
								"GetOverlappedResult failed when connecting: {}", GetLastError()));
					}

					// Connected to a new client
					// Fall through and perform an initial read check
					DebugTrace("HandlePipeEvent - GetOverlappedResult - Connected");
					pipe.IsConnected = true;
					m_hasAnyClients = true;
					m_activeClientCount++;
				} else {
					// Check if the client is gone
					DebugTrace("HandlePipeEvent - GetOverlappedResult - Read Finished");
					if (!overlappedResult || bytesTransferred == 0) {
						DebugTrace(
							"HandlePipeEvent - GetOverlappedResult - Error: {}", GetLastError());
						DisconnectAndReconnect(pipe);
						return;
					}

					DWORD expectedSize = pipe.Message.ContentSize + sizeof(Message::Type) +
										 sizeof(Message::ContentSize);
					if (bytesTransferred != expectedSize) {
						DebugTrace("HandlePipeEvent - GetOverlappedResult - Size Mismatched");
						DisconnectAndReconnect(pipe);
						return;
					}

					// Otherwise the Pending read has finished successfully
					LogMessage(pipe);
				}
			}

			// If we are connected attempt to perform a read
			if (pipe.IsConnected) {
				// Read the next message
				DebugTrace("HandlePipeEvent - ReadFile");
				DWORD bytesRead = 0;
				if (!ReadFile(
						pipe.PipeHandle.Get(),
						&pipe.Message,
						sizeof(pipe.Message),
						&bytesRead,
						&pipe.Overlap)) {
					DWORD error = GetLastError();
					switch (error) {
						case ERROR_IO_PENDING:
							DebugTrace("HandlePipeEvent - ReadFile - Pending");
							pipe.HasPendingIO = true;
							break;
						case ERROR_BROKEN_PIPE:
							// The client is gone
							DebugTrace("HandlePipeEvent - ReadFile - Pipe Ended");
							DisconnectAndReconnect(pipe);
							break;
						default:
							// Unknown error
							DebugTrace("HandlePipeEvent - ReadFile - Error: {}", GetLastError());
							DisconnectAndReconnect(pipe);
							break;
					}

					return;
				}

				if (bytesRead == 0) {
					throw std::runtime_error("Bytes read did not match expected");
				}

				DWORD expectedSize =
					pipe.Message.ContentSize + sizeof(Message::Type) + sizeof(Message::ContentSize);
				if (bytesRead != expectedSize) {
					throw std::runtime_error(
						"HandlePipeEvent - GetOverlappedResult - Size Mismatched");
				}

				LogMessage(pipe);
				pipe.HasPendingIO = false;
			}
		}

		void LogMessage(ServerPipeInstance &pipe) {
			DebugTrace("LogMessage");
			auto &message = pipe.Message;
			auto &partial = pipe.PartialContent;

			if (message.Type == MessageType::Part) {
				// No real message should come close to this
				const size_t MaxContentSize = 1024 * 1024;
				if (partial.size() + message.ContentSize > MaxContentSize)
					throw std::runtime_error("A monitor message is too large");

				partial.insert(
					partial.end(), message.Content, message.Content + message.ContentSize);
			} else {
				const uint8_t *content = message.Content;
				auto contentSize = message.ContentSize;
				if (!partial.empty()) {
					partial.insert(
						partial.end(), message.Content, message.Content + message.ContentSize);
					content = partial.data();
					contentSize = static_cast<uint32_t>(partial.size());
				}

				// Ignore all messages if partial monitor is enabled
				if (!m_partialMonitor) {
					m_eventListener.LogMessage(message.Type, content, contentSize);
				}

				partial.clear();
			}
		}

		void CleanupConnections() {
			DebugTrace("CleanupConnections");
			for (auto i = 0u; i < m_pipes.size(); i++) {
				m_pipes[i].EventHandle.Close();
				m_rawEventHandles[i] = NULL;
				m_pipes[i].Overlap.hEvent = NULL;
				m_pipes[i].PipeHandle.Close();
			}
		}

		void DebugTrace(std::string_view message, uint32_t value) {
#ifdef TRACE_MONITOR_HOST
			std::cout << "Monitor-HOST: " << message << " " << value << std::endl;
#else
			(message);
			(value);
#endif
		}

		void DebugTrace(std::string_view message) {
#ifdef TRACE_MONITOR_HOST
			std::cout << "Monitor-HOST: " << message << std::endl;
#else
			(message);
#endif
		}
	};

	std::atomic<int32_t> WindowsMonitorProcess::s_uniqueChildId = 0;
}
