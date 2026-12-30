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
	state +=
		Soup::Test::RunTest(className, "IsOutdated_DirectoryWhereFileWas_Outdated", [&testClass]() {
			testClass->IsOutdated_DirectoryWhereFileWas_Outdated();
		});
	state +=
		Soup::Test::RunTest(className, "IsOutdated_FileWhereDirectoryWas_Outdated", [&testClass]() {
			testClass->IsOutdated_FileWhereDirectoryWas_Outdated();
		});
	state += Soup::Test::RunTest(
		className, "IsOutdated_MultipleInputs_RelativeAndAbsolute", [&testClass]() {
			testClass->IsOutdated_MultipleInputs_RelativeAndAbsolute();
		});
	state +=
		Soup::Test::RunTest(className, "IsAnyDirectoryAltered_ZeroDirectories", [&testClass]() {
			testClass->IsAnyDirectoryAltered_ZeroDirectories();
		});
	state += Soup::Test::RunTest(
		className, "IsAnyDirectoryAltered_SingleDirectory_NotAltered", [&testClass]() {
			testClass->IsAnyDirectoryAltered_SingleDirectory_NotAltered();
		});
	state += Soup::Test::RunTest(
		className, "IsAnyDirectoryAltered_SingleDirectory_SameTime", [&testClass]() {
			testClass->IsAnyDirectoryAltered_SingleDirectory_SameTime();
		});
	state += Soup::Test::RunTest(
		className, "IsAnyDirectoryAltered_SingleDirectory_Altered", [&testClass]() {
			testClass->IsAnyDirectoryAltered_SingleDirectory_Altered();
		});
	state += Soup::Test::RunTest(
		className, "IsAnyDirectoryAltered_MultipleDirectories_OneAltered", [&testClass]() {
			testClass->IsAnyDirectoryAltered_MultipleDirectories_OneAltered();
		});
	state += Soup::Test::RunTest(
		className, "IsAnyDirectoryAltered_SingleDirectory_Missing", [&testClass]() {
			testClass->IsAnyDirectoryAltered_SingleDirectory_Missing();
		});

	return state;
}