module;

#include <iostream>
#include <memory>

export module Soup.Core.Tests:RunApprovedProcessTests;

import :ApprovedProcessTests;
import Soup.Test.Assert;

export TestState RunApprovedProcessTests() {
	auto className = "ApprovedProcessTests";
	auto testClass = std::make_shared<Soup::Core::UnitTests::ApprovedProcessTests>();
	TestState state = {0, 0};
	state += Soup::Test::RunTest(
		className, "IsMatch_WholeName", [&testClass]() { testClass->IsMatch_WholeName(); });
	state += Soup::Test::RunTest(className, "IsMatch_IgnoresCaseOnWindows", [&testClass]() {
		testClass->IsMatch_IgnoresCaseOnWindows();
	});
	state += Soup::Test::RunTest(className, "Combine_DifferentSizeThrows", [&testClass]() {
		testClass->Combine_DifferentSizeThrows();
	});
	state += Soup::Test::RunTest(
		className, "Validate_Valid", [&testClass]() { testClass->Validate_Valid(); });
	state += Soup::Test::RunTest(className, "Validate_EmptyNameThrows", [&testClass]() {
		testClass->Validate_EmptyNameThrows();
	});
	state += Soup::Test::RunTest(className, "Validate_NameWithDirectoryThrows", [&testClass]() {
		testClass->Validate_NameWithDirectoryThrows();
	});
	state += Soup::Test::RunTest(className, "Validate_EmptyReasonThrows", [&testClass]() {
		testClass->Validate_EmptyReasonThrows();
	});
	state += Soup::Test::RunTest(className, "Validate_DuplicateThrows", [&testClass]() {
		testClass->Validate_DuplicateThrows();
	});

	return state;
}
