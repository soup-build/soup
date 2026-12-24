// <copyright file="linux-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that only exist on Linux. A system call with a bad pointer fails with an
	/// error there, on Windows the same mistake ends the program before the call is
	/// made. And only exec replaces the program of a running process.
	/// </summary>
	class LinuxProcessTests {
	public:
		LinuxProcessTests(const TestContext &context) : m_context(context) {
		}

		// [[Fact]]
		void BadPointers_AreNotAnError() {
			// The calls fail in the program with EFAULT, there is nothing to record and
			// nothing wrong with the build
			auto result = m_context.Run({"bad-pointers"});

			Assert::AreEqual(std::string(), result.StandardError, "Verify stderr");
			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void LeftBehind_ExecFromThread_IsEndedAndReported() {
			// The former main thread reports its exit before the new program takes
			// over its id, the process must still count as running
			auto result = m_context.Run({"leave-behind-thread-exec"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("1 process(es) of the operation had not exited"),
				"Verify the warning");
			Platform::VerifyNothingAttached();
		}

	private:
		const TestContext &m_context;
	};

	TestState RunLinuxProcessTests(const TestContext &context) {
		auto className = "LinuxProcessTests";
		auto testClass = std::make_shared<LinuxProcessTests>(context);
		TestState state = {0, 0};
		state += RunTest(className, "BadPointers_AreNotAnError", [&]() {
			testClass->BadPointers_AreNotAnError();
		});
		state += RunTest(className, "LeftBehind_ExecFromThread_IsEndedAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsEndedAndReported();
		});
		return state;
	}
}
