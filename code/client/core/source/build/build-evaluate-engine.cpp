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
#include <utility>
#include <vector>

export module Soup.Core:BuildEvaluateEngine;

import :BuildEvaluateGraphState;
import :BuildFailedException;
import :BuildHistoryChecker;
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
			  _stateChecker(fileSystemState) {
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
					temporaryDirectory,
					globalAllowedReadAccess,
					globalAllowedWriteAccess,
					processStdOut);

				// What every operation says it writes is known before any of them runs
				for (const auto &[operationId, operationInfo] : operationGraph.GetOperations()) {
					for (auto fileId : operationInfo.DeclaredOutput)
						AddDirectoryEntry(evaluateState, fileId, operationId);
				}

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
						operationState.PreviousResult->ObservedListedDirectory) ||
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

						// What it listed and wrote last time still holds for this build
						evaluateState.VerifyOperationResult(
							operationInfo.Id, [&](const OperationResult &previousResult) {
								VerifyListedDirectoryOrder(
									evaluateState, operationInfo, previousResult, {});
							});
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
				auto removed = std::vector<FileId>();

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
						removed);
				}

				// Ensure there are no new dependencies
				VerifyObservedState(evaluateState, operationInfo, operationResult);

				evaluateState.UpdateOperationResult(
					operationInfo.Id,
					std::move(operationResult),
					[&](const OperationResult &newResult) {
						VerifyListedDirectoryOrder(
							evaluateState, operationInfo, newResult, removed);
					});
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
		/// Execute a single build operation
		/// </summary>
		void ExecuteOperation(
			const Path &temporaryDirectory,
			const std::vector<Path> &globalAllowedReadAccess,
			const std::vector<Path> &globalAllowedWriteAccess,
			std::optional<std::function<ValueTable(std::string_view)>> processStdOut,
			const OperationInfo &operationInfo,
			OperationResult &operationResult,
			std::vector<FileId> &removed) {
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
				auto input = std::vector<Path>();
				for (auto &value : monitor->GetInput()) {
					auto path = Path::Parse(value);
#ifdef TRACE_FILE_SYSTEM_STATE
					Log::Diag("ObservedInput: {}", path.ToString());
#endif
					input.push_back(std::move(path));
				}

				auto listedDirectory = std::vector<Path>();
				for (auto &value : monitor->GetListedDirectory()) {
					auto path = Path::Parse(value);
#ifdef TRACE_FILE_SYSTEM_STATE
					Log::Diag("ObservedListedDirectory: {}", path.ToString());
#endif
					listedDirectory.push_back(std::move(path));
				}

				auto output = std::vector<Path>();
				for (auto &value : monitor->GetOutput()) {
					auto path = Path::Parse(value);
#ifdef TRACE_FILE_SYSTEM_STATE
					Log::Diag("ObservedOutput: {}", path.ToString());
#endif
					output.push_back(std::move(path));
				}

				operationResult.ObservedInput =
					_fileSystemState.ToFileIds(input, operationInfo.Command.WorkingDirectory);
				operationResult.ObservedListedDirectory = _fileSystemState.ToFileIds(
					listedDirectory, operationInfo.Command.WorkingDirectory);
				operationResult.ObservedOutput =
					_fileSystemState.ToFileIds(output, operationInfo.Command.WorkingDirectory);

				// Deleting what was there before the operation ran is only expected of
				// an operation that cleans up what an earlier run of it left behind
				auto deleted = monitor->GetDeleted();
				for (auto &value : deleted) {
					Log::Warning(
						"File \"{}\" deleted by operation \"{}\" was not written by it",
						value,
						operationInfo.Title);
				}

				// Either way an entry of the directory is gone
				auto transient = monitor->GetTransient();
				for (auto *values : {&deleted, &transient}) {
					for (auto &value : *values) {
						removed.push_back(_fileSystemState.ToFileId(
							Path::Parse(value), operationInfo.Command.WorkingDirectory));
					}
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

		bool HasDeclaredFileUnder(const OperationInfo &operationInfo, const Path &directory) {
			const auto &prefix = directory.ToString();
			auto isUnder = [&](FileId fileId) {
				const auto &file = _fileSystemState.GetFilePath(fileId).ToString();
				return file.size() > prefix.size() && file.starts_with(prefix);
			};
			return std::any_of(
					   operationInfo.DeclaredInput.begin(),
					   operationInfo.DeclaredInput.end(),
					   isUnder) ||
				   std::any_of(
					   operationInfo.DeclaredOutput.begin(),
					   operationInfo.DeclaredOutput.end(),
					   isUnder);
		}

		/// <summary>
		/// Does the second operation only start after the first has finished
		/// </summary>
		static bool IsOrderedAfter(
			const OperationGraph &graph, OperationId first, OperationId second) {
			auto visited = std::set<OperationId>({first});
			auto pending = std::vector<OperationId>({first});
			auto isFound = false;
			while (!isFound && !pending.empty()) {
				auto current = pending.back();
				pending.pop_back();
				for (auto child : graph.GetOperationInfo(current).Children) {
					if (child == second)
						isFound = true;
					else if (visited.insert(child).second)
						pending.push_back(child);
				}
			}

			return isFound;
		}

		void AddDirectoryEntry(
			BuildEvaluateGraphState &evaluateState, FileId fileId, OperationId operationId) {
			auto directory = _fileSystemState.GetFilePath(fileId).GetParent();
			evaluateState.DirectoryEntryLookup[directory.ToString()].emplace(fileId, operationId);
		}

		/// <summary>
		/// An operation that lists a directory depends on every entry another operation
		/// adds to it or removes from it, so it has to run after that operation. When
		/// it does not, what it lists depends on the order the two happen to run in,
		/// and the change that comes afterwards runs it again in the next build.
		/// Called for every operation that is done, built or up to date.
		/// </summary>
		void VerifyListedDirectoryOrder(
			BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			const OperationResult &operationResult,
			const std::vector<FileId> &removed) {
			// One walk of the graph for each other operation, however many entries it has
			auto isOrderedAfter = std::map<std::pair<OperationId, OperationId>, bool>();

			// What other operations change in the directories this operation listed
			for (auto directoryId : operationResult.ObservedListedDirectory) {
				auto directory = _fileSystemState.GetFilePath(directoryId);
				if (directory.HasFileName()) {
					// The entries are found by their parent, which ends in a separator
					throw std::runtime_error(
						std::format(
							"Listed directory \"{}\" was not reported as a directory",
							directory.ToString()));
				}

				auto findEntries = evaluateState.DirectoryEntryLookup.find(directory.ToString());
				if (findEntries != evaluateState.DirectoryEntryLookup.end()) {
					for (const auto &[fileId, writerId] : findEntries->second) {
						VerifyListedEntryOrder(
							evaluateState.Graph,
							isOrderedAfter,
							directory,
							operationInfo.Id,
							fileId,
							writerId);
					}
				}

				evaluateState.DirectoryListerLookup[directory.ToString()].insert(operationInfo.Id);
			}

			// What this operation changes in the directories other operations listed
			auto changed = operationResult.ObservedOutput;
			changed.insert(changed.end(), removed.begin(), removed.end());
			for (auto fileId : changed) {
				auto directory = _fileSystemState.GetFilePath(fileId).GetParent();
				auto findListers = evaluateState.DirectoryListerLookup.find(directory.ToString());
				if (findListers != evaluateState.DirectoryListerLookup.end()) {
					for (auto listerId : findListers->second) {
						VerifyListedEntryOrder(
							evaluateState.Graph,
							isOrderedAfter,
							directory,
							listerId,
							fileId,
							operationInfo.Id);
					}
				}

				AddDirectoryEntry(evaluateState, fileId, operationInfo.Id);
			}
		}

		void VerifyListedEntryOrder(
			const OperationGraph &graph,
			std::map<std::pair<OperationId, OperationId>, bool> &isOrderedAfter,
			const Path &directory,
			OperationId listerId,
			FileId fileId,
			OperationId writerId) {
			if (listerId != writerId) {
				auto [order, isNew] = isOrderedAfter.try_emplace({writerId, listerId}, false);
				if (isNew)
					order->second = IsOrderedAfter(graph, writerId, listerId);

				if (!order->second) {
					const auto &lister = graph.GetOperationInfo(listerId).Title;
					const auto &writer = graph.GetOperationInfo(writerId).Title;

					// Telling an operation to run after one that depends on it is no help
					auto advice = IsOrderedAfter(graph, listerId, writerId)
									  ? std::format(
											"\"{}\" runs after \"{}\" and must not change a "
											"directory it listed",
											writer,
											lister)
									  : std::format("\"{}\" must run after \"{}\"", lister, writer);
					auto message = std::format(
						"Directory \"{}\" listed by operation \"{}\" has entry \"{}\" changed by "
						"operation \"{}\", {}",
						directory.ToString(),
						lister,
						_fileSystemState.GetFilePath(fileId).ToString(),
						writer,
						advice);
					throw std::runtime_error(message);
				}
			}
		}

		void VerifyObservedState(
			const BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			OperationResult &operationResult) {
			// TODO: Should generate NEW input/output lookup to check for
			// entirely observed dependencies

			// Verify new inputs
			for (auto fileId : operationResult.ObservedInput) {
				// Check if this input was generated from another operation
				OperationId matchedOutputOperationId;
				if (evaluateState.TryGetOutputFileOperation(fileId, matchedOutputOperationId) &&
					operationInfo.Id != matchedOutputOperationId) {
					// If it is a known output file then it must be a declared
					// input for this operation
					const std::set<OperationId> *matchedInputOperationIds;
					if (!evaluateState.TryGetInputFileOperations(
							fileId, matchedInputOperationIds) ||
						!matchedInputOperationIds->contains(operationInfo.Id)) {
						auto filePath = _fileSystemState.GetFilePath(fileId);

						// An operation does not need to declare the directories under a file.
						// The file already orders it after the operation that made the directory.
						auto isDirectoryOfDeclaredFile =
							!filePath.HasFileName() &&
							HasDeclaredFileUnder(operationInfo, filePath);
						if (!isDirectoryOfDeclaredFile) {
							auto &existingOperation =
								evaluateState.Graph.GetOperationInfo(matchedOutputOperationId);
							auto message = std::format(
								"File \"{}\" observed as input for operation "
								"\"{}\" was written to by operation \"{}\" and "
								"must be declared as input",
								filePath.ToString(),
								operationInfo.Title,
								existingOperation.Title);
							throw std::runtime_error(message);
						}
					}
				}
			}

			// Verify new outputs
			for (auto fileId : operationResult.ObservedOutput) {
				// Ensure the file is not also an output
				auto findObservedInput = std::find(
					operationResult.ObservedInput.begin(),
					operationResult.ObservedInput.end(),
					fileId);
				if (findObservedInput != operationResult.ObservedInput.end()) {
					auto filePath = _fileSystemState.GetFilePath(fileId);
					Log::Warning(
						"File \"{}\" observed as both input and "
						"output for operation \"{}\"",
						filePath.ToString(),
						operationInfo.Title);
					Log::Warning(
						"Removing from input list for now. Will be "
						"treated as error in the future.");
					operationResult.ObservedInput.erase(findObservedInput);
				}

				// Ensure declared output is compatible
				OperationId matchedOutputOperationId;
				if (evaluateState.TryGetOutputFileOperation(fileId, matchedOutputOperationId)) {
					if (matchedOutputOperationId != operationInfo.Id) {
						auto filePath = _fileSystemState.GetFilePath(fileId);
						auto &existingOperation =
							evaluateState.Graph.GetOperationInfo(matchedOutputOperationId);
						auto message = std::format(
							"File \"{}\" observed as output for operation "
							"\"{}\" was already written by operation \"{}\"",
							filePath.ToString(),
							operationInfo.Title,
							existingOperation.Title);
						throw std::runtime_error(message);
					}
				} else {
					// Ensure new ouput does not create a dependency connection
					const std::set<OperationId> *matchedInputOperationIds;
					if (evaluateState.TryGetInputFileOperations(fileId, matchedInputOperationIds)) {
						if (!matchedInputOperationIds->contains(operationInfo.Id)) {
							auto filePath = _fileSystemState.GetFilePath(fileId);
							auto message = std::format(
								"File \"{}\" observed as output from operation "
								"\"{}\" creates new dependency to existing "
								"declared inputs",
								filePath.ToString(),
								operationInfo.Title);
							throw std::runtime_error(message);
						}
					}
				}
			}
		}
	};
}
