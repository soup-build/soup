// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// Runs small scripts in both hosts of the soup module: the one that runs the build
// extensions in soup-generate and the one that runs their tests in soup-generate-test. A
// difference between the two would not show up in the tests of an extension.

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include <wren/wren.hpp>

import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Soup::Test;

#include <soup-generate-test/generate-test-host.h>
#include <soup-generate/generate-host.h>

namespace Soup::Core::Generate::UnitTests {
	// The guard from docs/architecture/build-operation.md, word for word
	const std::string SupportsApprovedProcesses =
		"class Approvals {\n"
		"	static isSupported {\n"
		"		var attributes = Soup.attributes\n"
		"		if (attributes == null || attributes.self == null) return false\n"
		"		var values = attributes.self[null]\n"
		"		return values != null && values.containsKey(\"approvedProcesses\")\n"
		"	}\n"
		"}\n";

	/// <summary>
	/// A host with a script from the test in place of the file of an extension
	/// </summary>
	template <typename THost> class ScriptHost : public THost {
	public:
		ScriptHost()
			: THost(Path("./script.wren"), std::nullopt) {
		}

		void Run(const std::string &script) {
			WrenHelpers::ThrowIfFailed(wrenInterpret(this->_vm, "./script.wren", script.c_str()));
		}
	};

	/// <summary>
	/// What both hosts must have
	/// </summary>
	template <typename THost> class SharedHostTests {
	public:
		// An extension only passes approvals when it finds the attribute. Without it every
		// approval is dropped and nothing else fails.
		// [[Fact]]
		void ApprovedProcesses_AttributeIsFound() {
			auto host = ScriptHost<THost>();
			host.Run(
				"import \"soup\" for Soup\n" + SupportsApprovedProcesses +
				"if (!Approvals.isSupported) Fiber.abort(\"Not supported\")\n");
		}

		// Both calls reject the same approvals, a test of an extension finds what would
		// fail in a build. The check comes before anything is created.
		// [[Fact]]
		void ApprovedProcesses_InvalidIsRejected() {
			for (auto approved : {"\"helper.exe\"",
								  "[\"helper.exe\"]",
								  "[{ \"Name\": \"helper.exe\" }]",
								  "[{ \"Name\": \"\", \"Reason\": \"Test\" }]",
								  "[{ \"Name\": \"bin/helper.exe\", \"Reason\": \"Test\" }]",
								  "[{ \"Name\": \"helper.exe\", \"Reason\": \" \" }]"}) {
				VerifyRejected(
					std::format(
						"Soup.createOperation(\"T\", \"C:/tool.exe\", [], \"C:/root/\", [], [], "
						"{})",
						approved));
				VerifyRejected(
					std::format(
						"Soup.createPreprocessorOperation(\"T\", \"C:/tool.exe\", [], "
						"\"C:/root/\", "
						"[], {})",
						approved));
			}
		}

	private:
		static void VerifyRejected(const std::string &call) {
			auto fileSystemState = FileSystemState();
			auto state = GenerateState(ValueTable(), fileSystemState, {}, {});
			auto host = ScriptHost<THost>();
			auto script = std::string("import \"soup\" for Soup\n");
			if constexpr (std::is_same_v<THost, GenerateHost>)
				host.SetState(state);
			else
				script += "import \"soup-test\" for SoupTest\nSoupTest.initialize()\n";

			// The call has to reach the check, a call that does not exist fails as well
			script += "var error = Fiber.new { " + call +
					  " }.try()\n"
					  "if (error == null || !(error.contains(\"pproved\"))) "
					  "Fiber.abort(\"Not rejected: %(error)\")\n";
			host.Run(script);
		}
	};

	class GenerateHostTests {
	public:
		// What the attribute promises: both calls take the approvals.
		// [[Fact]]
		void ApprovedProcesses_AreInTheOperations() {
			auto fileSystemState = FileSystemState();
			auto state = GenerateState(ValueTable(), fileSystemState, {}, {});
			auto host = ScriptHost<GenerateHost>();
			host.SetState(state);
			host.Run(
				"import \"soup\" for Soup\n"
				"var approved = [{ \"Name\": \"helper.exe\", \"Reason\": \"Test\" }]\n"
				"Soup.createOperation(\"Build\", \"C:/tool.exe\", [], \"C:/root/\", [], [], "
				"approved)\n"
				"Soup.createPreprocessorOperation(\"Scan\", \"C:/tool.exe\", [], \"C:/root/\", [], "
				"approved)\n");

			VerifyOperation(state.BuildOperationGraph(), "Build");
			VerifyOperation(state.BuildPreprocessorOperationGraph(), "Scan");
		}

	private:
		static void VerifyOperation(OperationGraph graph, const std::string &title) {
			auto &operations = graph.GetOperations();
			Assert::AreEqual<size_t>(1, operations.size(), "Verify there is one operation");
			auto &operation = operations.begin()->second;
			Assert::AreEqual(title, operation.Title, "Verify the title");
			Assert::IsTrue(
				operation.ApprovedProcesses ==
					std::vector<ApprovedProcess>({ApprovedProcess("helper.exe", "Test")}),
				"Verify the approved processes");
		}
	};

	class GenerateTestHostTests {
	public:
		// Both kinds of operation are recorded in the order they are created, and a test
		// can tell them apart.
		// [[Fact]]
		void Operations_AreRecorded() {
			auto host = ScriptHost<GenerateTestHost>();
			host.Run(R"wren(
				import "soup" for Soup
				import "soup-test" for SoupTest, SoupTestOperation, SoupTestPreprocessorOperation

				SoupTest.initialize()
				var approved = [{ "Name": "helper.exe", "Reason": "Test" }]
				Soup.createPreprocessorOperation("Scan", "tool", ["a"], "C:/root/", ["in"])
				Soup.createPreprocessorOperation("Scan", "tool", ["a"], "C:/root/", ["in"], approved)
				Soup.createOperation("Build", "tool", ["a"], "C:/root/", ["in"], ["out"])
				Soup.createOperation("Build", "tool", ["a"], "C:/root/", ["in"], ["out"], approved)

				var expected = [
					SoupTestPreprocessorOperation.new("Scan", "tool", ["a"], "C:/root/", ["in"]),
					SoupTestPreprocessorOperation.new("Scan", "tool", ["a"], "C:/root/", ["in"], approved),
					SoupTestOperation.new("Build", "tool", ["a"], "C:/root/", ["in"], ["out"]),
					SoupTestOperation.new("Build", "tool", ["a"], "C:/root/", ["in"], ["out"], approved),
				]
				if (SoupTest.operations.count != 4) Fiber.abort("Wrong count")
				for (i in 0...4) {
					for (j in 0...4) {
						var isEqual = SoupTest.operations[i] == expected[j]
						if (isEqual != (i == j)) Fiber.abort("Wrong operation %(i) %(j)")
		}
				}
			)wren");
		}
	};
}

using namespace Soup::Core::Generate;
using namespace Soup::Core::Generate::UnitTests;

template <typename THost> TestState RunSharedHostTests(const std::string &className) {
	auto tests = SharedHostTests<THost>();
	TestState state = {0, 0};
	state += RunTest(className, "ApprovedProcesses_AttributeIsFound", [&]() {
		tests.ApprovedProcesses_AttributeIsFound();
	});
	state += RunTest(className, "ApprovedProcesses_InvalidIsRejected", [&]() {
		tests.ApprovedProcesses_InvalidIsRejected();
	});
	return state;
}

TestState RunGenerateHostTests() {
	auto className = "GenerateHostTests";
	auto tests = GenerateHostTests();
	TestState state = {0, 0};
	state += RunTest(className, "ApprovedProcesses_AreInTheOperations", [&]() {
		tests.ApprovedProcesses_AreInTheOperations();
	});
	return state;
}

TestState RunGenerateTestHostTests() {
	auto className = "GenerateTestHostTests";
	auto tests = GenerateTestHostTests();
	TestState state = {0, 0};
	state +=
		RunTest(className, "Operations_AreRecorded", [&]() { tests.Operations_AreRecorded(); });
	return state;
}

int main() {
	std::cout << "Running Tests..." << std::endl;

	// The hosts log what they do
	auto scopedListener = ScopedTraceListenerRegister(std::make_shared<TestTraceListener>());

	TestState state = {0, 0};
	state += RunSharedHostTests<GenerateHost>("SharedHostTests<GenerateHost>");
	state += RunSharedHostTests<GenerateTestHost>("SharedHostTests<GenerateTestHost>");
	state += RunGenerateHostTests();
	state += RunGenerateTestHostTests();

	std::cout << state.PassCount << " PASSED." << std::endl;
	std::cout << state.FailCount << " FAILED." << std::endl;
	return state.FailCount == 0 ? 0 : 1;
}
