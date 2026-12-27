// <copyright file="generate-result-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

export module Soup.Core.Tests:GenerateResultTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;

namespace Soup::Core::UnitTests {
	export class GenerateResultTests {
	public:
		// The operations are written and read by the operation graph, with their own version
		// [[Fact]]
		void RoundTrip_ApprovedProcesses() {
			auto fileSystemState = FileSystemState();
			auto expected = GenerateResult(
				OperationGraph(
					std::vector<OperationId>({
						5,
					}),
					std::vector<OperationInfo>({
						OperationInfo(
							5,
							"TestOperation",
							CommandInfo(Path("C:/Root/"), Path("./DoStuff.exe"), {"arg1"}),
							{},
							{},
							{},
							{},
							{},
							1,
							{
								ApprovedProcess("helper.exe", "Reports usage"),
							}),
					})),
				true);

			auto content = std::stringstream();
			GenerateResultWriter::Serialize(expected, {}, fileSystemState, content);
			auto actual = GenerateResultReader::Deserialize(content, fileSystemState);

			Assert::IsTrue(actual.HasPreprocessor(), "Verify has preprocessor");
			Assert::AreEqual(
				expected.GetGraph().GetOperations(),
				actual.GetGraph().GetOperations(),
				"Verify operations match expected.");
		}

		// A file from before the approved processes must not be read as a current one
		// [[Fact]]
		void Deserialize_PreviousFileVersionThrows() {
			auto fileSystemState = FileSystemState();
			auto content = std::stringstream(std::string("BGR\0\x01\0\0\0", 8));

			auto exception = Assert::Throws<std::runtime_error>([&]() {
				auto actual = GenerateResultReader::Deserialize(content, fileSystemState);
			});

			Assert::AreEqual(
				"Generate Result file version does not match expected",
				exception.what(),
				"Verify Exception message");
		}
	};
}
