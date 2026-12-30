module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunBuildEvaluateEngineTests;

import :BuildEvaluateEngineTests;
import Soup.Test.Assert;

export TestState RunBuildEvaluateEngineTests() {
	auto className = "BuildEvaluateEngineTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::BuildEvaluateEngineTests>();
	TestState state = {0, 0};
	state +=
		Soup::Test::RunTest(className, "Initialize", [&testClass]() { testClass->Initialize(); });
	state += Soup::Test::RunTest(className, "Execute_OneOperation_FirstRun", [&testClass]() {
		testClass->Execute_OneOperation_FirstRun();
	});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_ObservedInputAndOutput_CircularReference_RemoveInput",
		[&testClass]() {
			testClass->Execute_OneOperation_ObservedInputAndOutput_CircularReference_RemoveInput();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_ObservedInput_CircularReference_RemoveInput",
		[&testClass]() {
			testClass->Execute_OneOperation_ObservedInput_CircularReference_RemoveInput();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_Incremental_MissingFileInfo", [&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_MissingFileInfo();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_Incremental_MissingTargetFile", [&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_MissingTargetFile();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_Incremental_OutOfDate", [&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_OutOfDate();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_Incremental_Executable_OutOfDate", [&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_Executable_OutOfDate();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_Incremental_UpToDate", [&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_UpToDate();
		});
	state += Soup::Test::RunTest(
		className, "Execute_TwoOperations_DuplicateOutputFile_Fails", [&testClass]() {
			testClass->Execute_TwoOperations_DuplicateOutputFile_Fails();
		});
	state += Soup::Test::RunTest(
		className, "Execute_TwoOperations_UndeclaredOutputWithDeclaredInput_Fails", [&testClass]() {
			testClass->Execute_TwoOperations_UndeclaredOutputWithDeclaredInput_Fails();
		});
	state += Soup::Test::RunTest(
		className, "Execute_TwoOperations_UndeclaredInputWithDeclaredOutput_Fails", [&testClass]() {
			testClass->Execute_TwoOperations_UndeclaredInputWithDeclaredOutput_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredOutput_Succeeds",
		[&testClass]() {
			testClass->Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredOutput_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredInputUnderIt_Succeeds",
		[&testClass]() {
			testClass
				->Execute_TwoOperations_UndeclaredDirectoryInputWithDeclaredInputUnderIt_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_UndeclaredDirectoryInputWithoutFileUnderIt_Fails",
		[&testClass]() {
			testClass->Execute_TwoOperations_UndeclaredDirectoryInputWithoutFileUnderIt_Fails();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_OneOperation_ForceRebuild_Fails_NextBuildRuns", [&testClass]() {
			testClass->Evaluate_OneOperation_ForceRebuild_Fails_NextBuildRuns();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_TwoOperations_TwoThreads_OneFails_OnlyFailedResultDropped",
		[&testClass]() {
			testClass->Evaluate_TwoOperations_TwoThreads_OneFails_OnlyFailedResultDropped();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_ObservedStateInvalid_PreviousResultDropped",
		[&testClass]() {
			testClass->Evaluate_OneOperation_ObservedStateInvalid_PreviousResultDropped();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_TwoOperations_OneThread_OperationGraphUnchanged", [&testClass]() {
			testClass->Evaluate_TwoOperations_OneThread_OperationGraphUnchanged();
		});

	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_ObservedEnumeratedDirectory", [&testClass]() {
			testClass->Execute_OneOperation_ObservedEnumeratedDirectory();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_EnumeratedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->Execute_TwoOperations_EnumeratedDirectoryWithDeclaredOutputOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_ThreeOperations_EnumeratedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds",
		[&testClass]() {
			testClass
				->Execute_ThreeOperations_EnumeratedDirectoryWithDeclaredOutputOfIndirectDependency_Succeeds();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_EnumeratedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails",
		[&testClass]() {
			testClass
				->Execute_TwoOperations_EnumeratedDirectoryWithDeclaredDirectoryOfUnorderedOperation_Fails();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_DeletedFileNotWritten_Warns", [&testClass]() {
			testClass->Execute_OneOperation_DeletedFileNotWritten_Warns();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_Incremental_EnumeratedDirectory_NotAltered_UpToDate",
		[&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_EnumeratedDirectory_NotAltered_UpToDate();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_Incremental_EnumeratedDirectory_Altered_OutOfDate",
		[&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_EnumeratedDirectory_Altered_OutOfDate();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_Incremental_EnumeratedDirectory_Missing_OutOfDate",
		[&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_EnumeratedDirectory_Missing_OutOfDate();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_UnknownInput_Directory_HasSeparator", [&testClass]() {
			testClass->Execute_OneOperation_UnknownInput_Directory_HasSeparator();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_UnknownInput_File_HasNoSeparator", [&testClass]() {
			testClass->Execute_OneOperation_UnknownInput_File_HasNoSeparator();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_UnknownInput_Missing_HasNoSeparator", [&testClass]() {
			testClass->Execute_OneOperation_UnknownInput_Missing_HasNoSeparator();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_KnownInput_IsNotAskedAbout", [&testClass]() {
			testClass->Execute_OneOperation_KnownInput_IsNotAskedAbout();
		});
	state += Soup::Test::RunTest(
		className, "Execute_OneOperation_UnknownOutput_IsAskedAboutAgain", [&testClass]() {
			testClass->Execute_OneOperation_UnknownOutput_IsAskedAboutAgain();
		});

	return state;
}