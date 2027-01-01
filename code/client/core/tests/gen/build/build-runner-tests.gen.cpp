module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunBuildRunnerTests;

import :BuildRunnerTests;
import Soup.Test.Assert;

export TestState RunBuildRunnerTests() {
	auto className = "BuildRunnerTests";
	auto testClass = std::make_shared<Soup::Core::Build::UnitTests::BuildRunnerTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(
		className, "Initialize_Success", [&testClass]() { testClass->Initialize_Success(); });
	state += Soup::Test::RunTest(className, "Execute_NoDependencies", [&testClass]() {
		testClass->Execute_NoDependencies();
	});
	state +=
		Soup::Test::RunTest(className, "Execute_NoDependencies_HasPreprocessors", [&testClass]() {
			testClass->Execute_NoDependencies_HasPreprocessors();
		});
	state += Soup::Test::RunTest(className, "Execute_TriangleDependency_NoRebuild", [&testClass]() {
		testClass->Execute_TriangleDependency_NoRebuild();
	});
	state += Soup::Test::RunTest(className, "Execute_BuildDependency", [&testClass]() {
		testClass->Execute_BuildDependency();
	});
	state += Soup::Test::RunTest(
		className, "Execute_PackageLock_OverrideBuildDependency", [&testClass]() {
			testClass->Execute_PackageLock_OverrideBuildDependency();
		});
	state += Soup::Test::RunTest(
		className, "Execute_PreviousResults_OlderThanGraph_Discarded", [&testClass]() {
			testClass->Execute_PreviousResults_OlderThanGraph_Discarded();
		});
	state += Soup::Test::RunTest(
		className, "Execute_PreviousResults_NewerThanGraph_Kept", [&testClass]() {
			testClass->Execute_PreviousResults_NewerThanGraph_Kept();
		});
	state += Soup::Test::RunTest(
		className, "Execute_PreviousResults_SameTimeAsGraph_Kept", [&testClass]() {
			testClass->Execute_PreviousResults_SameTimeAsGraph_Kept();
		});
	state += Soup::Test::RunTest(
		className, "Execute_GraphRegenerated_MergedResultsSaved", [&testClass]() {
			testClass->Execute_GraphRegenerated_MergedResultsSaved();
		});
	state +=
		Soup::Test::RunTest(className, "Execute_EvaluateFails_PartialResultsSaved", [&testClass]() {
			testClass->Execute_EvaluateFails_PartialResultsSaved();
		});
	state += Soup::Test::RunTest(
		className, "Execute_Phase2PreviousResults_OlderThanGraph_Discarded", [&testClass]() {
			testClass->Execute_Phase2PreviousResults_OlderThanGraph_Discarded();
		});
	state += Soup::Test::RunTest(
		className, "Execute_Phase2PreviousResults_NewerThanGraph_Kept", [&testClass]() {
			testClass->Execute_Phase2PreviousResults_NewerThanGraph_Kept();
		});
	state +=
		Soup::Test::RunTest(className, "Execute_FileAdded_GenerateInputOutdated", [&testClass]() {
			testClass->Execute_FileAdded_GenerateInputOutdated();
		});
	state +=
		Soup::Test::RunTest(className, "Execute_FileRemoved_GenerateInputOutdated", [&testClass]() {
			testClass->Execute_FileRemoved_GenerateInputOutdated();
		});
	state += Soup::Test::RunTest(
		className, "Execute_FilesUnchanged_GenerateInputUpToDate", [&testClass]() {
			testClass->Execute_FilesUnchanged_GenerateInputUpToDate();
		});
	state += Soup::Test::RunTest(
		className, "Execute_SuccessfulBuild_RemovesOldOperations", [&testClass]() {
			testClass->Execute_SuccessfulBuild_RemovesOldOperations();
		});
	state +=
		Soup::Test::RunTest(className, "Execute_FailedBuild_KeepsUnrunOperations", [&testClass]() {
			testClass->Execute_FailedBuild_KeepsUnrunOperations();
		});
	state += Soup::Test::RunTest(
		className, "Execute_GraphRegenerated_ReplacedOperationKeepsOnlyNewResult", [&testClass]() {
			testClass->Execute_GraphRegenerated_ReplacedOperationKeepsOnlyNewResult();
		});
	state += Soup::Test::RunTest(
		className, "Execute_FirstBuild_NoPreviousResults_SavesResults", [&testClass]() {
			testClass->Execute_FirstBuild_NoPreviousResults_SavesResults();
		});

	return state;
}
