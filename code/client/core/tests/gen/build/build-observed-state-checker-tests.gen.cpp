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
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependency_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependency_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds",
		[&testClass]() {
			testClass
				->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependent_Fails",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputOfDependent_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithOwnDeclaredOutput_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithOwnDeclaredOutput_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->VerifyObservedState_EnumeratedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputFurtherDown_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputFurtherDown_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputNextToIt_Succeeds",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithDeclaredOutputNextToIt_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"VerifyObservedState_EnumeratedDirectoryWithoutSeparator_ChecksItsEntries",
		[&testClass]() {
			testClass->VerifyObservedState_EnumeratedDirectoryWithoutSeparator_ChecksItsEntries();
		});
	state +=
		Soup::Test::RunTest(className, "VerifyObservedState_DeletedFile_Warns", [&testClass]() {
			testClass->VerifyObservedState_DeletedFile_Warns();
		});

	return state;
}
