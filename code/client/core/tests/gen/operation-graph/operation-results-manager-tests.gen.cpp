module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunOperationResultsManagerTests;

import :OperationResultsManagerTests;
import Soup.Test.Assert;

export TestState RunOperationResultsManagerTests() {
	auto className = "OperationResultsManagerTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::OperationResultsManagerTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(className, "TryLoadFromFile_MissingFile", [&testClass]() {
		testClass->TryLoadFromFile_MissingFile();
	});
	state += Soup::Test::RunTest(className, "TryLoadFromFile_GarbageFile", [&testClass]() {
		testClass->TryLoadFromFile_GarbageFile();
	});
	state += Soup::Test::RunTest(className, "TryLoadFromFile_SimpleFile", [&testClass]() {
		testClass->TryLoadFromFile_SimpleFile();
	});
	state +=
		Soup::Test::RunTest(className, "SaveState", [&testClass]() { testClass->SaveState(); });
	state += Soup::Test::RunTest(className, "TryLoadFromFile_PreviousVersion", [&testClass]() {
		testClass->TryLoadFromFile_PreviousVersion();
	});
	state += Soup::Test::RunTest(
		className, "SaveState_ObservedEnumeratedDirectory_RoundTrip", [&testClass]() {
			testClass->SaveState_ObservedEnumeratedDirectory_RoundTrip();
		});

	return state;
}