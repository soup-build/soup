// <copyright file="operation-result.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

export module Soup.Core:OperationResult;

import Opal;
import :FileSystemState;
import :Value;

using namespace Opal;
using namespace std::chrono_literals;

namespace Soup::Core {
	/// <summary>
	/// A node result that tacks the observed output from previous runs
	/// </summary>
	export class OperationResult {
	public:
		bool WasSuccessfulRun;
		std::chrono::time_point<std::chrono::file_clock> EvaluateTime;
		std::vector<FileId> ObservedInput;

		// The set of files that the operation attempted to read and did not exist.
		// The operation must be evaluated again if any of them are created.
		std::vector<FileId> ObservedInputMissing;

		std::vector<FileId> ObservedOutput;

		// Implementation dependent set of values that allows an operation to
		// store intermediate state
		// Note: Used for preprocessor results
		std::optional<ValueTable> ObservedValues;

	public:
		OperationResult()
			: WasSuccessfulRun(false),
			  EvaluateTime(std::chrono::time_point<std::chrono::file_clock>::min()),
			  ObservedInput(),
			  ObservedInputMissing(),
			  ObservedOutput(),
			  ObservedValues(std::nullopt) {
		}

		OperationResult(
			bool wasSuccessfulRun,
			std::chrono::time_point<std::chrono::file_clock> evaluateTime,
			std::vector<FileId> &&observedInput,
			std::vector<FileId> &&observedOutput,
			std::optional<ValueTable> &&observedValues)
			: WasSuccessfulRun(wasSuccessfulRun),
			  EvaluateTime(evaluateTime),
			  ObservedInput(std::move(observedInput)),
			  ObservedInputMissing(),
			  ObservedOutput(std::move(observedOutput)),
			  ObservedValues(std::move(observedValues)) {
		}

		OperationResult(
			bool wasSuccessfulRun,
			std::chrono::time_point<std::chrono::file_clock> evaluateTime,
			std::vector<FileId> &&observedInput,
			std::vector<FileId> &&observedInputMissing,
			std::vector<FileId> &&observedOutput,
			std::optional<ValueTable> &&observedValues)
			: WasSuccessfulRun(wasSuccessfulRun),
			  EvaluateTime(evaluateTime),
			  ObservedInput(std::move(observedInput)),
			  ObservedInputMissing(std::move(observedInputMissing)),
			  ObservedOutput(std::move(observedOutput)),
			  ObservedValues(std::move(observedValues)) {
		}

		bool operator==(const OperationResult &rhs) const {
			return WasSuccessfulRun == rhs.WasSuccessfulRun && EvaluateTime == rhs.EvaluateTime &&
				   ObservedInput == rhs.ObservedInput &&
				   ObservedInputMissing == rhs.ObservedInputMissing &&
				   ObservedOutput == rhs.ObservedOutput &&
				   ObservedValues == rhs.ObservedValues;
		}
	};
}
