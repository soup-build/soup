// <copyright file="build-evaluate-engine.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <format>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

export module Soup.Core:BuildEvaluateEngine;

import :BuildEvaluateGraphState;
import :BuildFailedException;
import :BuildHistoryChecker;
import :BuildObservedStateChecker;
import :FileSystemState;
import :IEvaluateEngine;
import :OperationInfo;
import :OperationGraph;
import :OperationResult;
import :OperationResults;
import :SystemAccessTracker;
import Monitor.Host;
import Opal;

using namespace Opal;

namespace Soup::Core {
	/// <summary>
	/// The core build evaluation engine that knows how to perform a build from
	/// a provided Operation Graph.
	/// </summary>
	export class BuildEvaluateEngine : public IEvaluateEngine {
	private:
		unsigned int _threadCount;
		bool _forceRebuild;
		bool _disableMonitor;
		bool _partialMonitor;

		// Shared Runtime State
		FileSystemState &_fileSystemState;
		BuildHistoryChecker _stateChecker;
		BuildObservedStateChecker _observedStateChecker;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref="BuildEvaluateEngine"/>
		/// class.
		/// </summary>
		BuildEvaluateEngine(
			unsigned int threadCount,
			bool forceRebuild,
			bool disableMonitor,
			bool partialMonitor,
			FileSystemState &fileSystemState)
			: _threadCount(threadCount),
			  _forceRebuild(forceRebuild),
			  _disableMonitor(disableMonitor),
			  _partialMonitor(partialMonitor),
			  _fileSystemState(fileSystemState),
			  _stateChecker(fileSystemState),
			  _observedStateChecker(fileSystemState) {
		}

		/// <summary>
		/// Execute the entire operation graph that is referenced by this build
		/// evaluate engine
		/// </summary>
		bool Evaluate(
			OperationGraph &operationGraph,
			OperationResults &operationResults,
			const Path &temporaryDirectory,
			const std::vector<Path> &globalAllowedReadAccess,
			const std::vector<Path> &globalAllowedWriteAccess,
			std::optional<std::function<ValueTable(std::string_view)>> processStdOut) override {
			const auto &rootOperations = operationGraph.GetRootOperationIds();

			if (!rootOperations.empty()) {
				// Run all build operations in the correct order with
				// incremental build checks
				Log::Diag("Build evaluation start {}", _threadCount);
				auto evaluateState = BuildEvaluateGraphState(
					operationGraph,
					operationResults,
					_fileSystemState,
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					processStdOut);

				// Initialize the ready set from the root operations
				evaluateState.AddReadyOperations(rootOperations);

				auto workerThreads = std::vector<std::thread>();
				for (auto i = 1u; i <= _threadCount; i++) {
					workerThreads.push_back(
						std::thread(
							&BuildEvaluateEngine::WorkerThread, this, std::ref(evaluateState), i));
				}

				// Ensure all other workers have finished
				for (auto &worker : workerThreads) {
					worker.join();
				}

				Log::Diag("Build evaluation end");
				return evaluateState.DidAnyEvaluate();
			} else {
				Log::Diag("Build evaluation skipped");
				return false;
			}
		}

	private:
		void WorkerThread(BuildEvaluateGraphState &evaluateState, size_t id) {
			Log::Diag("Worker thread start {}", id);

			// Process all operations until non are available
			auto operationState = evaluateState.WaitNextOperation();
			while (operationState.has_value()) {
				try {
					// Evaluate the current operation
					CheckExecuteOperation(evaluateState, operationState.value());

					// Scan the children for those ready to be built
					evaluateState.RegisterReadyChildren(operationState.value().Info.get());

					// Pop the next operation available or wait for one to be
					// queued up
					operationState = evaluateState.WaitNextOperation();
				} catch (...) {
					evaluateState.SetError(std::current_exception());
					Log::Diag("Worker thread error {}", id);
					return;
				}
			}

			Log::Diag("Worker thread end {}", id);
		}

		/// <summary>
		/// Check if an individual operation has been run and execute if
		/// required
		/// </summary>
		void CheckExecuteOperation(
			BuildEvaluateGraphState &evaluateState, const CurrentOperationState operationState) {
			const OperationInfo &operationInfo = operationState.Info.get();

			// Check if each source file is out of date and requires a rebuild
			Log::Diag("Check for previous operation invocation");

			// Check if this operation was run before
			auto buildRequired = false;
			if (operationState.PreviousResult && operationState.PreviousResult->WasSuccessfulRun) {
				Log::Diag("Previous successful result {}", FormatUtils::FormatTime(operationState.PreviousResult->EvaluateTime));

				// Check if the executable has changed since the last run
				bool executableOutOfDate = false;
				if (operationInfo.Command.Executable != Path("./writefile.exe")) {
					// Only check for "real" executables
					auto executableFileId = _fileSystemState.ToFileId(
						operationInfo.Command.Executable,
						operationInfo.Command.WorkingDirectory);
					if (_stateChecker.IsOutdated(
							operationState.PreviousResult->EvaluateTime, executableFileId)) {
						Log::Diag("Executable out of date");
						executableOutOfDate = true;
					}
				}

				// Perform the incremental build checks
				if (executableOutOfDate ||
					_stateChecker.IsOutdated(
						operationState.PreviousResult->EvaluateTime,
						operationState.PreviousResult->ObservedInput) ||
					_stateChecker.IsAnyDirectoryAltered(
						operationState.PreviousResult->EvaluateTime,
						operationState.PreviousResult->ObservedEnumeratedDirectory) ||
					_stateChecker.IsOutdated(
						operationState.PreviousResult->EvaluateTime,
						operationState.PreviousResult->ObservedOutput)) {
					buildRequired = true;
				} else {
					if (_forceRebuild) {
						Log::HighPriority("Up to date: Force Build");
						buildRequired = true;
					} else {
						Log::Info("Up to date");
					}
				}
			} else {
				// The build command has not been run before
				Log::Info("Operation has no successful previous invocation");
				buildRequired = true;
			}

			if (buildRequired) {
				Log::HighPriority(operationInfo.Title);
				auto messageBuilder = std::stringstream();
				messageBuilder << "Execute: ["
							   << operationInfo.Command.WorkingDirectory.ToString() << "] ";
				messageBuilder << operationInfo.Command.Executable.ToString();
				for (auto &argument : operationInfo.Command.Arguments)
					messageBuilder << " " << argument;

				Log::Diag(messageBuilder.str());

				auto operationResult = OperationResult();
				auto deleted = std::vector<std::string>();

				// An earlier successful result must not survive a run that fails
				evaluateState.RemoveOperationResult(operationInfo.Id);

				// Check for special in-process write operations
				if (operationInfo.Command.Executable == Path("./writefile.exe")) {
					ExecuteWriteFileOperation(operationInfo, operationResult);
				} else {
					ExecuteOperation(
						evaluateState.TemporaryDirectory,
						evaluateState.GlobalAllowedReadAccess,
						evaluateState.GlobalAllowedWriteAccess,
						evaluateState.ProcessStdOut,
						operationInfo,
						operationResult,
						deleted);
				}

				// Ensure there are no new dependencies
				_observedStateChecker.VerifyObservedState(
					evaluateState, operationInfo, operationResult, deleted);

				evaluateState.UpdateOperationResult(operationInfo.Id, std::move(operationResult));
			} else {
				Log::Info(operationInfo.Title);
			}
		}

		/// <summary>
		/// Execute a single build operation
		/// </summary>
		void ExecuteWriteFileOperation(
			const OperationInfo &operationInfo, OperationResult &operationResult) {
			Log::Info("Execute InProcess WriteFile");

			// Pull out the file path argument
			if (operationInfo.Command.Arguments.size() != 2) {
				Log::Error("WriteFile path argument malformed");
				throw BuildFailedException();
			}

			auto fileName = Path(operationInfo.Command.Arguments[0]);
			Log::Info("WritFile: {}", fileName.ToString());

			auto filePath =
				fileName.HasRoot() ? fileName : operationInfo.Command.WorkingDirectory + fileName;
			auto &content = operationInfo.Command.Arguments[1];

			{
				// Open the file to write to, and close it before the evaluate time is
				// taken so the write time can never be later than the recorded time
				auto file = System::IFileSystem::Current().OpenWrite(filePath, false);
				file->GetOutStream() << content;
				file->Close();
			}

			operationResult.ObservedInput = {};
			operationResult.ObservedOutput = {
				_fileSystemState.ToFileId(filePath, operationInfo.Command.WorkingDirectory),
			};

			// Mark this operation as successful to enable future incremental
			// builds
			operationResult.WasSuccessfulRun = true;
			operationResult.EvaluateTime = System::ISystem::Current().GetCurrentTime();

			// Ensure the File System State is notified of any output files that
			// have changed
			_fileSystemState.InvalidateFileWriteTimes(operationResult.ObservedOutput);
			_fileSystemState.InvalidateParentDirectoryWriteTimes(operationResult.ObservedOutput);
		}

		/// <summary>
		/// The observed paths, each settled as a file or a directory. The file system is
		/// asked about a path the monitor did not know the kind of.
		/// </summary>
		std::vector<Path> ResolveObservedPaths(
			const std::map<std::string, Monitor::PathKind> &observed,
			const std::map<std::string, Monitor::PathKind> &written,
			const Path &workingDirectory) {
			auto result = std::vector<Path>();
			for (auto &[name, kind] : observed) {
				auto path = Path::Parse(name);
				if (kind == Monitor::PathKind::Unknown) {
					auto fileId = _fileSystemState.ToFileId(path, workingDirectory);

					// What is known about a path the operation wrote is from before it ran
					if (written.contains(name))
						_fileSystemState.InvalidateFileWriteTimes({fileId});

					bool isDirectory = false;
					_fileSystemState.GetLastWriteTime(fileId, isDirectory);
					if (isDirectory)
						path = Path::Parse(name + "/");
				}

				result.push_back(std::move(path));
			}

			return result;
		}

		/// <summary>
		/// Execute a single build operation
		/// </summary>
		void ExecuteOperation(
			const Path &temporaryDirectory,
			const std::vector<Path> &globalAllowedReadAccess,
			const std::vector<Path> &globalAllowedWriteAccess,
			std::optional<std::function<ValueTable(std::string_view)>> processStdOut,
			const OperationInfo &operationInfo,
			OperationResult &operationResult,
			std::vector<std::string> &deleted) {
			auto monitor = std::make_shared<SystemAccessTracker>();

			// Add the temp folder to the environment
			auto environment = std::map<std::string, std::string>();
			environment.emplace("TEMP", temporaryDirectory.ToString());
			environment.emplace("TMP", temporaryDirectory.ToString());

			// Allow access to the declared inputs/outputs
			bool enableAccessChecks = true;
			auto allowedReadAccess = std::vector<Path>();
			auto allowedWriteAccess = std::vector<Path>();
			if (enableAccessChecks) {
				allowedReadAccess = _fileSystemState.GetFilePaths(operationInfo.ReadAccess);
				allowedWriteAccess = _fileSystemState.GetFilePaths(operationInfo.WriteAccess);
			}

			// Allow access to the global overrides
			std::copy(
				globalAllowedReadAccess.begin(),
				globalAllowedReadAccess.end(),
				std::back_inserter(allowedReadAccess));
			std::copy(
				globalAllowedWriteAccess.begin(),
				globalAllowedWriteAccess.end(),
				std::back_inserter(allowedWriteAccess));

			Log::Diag("Allowed Read Access:");
			for (auto &file : allowedReadAccess)
				Log::Diag(file.ToString());
			Log::Diag("Allowed Write Access:");
			for (auto &file : allowedWriteAccess)
				Log::Diag(file.ToString());

			std::shared_ptr<System::IProcess> process = nullptr;
			if (_disableMonitor) {
				process = System::IProcessManager::Current().CreateProcess(
					operationInfo.Command.Executable,
					operationInfo.Command.Arguments,
					operationInfo.Command.WorkingDirectory,
					true);
			} else {
				process = Monitor::IMonitorProcessManager::Current().CreateMonitorProcess(
					operationInfo.Command.Executable,
					operationInfo.Command.Arguments,
					operationInfo.Command.WorkingDirectory,
					environment,
					monitor,
					enableAccessChecks,
					_partialMonitor,
					std::move(allowedReadAccess),
					std::move(allowedWriteAccess));
			}

			process->Start();
			process->WaitForExit();

			auto stdOut = process->GetStandardOutput();
			auto stdErr = process->GetStandardError();
			auto exitCode = process->GetExitCode();

			// Check the result of the monitor
			monitor->VerifyResult();

			if (!stdOut.empty()) {
				// Upgrade output to a warning if the command fails
				if (exitCode != 0)
					Log::Warning(stdOut);
				else
					Log::Diag(stdOut);
			}

			// If there was any error output then the build failed
			// TODO: Find warnings + errors
			if (!stdErr.empty()) {
				Log::Error(stdErr);
			}

			if (exitCode == 0) {
				// Save off the build graph for future builds
				auto observedOutput = monitor->GetOutput();
				auto input = ResolveObservedPaths(
					monitor->GetInput(), observedOutput, operationInfo.Command.WorkingDirectory);
#ifdef TRACE_FILE_SYSTEM_STATE
				for (auto &path : input)
					Log::Diag("ObservedInput: {}", path.ToString());
#endif

				auto enumeratedDirectory = std::vector<Path>();
				for (auto &[name, kind] : monitor->GetEnumeratedDirectory()) {
					auto path = Path::Parse(name);
#ifdef TRACE_FILE_SYSTEM_STATE
					Log::Diag("ObservedEnumeratedDirectory: {}", path.ToString());
#endif
					enumeratedDirectory.push_back(std::move(path));
				}

				auto output = ResolveObservedPaths(
					observedOutput, observedOutput, operationInfo.Command.WorkingDirectory);
#ifdef TRACE_FILE_SYSTEM_STATE
				for (auto &path : output)
					Log::Diag("ObservedOutput: {}", path.ToString());
#endif

				operationResult.ObservedInput =
					_fileSystemState.ToFileIds(input, operationInfo.Command.WorkingDirectory);
				operationResult.ObservedEnumeratedDirectory = _fileSystemState.ToFileIds(
					enumeratedDirectory, operationInfo.Command.WorkingDirectory);
				operationResult.ObservedOutput =
					_fileSystemState.ToFileIds(output, operationInfo.Command.WorkingDirectory);

				// Deleted and transient files are both considered changes to a directory
				auto removed = std::vector<FileId>();
				auto transient = monitor->GetTransient();
				for (auto &[name, kind] : monitor->GetDeleted())
					deleted.push_back(name);

				for (auto &value : deleted) {
					removed.push_back(_fileSystemState.ToFileId(
						Path::Parse(value), operationInfo.Command.WorkingDirectory));
				}

				for (auto &[name, kind] : transient) {
					removed.push_back(_fileSystemState.ToFileId(
						Path::Parse(name), operationInfo.Command.WorkingDirectory));
				}

				// Mark this operation as successful to enable future
				// incremental builds
				operationResult.WasSuccessfulRun = true;
				operationResult.EvaluateTime = System::ISystem::Current().GetCurrentTime();

				Log::Diag("Operation success: {}", FormatUtils::FormatTime(operationResult.EvaluateTime));

				if (processStdOut.has_value()) {
					operationResult.ObservedValues = processStdOut.value()(stdOut);
				}

				// Ensure the File System State is notified of any output files
				// that have changed
				_fileSystemState.InvalidateFileWriteTimes(operationResult.ObservedOutput);
				_fileSystemState.InvalidateParentDirectoryWriteTimes(
					operationResult.ObservedOutput);
				_fileSystemState.InvalidateParentDirectoryWriteTimes(removed);
			} else {
				// Abandon the remaining operations, the previous result was
				// removed before the run
				Log::Error("Operation exited with non-success code: {}", exitCode);
				throw BuildFailedException();
			}
		}
	};
}
