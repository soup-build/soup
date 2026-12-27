module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunGenerateResultTests;

import :GenerateResultTests;
import Soup.Test.Assert;

export TestState RunGenerateResultTests() {
	auto className = "GenerateResultTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::GenerateResultTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(className, "RoundTrip_ApprovedProcesses", [&testClass]() {
		testClass->RoundTrip_ApprovedProcesses();
	});
	state +=
		Soup::Test::RunTest(className, "Deserialize_PreviousFileVersionThrows", [&testClass]() {
			testClass->Deserialize_PreviousFileVersionThrows();
		});

	return state;
}
