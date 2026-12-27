// <copyright file="approved-process-tests.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

export module Soup.Core.Tests:ApprovedProcessTests;

import Monitor.Host;
import Opal;
import Soup.Core;
import Soup.Test.Assert;

using namespace Opal;
using namespace Opal::System;
using namespace Soup::Test;

namespace Soup::Core::UnitTests {
	export class ApprovedProcessTests {
	public:
		// [[Fact]]
		void IsMatch_WholeName() {
			auto uut = ApprovedProcess("helper.exe", "Reason");

			Assert::IsTrue(uut.IsMatch("helper.exe"), "Verify same name");
			Assert::IsFalse(uut.IsMatch("helper"), "Verify shorter name");
			Assert::IsFalse(uut.IsMatch("helper.exe2"), "Verify longer name");
			Assert::IsFalse(uut.IsMatch(""), "Verify empty name");
		}

		// [[Fact]]
		void IsMatch_IgnoresCaseOnWindows() {
			auto uut = ApprovedProcess("Helper.exe", "Reason");

#if defined(_WIN32)
			Assert::IsTrue(uut.IsMatch("hELPER.EXE"), "Verify different case");
#else
			Assert::IsFalse(uut.IsMatch("hELPER.EXE"), "Verify different case");
#endif
		}

		// [[Fact]]
		void Combine_DifferentSizeThrows() {
			auto exception = Assert::Throws<std::runtime_error>(
				[]() { auto actual = ApprovedProcess::Combine({"a", "b"}, {"Reason"}); });

			Assert::AreEqual(
				"Approved processes must have a name and a reason each.",
				exception.what(),
				"Verify Exception message");
		}

		// [[Fact]]
		void Validate_Valid() {
			ApprovedProcess::Validate({});
			ApprovedProcess::Validate(
				ApprovedProcess::Combine({"vctip.exe", "my helper"}, {"Reason", "Reason"}));
		}

		// [[Fact]]
		void Validate_EmptyNameThrows() {
			VerifyInvalid({{"", "Reason"}}, "Approved process name must not be empty.");
			VerifyInvalid({{" ", "Reason"}}, "Approved process name must not be empty.");
		}

		// [[Fact]]
		void Validate_NameWithDirectoryThrows() {
			for (auto name : {"bin/helper", "/helper", "bin\\helper.exe", ".", ".."}) {
				VerifyInvalid(
					{{name, "Reason"}},
					std::format(
						"Approved process name must be a file name without a directory: \"{}\"",
						name));
			}
		}

		// [[Fact]]
		void Validate_EmptyReasonThrows() {
			for (auto reason : {"", " \t\n"}) {
				VerifyInvalid(
					{{"helper", reason}},
					"Approved process \"helper\" must have a reason why it has to exist.");
			}
		}

		// [[Fact]]
		void Validate_DuplicateThrows() {
			VerifyInvalid(
				{{"helper", "Reason 1"}, {"other", "Reason 2"}, {"helper", "Reason 3"}},
				"Approved process \"helper\" is listed more than once.");
		}

	private:
		void VerifyInvalid(
			const std::vector<ApprovedProcess> &approvedProcesses, const std::string &expected) {
			auto exception = Assert::Throws<std::runtime_error>(
				[&]() { ApprovedProcess::Validate(approvedProcesses); });

			Assert::AreEqual(expected, std::string(exception.what()), "Verify Exception message");
		}
	};
}
