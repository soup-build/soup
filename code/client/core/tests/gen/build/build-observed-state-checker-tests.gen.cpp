module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunBuildObservedStateCheckerTests;

import :BuildObservedStateCheckerTests;
import Soup.Test.Assert;

export TestState RunBuildObservedStateCheckerTests() {
	auto className = "BuildObservedStateCheckerTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::BuildObservedStateCheckerTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->VerifyObservedState_ListedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputOfDependency_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithDeclaredOutputOfDependency_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds",
		[&testClass]() {
			testClass
				->VerifyObservedState_ListedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputOfDependent_Fails",
		[&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithDeclaredOutputOfDependent_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithOwnDeclaredOutput_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithOwnDeclaredOutput_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->VerifyObservedState_ListedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputFurtherDown_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithDeclaredOutputFurtherDown_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_ListedDirectoryWithDeclaredOutputNextToIt_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithDeclaredOutputNextToIt_Succeeds();
		});
	state += Soup::Test::RunTest(
		className, "VerifyObservedState_ListedDirectoryWithoutSeparator_Fails", [&testClass]() {
			testClass->VerifyObservedState_ListedDirectoryWithoutSeparator_Fails();
		});
	state +=
		Soup::Test::RunTest(className, "VerifyObservedState_DeletedFile_Warns", [&testClass]() {
			testClass->VerifyObservedState_DeletedFile_Warns();
		});

	return state;
}
