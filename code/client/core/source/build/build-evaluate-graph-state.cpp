// <copyright file="build-evaluate-graph-state.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <condition_variable>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

export module Soup.Core:BuildEvaluateGraphState;

import :FileSystemState;
import :OperationInfo;
import :OperationGraph;
import :OperationResult;
import :OperationResults;
import Opal;

using namespace Opal;

namespace Soup::Core {
	/// <summary>
	/// Immutable operation state information used during evaluation
	/// </summary>
	export struct CurrentOperationState {
		OperationInfo &Info;
		OperationResult *PreviousResult;

		// A reference cannot be bound again, assigning would copy the other
		// operation over the one in the graph
		CurrentOperationState &operator=(const CurrentOperationState &other) = delete;
	};

	/// <summary>
	/// A missing input of one operation that was created by another operation
	/// while the first one was running
	/// </summary>
	export struct MissingInputAttribution {
		FileId File;
		OperationId Operation;
		OperationId CreatedByOperation;
	};

	/// <summary>
	/// The core runtime state for tracking evaluation runtime state for an
	/// individual graph
	/// </summary>
	export class BuildEvaluateGraphState {
	private:
		std::mutex _mutex;
		bool _isComplete;
		size_t _activeOperations;
		std::condition_variable _conditionalVariable;
		std::exception_ptr _error;

		::Soup::Core::OperationResults &Results;

		// Running State
		std::unordered_map<OperationId, int32_t> RemainingDependencyCounts;
		std::queue<OperationId> ReadyOperations;
		bool _didAnyEvaluate;

		std::unordered_map<FileId, std::set<OperationId>> InputFileLookup;
		std::unordered_map<FileId, OperationId> OutputFileLookup;

		// The files that operations were observed writing, from the previous
		// results and from the operations that have finished in this evaluation
		std::unordered_map<FileId, OperationId> ObservedOutputFileLookup;

		// The files that an operation found missing and that existed when it
		// finished without a known operation that created them. Kept so the
		// dependency can be restored if the creator is recorded later.
		std::unordered_map<FileId, std::set<OperationId>> ExistingInputMissingLookup;

	public:
		// TODO: Verify operation graph is an immutable initial state
		::Soup::Core::OperationGraph &Graph;
		const Path &TemporaryDirectory;
		const std::vector<Path> &GlobalAllowedReadAccess;
		const std::vector<Path> &GlobalAllowedWriteAccess;
		std::optional<std::function<ValueTable(std::string_view)>> ProcessStdOut;

	public:
		BuildEvaluateGraphState(
			OperationGraph &graph,
			OperationResults &results,
			const Path &temporaryDirectory,
			const std::vector<Path> &globalAllowedReadAccess,
			const std::vector<Path> &globalAllowedWriteAccess,
			std::optional<std::function<ValueTable(std::string_view)>> processStdOut)
			: _mutex(),
			  _isComplete(false),
			  _activeOperations(0),
			  _conditionalVariable(),
			  Graph(graph),
			  Results(results),
			  TemporaryDirectory(temporaryDirectory),
			  GlobalAllowedReadAccess(globalAllowedReadAccess),
			  GlobalAllowedWriteAccess(globalAllowedWriteAccess),
			  ProcessStdOut(processStdOut),
			  RemainingDependencyCounts(),
			  ReadyOperations(),
			  _didAnyEvaluate(false),
			  InputFileLookup(),
			  OutputFileLookup(),
			  ObservedOutputFileLookup(),
			  ExistingInputMissingLookup() {
			LoadOperationLookup();
		}

	public:
		void AddReadyOperations(const std::vector<OperationId> &operations) {
			std::unique_lock lock(_mutex);

			for (auto operationId : operations)
				ReadyOperations.push(operationId);
		}

		bool DidAnyEvaluate() {
			std::unique_lock lock(_mutex);

			if (_error)
				std::rethrow_exception(_error);

			return _didAnyEvaluate;
		}

		std::optional<CurrentOperationState> WaitNextOperation() {
			std::unique_lock lock(_mutex);

			// If nothing to do then wait
			if (ReadyOperations.empty() && !_isComplete) {
				_conditionalVariable.wait(
					lock, [&] { return !ReadyOperations.empty() || _isComplete; });
			}

			if (_isComplete) {
				return std::nullopt;
			} else if (!ReadyOperations.empty()) {
				auto currentOperationId = ReadyOperations.front();
				ReadyOperations.pop();
				_activeOperations++;

				auto &operationInfo = Graph.GetOperationInfo(currentOperationId);

				OperationResult *previousResult;
				if (!Results.TryFindResult(operationInfo.Id, previousResult)) {
					previousResult = nullptr;
				}

				CurrentOperationState operationState = {operationInfo, previousResult};
				return operationState;
			} else {
				throw std::runtime_error("No Operations and not complete");
			}
		}

		void SetError(std::exception_ptr exception) {
			std::unique_lock lock(_mutex);
			_error = exception;
			_isComplete = true;
			_activeOperations--;
			_conditionalVariable.notify_all();
		}

		/// <summary>
		/// Save the result of an operation that was built.
		/// The existing input missing set is the files that the operation found
		/// missing, that existed when it finished and that could not be attributed
		/// to another operation at that time. Returns the missing inputs that were
		/// restored, for this operation or for one that finished earlier, because
		/// the operation that created the file is now known.
		/// </summary>
		std::vector<MissingInputAttribution> UpdateOperationResult(
			OperationId operationId,
			OperationResult &&operationResult,
			const std::vector<FileId> &existingInputMissing) {
			std::unique_lock lock(_mutex);
			auto restored = std::vector<MissingInputAttribution>();

			// This is only called when an operation was built
			_didAnyEvaluate |= true;

			// Another operation may have recorded that it created one of the files
			// since this operation checked, otherwise remember the file in case the
			// creator is recorded later
			for (auto fileId : existingInputMissing) {
				auto findOutput = ObservedOutputFileLookup.find(fileId);
				if (findOutput != ObservedOutputFileLookup.end() &&
					findOutput->second != operationId) {
					if (AddUnique(operationResult.ObservedInputMissing, fileId))
						restored.push_back({fileId, operationId, findOutput->second});
				} else {
					ExistingInputMissingLookup[fileId].insert(operationId);
				}
			}

			// Restore the missing inputs of the operations that finished before
			// this one recorded that it created the file
			for (auto fileId : operationResult.ObservedOutput) {
				auto findExisting = ExistingInputMissingLookup.find(fileId);
				if (findExisting != ExistingInputMissingLookup.end()) {
					for (auto otherOperationId : findExisting->second) {
						OperationResult *otherResult;
						if (otherOperationId != operationId &&
							Results.TryFindResult(otherOperationId, otherResult) &&
							AddUnique(otherResult->ObservedInputMissing, fileId)) {
							restored.push_back({fileId, otherOperationId, operationId});
						}
					}
				}

				ObservedOutputFileLookup.insert_or_assign(fileId, operationId);
			}

			Results.AddOrUpdateOperationResult(operationId, std::move(operationResult));

			return restored;
		}

		/// <summary>
		/// Execute the collection of build operations
		/// </summary>
		void RegisterReadyChildren(const OperationInfo &operationInfo) {
			std::unique_lock lock(_mutex);
			_activeOperations--;

			size_t countAdded = 0;
			for (auto operationId : operationInfo.Children) {
				// Only register the operation when all of its dependencies have
				// completed
				auto currentOperationSearch = RemainingDependencyCounts.find(operationId);
				int32_t remainingCount = -1;
				if (currentOperationSearch != RemainingDependencyCounts.end()) {
					remainingCount = --currentOperationSearch->second;
				} else {
					// Get the cached total count and store the active count in
					// the lookup
					auto &childOperationInfo = Graph.GetOperationInfo(operationId);
					remainingCount = childOperationInfo.DependencyCount - 1;
					auto insertResult =
						RemainingDependencyCounts.emplace(operationId, remainingCount);
					if (!insertResult.second)
						throw std::runtime_error(
							"The operation id already existed in the remaining "
							"count lookup");
				}

				if (remainingCount == 0) {
					ReadyOperations.push(operationId);
					countAdded++;
				} else if (remainingCount < 0) {
					throw std::runtime_error("Remaining dependency count less than zero");
				} else {
					// This operation still has dependencies that have not
					// finished
				}
			}

			if (countAdded > 0) {
				// Notify more work added
				_conditionalVariable.notify_all();
			} else if (_activeOperations == 0 && ReadyOperations.empty()) {
				// We are the last operation
				_isComplete = true;
				_conditionalVariable.notify_all();
			}
		}

		bool TryGetInputFileOperations(FileId fileId, const std::set<OperationId> *&result) const {
			auto findResult = InputFileLookup.find(fileId);
			if (findResult != InputFileLookup.end()) {
				result = &findResult->second;
				return true;
			} else {
				return false;
			}
		}

		bool TryGetOutputFileOperation(FileId fileId, OperationId &result) const {
			auto findResult = OutputFileLookup.find(fileId);
			if (findResult != OutputFileLookup.end()) {
				result = findResult->second;
				return true;
			} else {
				return false;
			}
		}

		/// <summary>
		/// Find the operation that writes a file, either as a declared output or
		/// as an output that was observed in the previous results or in this
		/// evaluation
		/// </summary>
		bool TryGetOutputOrObservedOutputFileOperation(FileId fileId, OperationId &result) {
			if (TryGetOutputFileOperation(fileId, result))
				return true;

			std::unique_lock lock(_mutex);
			auto findResult = ObservedOutputFileLookup.find(fileId);
			if (findResult != ObservedOutputFileLookup.end()) {
				result = findResult->second;
				return true;
			} else {
				return false;
			}
		}

	private:
		static bool AddUnique(std::vector<FileId> &files, FileId fileId) {
			if (std::find(files.begin(), files.end(), fileId) != files.end())
				return false;

			files.push_back(fileId);
			return true;
		}

		void LoadOperationLookup() {
			for (auto &operation : Graph.GetOperations()) {
				auto &operationInfo = operation.second;

				for (auto fileId : operationInfo.DeclaredInput) {
					auto findResult = InputFileLookup.find(fileId);
					if (findResult != InputFileLookup.end()) {
						findResult->second.insert(operationInfo.Id);
					} else {
						auto [insertIterator, wasInserted] =
							InputFileLookup.emplace(fileId, std::set<OperationId>());
						insertIterator->second.insert(operationInfo.Id);
					}
				}

				for (auto fileId : operationInfo.DeclaredOutput) {
					OutputFileLookup.emplace(fileId, operationInfo.Id);
				}
			}

			// An operation that wrote a file the last time it ran is expected to
			// write it again, which attributes the file before that operation has
			// finished in this evaluation
			const auto &operations = Graph.GetOperations();
			for (const auto &[operationId, operationResult] : Results.GetResults()) {
				if (operations.contains(operationId)) {
					for (auto fileId : operationResult.ObservedOutput) {
						ObservedOutputFileLookup.emplace(fileId, operationId);
					}
				}
			}
		}
	};
}
