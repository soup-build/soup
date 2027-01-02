// <copyright file="windows-monitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "windows-detour-event-listener.h"
#include "windows-system-access-monitor.h"
#include "windows-system-logger-monitor.h"
#include "windows-system-monitor-fork.h"

namespace Monitor::Windows {
	/// <summary>
	/// The Pipe Server Instance that keeps track of the required state for each individual
	/// connection to a client. It must not move or go away while HasPendingIO is set.
	/// </summary>
	struct ServerPipeInstance {
		OVERLAPPED Overlap = {};
		Opal::System::SmartHandle PipeHandle;
		Message Message;

		// The content received so far of a message that is sent in several parts
		std::vector<uint8_t> PartialContent;
		bool IsConnected = false;
		bool HasPendingIO = false;
	};

	/// <summary>
	/// A windows platform specific monitor process executable
	/// </summary>
	class WindowsMonitorProcess : public Opal::System::IProcess {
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
		std::string m_pipeName;
		Opal::System::SmartHandle m_completionPort;

		// The pipe instances that are kept ready for the next processes to connect
		static constexpr size_t FreePipeCount = 4;
		std::vector<std::unique_ptr<ServerPipeInstance>> m_pipes;
		size_t m_maxConnections;
		size_t m_activeClientCount;
		bool m_hasAnyClients;

		// The worker thread is not to wait for the open connections to close
		std::atomic<bool> m_isAbandoned;

		// Written by the worker thread, read once it has ended
		bool m_isCleanupFailed;
		bool m_isMessageLost;
		std::vector<DWORD> m_connectedProcessIds;
		std::atomic<bool> m_workerFailed;
		std::exception_ptr m_workerException = nullptr;

		// Holds the process and everything it starts
		Opal::System::SmartHandle m_jobHandle;

		// Processes that were still running when the main process had ended
		std::vector<DWORD> m_endedProcessIds;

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
			std::vector<Path> allowedWriteAccess,
			size_t maxConnections)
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
			  m_workerThread(),
			  m_pipeName(),
			  m_completionPort(),
			  m_pipes(),
			  m_maxConnections(maxConnections),
			  m_activeClientCount(0),
			  m_hasAnyClients(false),
			  m_isAbandoned(false),
			  m_isCleanupFailed(false),
			  m_isMessageLost(false),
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
			  m_exitCode(-1) {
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

			try {
				// Initialize the pipes so they are ready for the process and the worker thread
				InitializePipes(payload.nTraceProcessId, payload.nTraceChildId);

				// Create the worker thread that will act as the pipe server
				m_workerThread = std::thread(&WindowsMonitorProcess::WorkerThread, std::ref(*this));
			} catch (...) {
				// There is no worker thread to do this
				CleanupConnections();
				throw;
			}

			// Restart the process
			if (ResumeThread(m_threadHandle.Get()) == static_cast<DWORD>(-1)) {
				// It would stay suspended, and the wait for it would never end
				auto error = GetLastError();
				TerminateJobObject(m_jobHandle.Get(), KilledExitCode);
				StopWorkerThread(true);
				throw std::runtime_error(std::format("ResumeThread failed: {}", error));
			}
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

			// The worker thread has to end before an error is passed on
			auto waitException = std::exception_ptr();
			try {
				WaitForMainProcess();
			} catch (...) {
				waitException = std::current_exception();
				TerminateJobObject(m_jobHandle.Get(), KilledExitCode);
			}

			// Anything still running would write files no one records
			auto isAllEnded = EndRemainingProcesses();

			// Close the child write handle to ensure we stop reading
			m_stdOutWriteHandle.Close();
			m_stdErrWriteHandle.Close();

			// Wait for the worker thread to exit, it reads the output too
			auto stopError = StopWorkerThread(isAllEnded);
			ReadAllAvailableStandardOutput();

			if (m_workerFailed) {
				std::rethrow_exception(m_workerException);
			}

			if (waitException != nullptr) {
				std::rethrow_exception(waitException);
			}

			if (!isAllEnded) {
				throw std::runtime_error(
					"Processes of the operation could not be ended, the build cannot continue");
			}

			if (stopError != ERROR_SUCCESS) {
				throw std::runtime_error(
					std::format("PostQueuedCompletionStatus failed: {}", stopError));
			}

			// Nothing was seen of a program that succeeded, recording that would keep it from
			// running again. One that failed has its own error and is not recorded.
			if (m_exitCode == 0 && !m_hasAnyClients && !m_partialMonitor) {
				throw std::runtime_error(
					std::format(
						"The program could not be monitored, the files it used are unknown: {}",
						m_executable.ToString()));
			}

			// Recording what is known would leave out an input or an output
			if (m_exitCode == 0 && m_isMessageLost) {
				throw std::runtime_error(
					"A process of the operation ended while it reported what it did, the files it "
					"used are unknown");
			}

			if (m_exitCode == 0 && m_eventListener.HasClientError()) {
				throw std::runtime_error(
					"A process of the operation could not report what it did, the files it used "
					"are unknown");
			}

			if (m_exitCode == 0 && !IsEveryProcessSeen()) {
				throw std::runtime_error(
					"A process that the operation started could not be monitored, the files it "
					"used are unknown");
			}

			// The monitor is in a state that should not exist, do not trust what it recorded.
			// Last, so it does not hide an error of the program or one from above.
			if (m_exitCode == 0 && m_isCleanupFailed) {
				throw std::runtime_error(
					"The connections of the monitor could not be closed, the build cannot continue");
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
				JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
				limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
				if (!SetInformationJobObject(
						m_jobHandle.Get(),
						JobObjectExtendedLimitInformation,
						&limits,
						sizeof(limits))) {
					throw std::runtime_error(
						std::format("SetInformationJobObject failed: {}", GetLastError()));
				}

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
		/// Wait for the main process and get its exit code
		/// </summary>
		void WaitForMainProcess() {
			auto waitResult = WaitForSingleObject(m_processHandle.Get(), INFINITE);

			DebugTrace("WaitForExit Signal");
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
		}

		/// <summary>
		/// Every process that was started with the client in it has connected. One that was
		/// ended before it could had not run any of its own code yet. Ids are used again, so
		/// each connection counts for one process.
		/// </summary>
		bool IsEveryProcessSeen() const {
			auto connected =
				std::multiset<DWORD>(m_connectedProcessIds.begin(), m_connectedProcessIds.end());
			auto result = true;
			for (auto processId : m_eventListener.GetStartedProcessIds()) {
				auto findConnected = connected.find(processId);
				if (findConnected != connected.end())
					connected.erase(findConnected);
				else if (std::find(m_endedProcessIds.begin(), m_endedProcessIds.end(), processId) ==
						 m_endedProcessIds.end())
					result = false;
			}

			return result;
		}

		struct RemainingProcess {
			DWORD Id;
			std::string Name;
			Opal::System::SmartHandle Handle;
		};

		/// <summary>
		/// End whatever the operation left running after its main process exited and
		/// name it in a warning. Returns false when it could not be ended.
		/// </summary>
		bool EndRemainingProcesses() {
			// Must not throw: the caller still has the worker thread to join
			auto isEnded = true;
			try {
				// Names are gone once the processes are
				auto remaining = std::vector<RemainingProcess>();
				auto processIds = GetJobProcessIds();
				for (auto processId : processIds) {
					auto handle = OpenProcess(
						PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, processId);
					if (handle != NULL) {
						// Skip a process that has already exited: Windows keeps it in
						// the job's list for a moment afterwards
						auto processHandle = Opal::System::SmartHandle(handle);
						if (WaitForSingleObject(handle, 0) == WAIT_TIMEOUT) {
							m_endedProcessIds.push_back(processId);
							remaining.push_back(
								RemainingProcess{
									processId,
									GetProcessName(handle),
									std::move(processHandle),
								});
						}
					}
				}

				if (!processIds.empty()) {
					// Terminate on every pass: a process that was being created during
					// the last one can still show up
					const DWORD GiveUpMilliseconds = 10000;
					auto start = GetTickCount64();
					DWORD terminateError = 0;
					auto isDone = false;
					while (!isDone) {
						if (!TerminateJobObject(m_jobHandle.Get(), KilledExitCode))
							terminateError = GetLastError();

						auto leftIds = GetJobProcessIds();
						for (auto processId : leftIds) {
							// The first list can have one that had already exited by itself
							if (std::find(processIds.begin(), processIds.end(), processId) ==
								processIds.end())
								m_endedProcessIds.push_back(processId);
						}

						if (leftIds.empty()) {
							isDone = true;
						} else if (GetTickCount64() - start > GiveUpMilliseconds) {
							isEnded = false;
							isDone = true;
						} else {
							Sleep(10);
						}
					}

					auto names = std::string();
					for (auto &process : remaining) {
						if (!names.empty())
							names += ", ";
						names += std::format("{} ({})", process.Name, process.Id);
					}

					auto count = remaining.size();
					if (!isEnded) {
						Log::Warning(
							"{} process(es) of the operation had not exited when the main "
							"process ended and could not be ended (error {}): {}",
							count,
							terminateError,
							names);
					} else if (count > 0) {
						Log::Warning(
							"{} process(es) of the operation had not exited when the main "
							"process ended and were killed: {}",
							count,
							names);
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
		/// The executable's file name of a process, for a message
		/// </summary>
		static std::string GetProcessName(HANDLE processHandle) {
			auto result = std::string("unknown");
			auto path = std::string(32768, '\0');
			auto length = static_cast<DWORD>(path.size());
			if (QueryFullProcessImageNameA(processHandle, 0, path.data(), &length)) {
				auto name = std::string_view(path.data(), length);
				auto separator = name.find_last_of("\\/");
				if (separator != std::string_view::npos)
					name = name.substr(separator + 1);
				result = std::string(name);
			}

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
		/// Let the worker thread finish what the processes sent and wait for it to end.
		/// Returns the error when it could not be told to.
		/// </summary>
		DWORD StopWorkerThread(bool isAllEnded) {
			// A process that could not be ended may stay connected, do not wait for it
			if (!isAllEnded)
				m_isAbandoned = true;

			// This is queued behind every client that connected. Without it the worker
			// thread sees that it is abandoned the next time it stops waiting.
			DWORD error = ERROR_SUCCESS;
			if (!PostQueuedCompletionStatus(m_completionPort.Get(), 0, 0, nullptr)) {
				error = GetLastError();
				m_isAbandoned = true;
			}

			m_workerThread.join();
			m_completionPort.Close();

			return error;
		}

		/// <summary>
		/// The main entry point for the worker thread that will monitor incoming messages from all
		/// client connections.
		/// </summary>
		void WorkerThread() {
			try {
				DebugTrace("WorkerThread Start");

				// Read until the processes have ended and everything they sent is handled
				const DWORD DrainMilliseconds = 10000;
				ULONGLONG stopTime = 0;
				auto outputTime = GetTickCount64();
				auto isStopping = false;
				while ((!isStopping || m_activeClientCount > 0) && !m_isAbandoned) {
					// Wait for a client to connect, write to an open connection or disconnect
					DWORD timeoutMilliseconds = 1000;
					DWORD bytesTransferred = 0;
					ULONG_PTR key = 0;
					OVERLAPPED *overlapped = nullptr;
					DebugTrace("WorkerThread GetQueuedCompletionStatus");
					auto isSuccess = GetQueuedCompletionStatus(
						m_completionPort.Get(),
						&bytesTransferred,
						&key,
						&overlapped,
						timeoutMilliseconds);
					DWORD error = isSuccess ? ERROR_SUCCESS : GetLastError();
					if (overlapped != nullptr) {
						auto &pipe = *reinterpret_cast<ServerPipeInstance *>(key);
						HandlePipeEvent(pipe, error, bytesTransferred);
						AddFreePipes();
					} else if (isSuccess) {
						DebugTrace("WorkerThread Stopping");
						isStopping = true;
						stopTime = GetTickCount64();
					} else if (error == WAIT_TIMEOUT) {
						// The connections of processes that have ended close by themselves
						if (isStopping && GetTickCount64() - stopTime > DrainMilliseconds) {
							throw std::runtime_error(
								"A connection to the monitor is still open after the processes "
								"of the operation ended");
						}
					} else {
						throw std::runtime_error(
							std::format("GetQueuedCompletionStatus failed: {}", error));
					}

					// Also while messages keep coming, a process that has filled the pipe of its
					// output waits for this
					// TODO: Look into using events or peeking
					auto isQuiet = overlapped == nullptr && !isSuccess;
					if (isQuiet || GetTickCount64() - outputTime >= timeoutMilliseconds) {
						ReadAllAvailableStandardOutput();
						outputTime = GetTickCount64();
					}
				}

				if (!m_hasAnyClients)
					m_eventListener.LogError("Main process never connected");
			} catch (...) {
				DebugTrace("WorkerThread Failed");
				m_workerException = std::current_exception();
				m_workerFailed = true;

				// Nothing listens to the processes from here on. End them, so the wait for the
				// main one returns and passes the error on, and they cannot do work that goes
				// unrecorded.
				if (!TerminateJobObject(m_jobHandle.Get(), KilledExitCode))
					TerminateProcess(m_processHandle.Get(), KilledExitCode);
			}

			// Cleanup
			m_isCleanupFailed = !CleanupConnections();
		}

		/// <summary>
		/// Initialize the default set of connections
		/// </summary>
		void InitializePipes(int32_t traceProcessId, int32_t traceChildId) {
			DebugTrace("InitializePipes");
			m_pipeName = std::format("{}.{}.{}", TBLOG_PIPE_NAMEA, traceProcessId, traceChildId);

			// One queue for the events of all pipes, it has no limit on their number
			DWORD concurrentThreads = 1;
			auto completionPort =
				CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, concurrentThreads);
			if (completionPort == NULL) {
				throw std::runtime_error(
					std::format("CreateIoCompletionPort failed: {}", GetLastError()));
			}

			m_completionPort = Opal::System::SmartHandle(completionPort);

			AddFreePipes();
		}

		/// <summary>
		/// Keep a few pipe instances without a client. A process that finds none waits, and
		/// gives up when that takes too long.
		/// </summary>
		void AddFreePipes() {
			while (m_pipes.size() - m_activeClientCount < FreePipeCount) {
				// Has its own allocation, the system holds on to its address
				m_pipes.push_back(std::make_unique<ServerPipeInstance>());
				auto &pipe = *m_pipes.back();
				pipe.PipeHandle = CreateNamedPipeInstance();

				auto key = reinterpret_cast<ULONG_PTR>(&pipe);
				if (CreateIoCompletionPort(
						pipe.PipeHandle.Get(), m_completionPort.Get(), key, 0) == NULL) {
					throw std::runtime_error(
						std::format("CreateIoCompletionPort for pipe failed: {}", GetLastError()));
				}

				ConnectToNewClient(pipe);
			}
		}

		/// <summary>
		/// Create a single instance of the named pipe that will allow a
		/// single client to connect to the pipe server.
		/// </summary>
		Opal::System::SmartHandle CreateNamedPipeInstance() {
			DebugTrace("CreateNamedPipeInstance");

			// Open in Read-Only mode with overlapped operations enabled
			// Turn on message type pipe in read mode with blocking waits
			DWORD openMode = PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED;
			DWORD pipeMode =
				PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS;

			// Fail when another program already has a pipe with this name
			if (m_pipes.size() == 1)
				openMode |= FILE_FLAG_FIRST_PIPE_INSTANCE;

			DWORD maxInstances = PIPE_UNLIMITED_INSTANCES;
			DWORD outBufferSize = 0;
			DWORD inBufferSize = 0;
			DWORD defaultTimeOut = 20000;
			HANDLE hPipe = CreateNamedPipeA(
				m_pipeName.c_str(),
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
		/// Wait for a new client. One that is already there is read from right away.
		/// </summary>
		void ConnectToNewClient(ServerPipeInstance &pipe) {
			auto isStarted = false;
			while (!isStarted) {
				// Connect to the pipe
				DebugTrace("ConnectNamedPipe");
				if (ConnectNamedPipe(pipe.PipeHandle.Get(), &pipe.Overlap)) {
					// Asynchronous call to Connect Named Pipe always return zero
					throw std::runtime_error("ConnectNamedPipe should not succeed.");
				}

				// Check the error to determine the actual result
				auto error = GetLastError();
				switch (error) {
					case ERROR_IO_PENDING:
						DebugTrace("ConnectNamedPipe - Pending");
						pipe.HasPendingIO = true;
						isStarted = true;
						break;
					case ERROR_PIPE_CONNECTED:
					case ERROR_NO_DATA:
						// The client connected in the time between create named pipe and connect,
						// and with no data it is already gone again. What it sent is still there.
						// Rare, but possible. Nothing is queued for it.
						DebugTrace("ConnectNamedPipe - Connected");
						AddClient(pipe);
						isStarted = TryStartRead(pipe);
						if (!isStarted)
							RemoveClient(pipe);
						break;
					default:
						throw std::runtime_error(std::format("ConnectNamedPipe failed: {}", error));
				}
			}
		}

		void AddClient(ServerPipeInstance &pipe) {
			ULONG processId = 0;
			if (!GetNamedPipeClientProcessId(pipe.PipeHandle.Get(), &processId)) {
				throw std::runtime_error(
					std::format("GetNamedPipeClientProcessId failed: {}", GetLastError()));
			}

			m_connectedProcessIds.push_back(processId);
			pipe.IsConnected = true;
			m_hasAnyClients = true;
			m_activeClientCount++;
			if (m_activeClientCount > m_maxConnections) {
				throw std::runtime_error(
					std::format(
						"The operation has more than {} processes running at the same time, the "
						"monitor cannot follow more",
						m_maxConnections));
			}
		}

		/// <summary>
		/// Disconnect from a client that is gone, so the pipe can be used for a new one.
		/// </summary>
		void RemoveClient(ServerPipeInstance &pipe) {
			DebugTrace("RemoveClient");
			if (!DisconnectNamedPipe(pipe.PipeHandle.Get())) {
				throw std::runtime_error(
					std::format("DisconnectNamedPipe failed: {}", GetLastError()));
			}

			// The rest of a message never came. With a partial monitor no message is used.
			if (!pipe.PartialContent.empty() && !m_partialMonitor)
				m_isMessageLost = true;

			pipe.IsConnected = false;
			pipe.PartialContent.clear();
			m_activeClientCount--;
		}

		/// <summary>
		/// Handle the end of the one operation that was pending on the pipe and start the next.
		/// There is never more than one, which keeps the messages of a client in order.
		/// </summary>
		void HandlePipeEvent(ServerPipeInstance &pipe, DWORD error, DWORD bytesTransferred) {
			DebugTrace("HandlePipeEvent");
			pipe.HasPendingIO = false;

			auto isClientGone = false;
			if (!pipe.IsConnected) {
				if (error != ERROR_SUCCESS) {
					throw std::runtime_error(
						std::format("Connecting to a monitored process failed: {}", error));
				}

				DebugTrace("HandlePipeEvent - Connected");
				AddClient(pipe);
			} else if (error == ERROR_BROKEN_PIPE) {
				// Everything the client sent was read before this
				DebugTrace("HandlePipeEvent - Pipe Ended");
				isClientGone = true;
			} else if (error != ERROR_SUCCESS) {
				throw std::runtime_error(
					std::format("Reading a monitor message failed: {}", error));
			} else {
				DebugTrace("HandlePipeEvent - Read Finished");
				auto expectedSize = sizeof(Message::Type) + sizeof(Message::ContentSize) +
									size_t(pipe.Message.ContentSize);
				if (bytesTransferred != expectedSize)
					throw std::runtime_error("The size of a monitor message is not as expected");

				LogMessage(pipe);
			}

			if (!isClientGone)
				isClientGone = !TryStartRead(pipe);

			if (isClientGone) {
				RemoveClient(pipe);
				ConnectToNewClient(pipe);
			}
		}

		/// <summary>
		/// Start to read the next message. Returns false when the client is gone.
		/// </summary>
		bool TryStartRead(ServerPipeInstance &pipe) {
			DebugTrace("TryStartRead");
			auto isStarted = true;
			if (!ReadFile(
					pipe.PipeHandle.Get(),
					&pipe.Message,
					sizeof(pipe.Message),
					nullptr,
					&pipe.Overlap)) {
				auto error = GetLastError();
				if (error == ERROR_BROKEN_PIPE)
					isStarted = false;
				else if (error != ERROR_IO_PENDING)
					throw std::runtime_error(std::format("ReadFile failed: {}", error));
			}

			// A read that finished right away is queued like one that did not
			pipe.HasPendingIO = isStarted;
			return isStarted;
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

		/// <summary>
		/// Close every pipe. The system writes to an instance until its pending operation has
		/// ended, so cancel them all and wait for the end of each before they are freed.
		/// Returns false when some did not end in time.
		/// </summary>
		bool CleanupConnections() {
			DebugTrace("CleanupConnections");
			size_t pendingCount = 0;
			for (auto &pipe : m_pipes) {
				if (pipe->HasPendingIO) {
					// Fails when the operation just ended, that is in the queue as well. After
					// any other failure it may never end, which the wait below allows for.
					CancelIoEx(pipe->PipeHandle.Get(), &pipe->Overlap);
					pendingCount++;
				}
			}

			const ULONGLONG GiveUpMilliseconds = 10000;
			auto start = GetTickCount64();
			auto isGivenUp = false;
			while (pendingCount > 0 && !isGivenUp) {
				// The limit is on all of them together
				auto elapsed = GetTickCount64() - start;
				auto timeoutMilliseconds = static_cast<DWORD>(
					elapsed < GiveUpMilliseconds ? GiveUpMilliseconds - elapsed : 0);
				DWORD bytesTransferred = 0;
				ULONG_PTR key = 0;
				OVERLAPPED *overlapped = nullptr;
				auto isSuccess = GetQueuedCompletionStatus(
					m_completionPort.Get(),
					&bytesTransferred,
					&key,
					&overlapped,
					timeoutMilliseconds);
				if (overlapped != nullptr) {
					auto &pipe = *reinterpret_cast<ServerPipeInstance *>(key);
					if (pipe.HasPendingIO) {
						pipe.HasPendingIO = false;
						pendingCount--;
					}
				} else if (!isSuccess) {
					isGivenUp = true;
				}
			}

			for (auto &pipe : m_pipes) {
				pipe->PipeHandle.Close();

				// Not known to have ended, which should never happen. Leaking the instance,
				// with the message and overlapped data in it, is better than the system
				// writing to memory that is used for something else.
				if (pipe->HasPendingIO)
					pipe.release();
			}

			m_pipes.clear();

			return pendingCount == 0;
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
