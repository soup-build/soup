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
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_Approved", [&testClass]() {
		testClass->Execute_LeftBehind_Approved();
	});
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_NotApproved", [&testClass]() {
		testClass->Execute_LeftBehind_NotApproved();
	});
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_DifferentCase", [&testClass]() {
		testClass->Execute_LeftBehind_DifferentCase();
	});
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_Mixed", [&testClass]() {
		testClass->Execute_LeftBehind_Mixed();
	});
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_Unidentified", [&testClass]() {
		testClass->Execute_LeftBehind_Unidentified();
	});
	state += Soup::Test::RunTest(className, "Execute_LeftBehind_WarnOnly", [&testClass]() {
		testClass->Execute_LeftBehind_WarnOnly();
	});
	state +=
		Soup::Test::RunTest(className, "Execute_LeftBehind_Mixed_NonZeroExitCode", [&testClass]() {
			testClass->Execute_LeftBehind_Mixed_NonZeroExitCode();
		});
	state += Soup::Test::RunTest(
		className, "Execute_LeftBehind_Approved_NonZeroExitCode", [&testClass]() {
			testClass->Execute_LeftBehind_Approved_NonZeroExitCode();
		});
	state += Soup::Test::RunTest(
		className, "Execute_LeftBehind_NotApproved_UndeclaredInput", [&testClass]() {
			testClass->Execute_LeftBehind_NotApproved_UndeclaredInput();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_LeftBehind_WarnOnly_ThenStrict_RunsAgain", [&testClass]() {
			testClass->Evaluate_LeftBehind_WarnOnly_ThenStrict_RunsAgain();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_LeftBehind_WarnOnly_ThenStrict_NothingUnapproved_UpToDate",
		[&testClass]() {
			testClass->Evaluate_LeftBehind_WarnOnly_ThenStrict_NothingUnapproved_UpToDate();
		});
	state += Soup::Test::RunTest(
		className,
		"Evaluate_LeftBehind_Unidentified_WarnOnly_ThenStrict_RunsAgain",
		[&testClass]() {
			testClass->Evaluate_LeftBehind_Unidentified_WarnOnly_ThenStrict_RunsAgain();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_LeftBehind_ApprovalRemoved_RunsAgain", [&testClass]() {
			testClass->Evaluate_LeftBehind_ApprovalRemoved_RunsAgain();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_LeftBehind_NotMonitored_ThenStrict_RunsAgain", [&testClass]() {
			testClass->Evaluate_LeftBehind_NotMonitored_ThenStrict_RunsAgain();
		});
	state += Soup::Test::RunTest(
		className, "Evaluate_LeftBehind_NotMonitored_ThenWarnOnly_RunsAgain", [&testClass]() {
			testClass->Evaluate_LeftBehind_NotMonitored_ThenWarnOnly_RunsAgain();
		});
	state +=
		Soup::Test::RunTest(className, "Evaluate_LeftBehind_WriteFile_UpToDate", [&testClass]() {
			testClass->Evaluate_LeftBehind_WriteFile_UpToDate();
		});

	return state;
}
