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
		className, "Execute_OneOperation_ObservedInputMissing", [&testClass]() {
			testClass->Execute_OneOperation_ObservedInputMissing();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_Incremental_InputMissing_StillMissing_UpToDate",
		[&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_InputMissing_StillMissing_UpToDate();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_OneOperation_Incremental_InputMissing_Created_OutOfDate",
		[&testClass]() {
			testClass->Evaluate_OneOperation_Incremental_InputMissing_Created_OutOfDate();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_DeleteOnClose_Restored",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_DeleteOnClose_Restored();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_ProbeDirectoryFormThenWrite_NotMissing",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_ProbeDirectoryFormThenWrite_NotMissing();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_WriteDeleteProbe_Missing",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_WriteDeleteProbe_Missing();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_FoundThenDeleted_Restored",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_FoundThenDeleted_Restored();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_FoundOtherFormThenProbe_NotMissing",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_FoundOtherFormThenProbe_NotMissing();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_OneOperation_InputMissing_ExistsWhenFinished_Dropped",
		[&testClass]() {
			testClass->Execute_OneOperation_InputMissing_ExistsWhenFinished_Dropped();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Kept",
		[&testClass]() {
			testClass->Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Kept();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Directory_Dropped",
		[&testClass]() {
			testClass->Execute_TwoOperations_InputMissing_CreatedByDeclaredOutput_Directory_Dropped();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_InputMissing_CreatedByObservedOutput_RestoredLater",
		[&testClass]() {
			testClass->Execute_TwoOperations_InputMissing_CreatedByObservedOutput_RestoredLater();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_InputMissing_CreatedByPreviousObservedOutput_Kept",
		[&testClass]() {
			testClass->Execute_TwoOperations_InputMissing_CreatedByPreviousObservedOutput_Kept();
		});
	state += Soup::Test::RunTest(
		className,
		"Execute_TwoOperations_InputMissing_DeclaredInput_Dropped",
		[&testClass]() {
			testClass->Execute_TwoOperations_InputMissing_DeclaredInput_Dropped();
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

	return state;
}