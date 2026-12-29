// <copyright file="build-observed-state-checker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <algorithm>
#include <format>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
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

	private:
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
