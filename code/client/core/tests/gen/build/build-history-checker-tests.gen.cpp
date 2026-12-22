module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunBuildHistoryCheckerTests;

import :BuildHistoryCheckerTests;
import Soup.Test.Assert;

export TestState RunBuildHistoryCheckerTests() {
	auto className = "BuildHistoryCheckerTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::BuildHistoryCheckerTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(
		className, "IsOutdated_ZeroInput", [&testClass]() { testClass->IsOutdated_ZeroInput(); });
	state +=
		Soup::Test::RunTest(className, "IsOutdated_SingleInput_UnknownInputFile", [&testClass]() {
			testClass->IsOutdated_SingleInput_UnknownInputFile();
		});
	state +=
		Soup::Test::RunTest(className, "IsOutdated_SingleInput_DeletedInputFile", [&testClass]() {
			testClass->IsOutdated_SingleInput_DeletedInputFile();
		});
	state += Soup::Test::RunTest(className, "IsOutdated_SingleInput_Outdated", [&testClass]() {
		testClass->IsOutdated_SingleInput_Outdated();
	});
	state += Soup::Test::RunTest(className, "IsOutdated_SingleInput_UpToDate", [&testClass]() {
		testClass->IsOutdated_SingleInput_UpToDate();
	});
	state += Soup::Test::RunTest(
		className, "IsOutdated_MultipleInputs_RelativeAndAbsolute", [&testClass]() {
			testClass->IsOutdated_MultipleInputs_RelativeAndAbsolute();
		});
	state += Soup::Test::RunTest(
		className, "IsDeclaredInputOutdated_SingleInput_MissingInputFile", [&testClass]() {
			testClass->IsDeclaredInputOutdated_SingleInput_MissingInputFile();
		});
	state += Soup::Test::RunTest(
		className, "IsDeclaredInputOutdated_SingleInput_Outdated", [&testClass]() {
			testClass->IsDeclaredInputOutdated_SingleInput_Outdated();
		});
	state += Soup::Test::RunTest(
		className, "IsDeclaredInputOutdated_SingleInput_UpToDate", [&testClass]() {
			testClass->IsDeclaredInputOutdated_SingleInput_UpToDate();
		});
	state += Soup::Test::RunTest(
		className, "IsDeclaredInputOutdated_Directory_NotChecked", [&testClass]() {
			testClass->IsDeclaredInputOutdated_Directory_NotChecked();
		});

	return state;
}