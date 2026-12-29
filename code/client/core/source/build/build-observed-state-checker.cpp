// <copyright file="build-observed-state-checker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <format>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

export module Soup.Core:BuildObservedStateChecker;

import :BuildEvaluateGraphState;
import :FileSystemState;
import :OperationInfo;
import :OperationGraph;
import :OperationResult;
import Opal;

using namespace Opal;

namespace Soup::Core {
	/// <summary>
	/// Checks what an operation was seen to do against what the operations declare
	/// </summary>
	export class BuildObservedStateChecker {
	private:
		FileSystemState &_fileSystemState;

	public:
		BuildObservedStateChecker(FileSystemState &fileSystemState)
			: _fileSystemState(fileSystemState) {
		}

		void VerifyObservedState(
			const BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			OperationResult &operationResult,
			const std::vector<std::string> &deleted) {
			// TODO: Should generate NEW input/output lookup to check for
			// entirely observed dependencies
			VerifyDeleted(operationInfo, deleted);
			VerifyEnumeratedDirectories(evaluateState, operationInfo, operationResult);
			VerifyObservedInputs(evaluateState, operationInfo, operationResult);
			VerifyObservedOutputs(evaluateState, operationInfo, operationResult);
		}

	private:
		/// <summary>
		/// An input another operation writes has to be a declared input, which is what
		/// orders the two
		/// </summary>
		void VerifyObservedInputs(
			const BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			const OperationResult &operationResult) {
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
		}

		/// <summary>
		/// An output must not be one another operation writes or reads without the
		/// two being ordered by it
		/// </summary>
		void VerifyObservedOutputs(
			const BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			OperationResult &operationResult) {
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

		/// <summary>
		/// Deleting what was there before the operation ran is only expected of
		/// an operation that cleans up what an earlier run of it left behind
		/// </summary>
		void VerifyDeleted(
			const OperationInfo &operationInfo, const std::vector<std::string> &deleted) {
			for (auto &value : deleted) {
				Log::Warning(
					"File \"{}\" deleted by operation \"{}\" was not written by it",
					value,
					operationInfo.Title);
			}
		}

		/// <summary>
		/// An operation that enumerates a directory depends on every entry another
		/// operation adds to it, so it has to run after that operation. When it does
		/// not, what it lists depends on the order the two happen to run in, and
		/// the entry that comes afterwards runs it again in the next build.
		/// </summary>
		void VerifyEnumeratedDirectories(
			const BuildEvaluateGraphState &evaluateState,
			const OperationInfo &operationInfo,
			const OperationResult &operationResult) {
			for (auto directoryId : operationResult.ObservedEnumeratedDirectory) {
				auto directory = _fileSystemState.GetFilePath(directoryId);
				if (directory.HasFileName()) {
					// The entries are found by their parent, which ends in a separator
					throw std::runtime_error(
						std::format(
							"Enumerated directory \"{}\" was not reported as a directory",
							directory.ToString()));
				}

				const std::vector<std::pair<FileId, OperationId>> *entries;
				if (evaluateState.TryGetDeclaredDirectoryEntries(directory.ToString(), entries)) {
					// One walk of the graph for each other operation, however many
					// entries it has
					auto isOrderedAfter = std::map<OperationId, bool>();
					for (const auto &[fileId, writerId] : *entries) {
						auto [order, isNew] =
							isOrderedAfter.try_emplace(writerId, writerId == operationInfo.Id);
						if (isNew && !order->second) {
							order->second =
								IsOrderedAfter(evaluateState.Graph, writerId, operationInfo.Id);
						}

						if (!order->second) {
							const auto &writer =
								evaluateState.Graph.GetOperationInfo(writerId).Title;

							// Telling an operation to run after one that depends on it is
							// no help
							auto advice =
								IsOrderedAfter(evaluateState.Graph, operationInfo.Id, writerId)
									? std::format(
										  "\"{}\" runs after \"{}\" and must not change a "
										  "directory it enumerated",
										  writer,
										  operationInfo.Title)
									: std::format(
										  "\"{}\" must run after \"{}\"",
										  operationInfo.Title,
										  writer);
							auto message = std::format(
								"Directory \"{}\" enumerated by operation \"{}\" has entry \"{}\" "
								"changed by operation \"{}\", {}",
								directory.ToString(),
								operationInfo.Title,
								_fileSystemState.GetFilePath(fileId).ToString(),
								writer,
								advice);
							throw std::runtime_error(message);
						}
					}
				}
			}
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
	};
}
