// <copyright file="scripted-evaluate-engine.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <functional>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

export module Soup.Core.Tests:ScriptedEvaluateEngine;

import Opal;
import Soup.Core;

using namespace Opal;
using namespace Opal::System;

namespace Soup::Core {
	/// <summary>
	/// An evaluate engine that records the results it was handed and runs the step
	/// the test gave for each call, generate first and the package second
	/// </summary>
	export class ScriptedEvaluateEngine : public IEvaluateEngine {
	public:
		std::vector<std::string> Requests;
		std::vector<std::function<bool(OperationGraph &, OperationResults &)>> Steps;

		bool Evaluate(
			OperationGraph &operationGraph,
			OperationResults &operationResults,
			const Path & /*temporaryDirectory*/,
			const std::vector<Path> & /*globalAllowedReadAccess*/,
			const std::vector<Path> & /*globalAllowedWriteAccess*/,
			std::optional<std::function<ValueTable(std::string_view)>> /*processStdOut*/) override {
			std::stringstream message;
			message << "Evaluate: Operations [";
			for (auto &[operationId, operation] : operationGraph.GetOperations())
				message << " " << operationId;
			message << " ] Successful Results [";
			for (auto &[operationId, result] : operationResults.GetResults()) {
				if (result.WasSuccessfulRun)
					message << " " << operationId;
			}
			message << " ]";
			Requests.push_back(message.str());

			auto index = Requests.size() - 1;
			if (index >= Steps.size())
				throw std::runtime_error("Unexpected evaluate request");
			return Steps[index](operationGraph, operationResults);
		}
	};
} // namespace Soup::Core
