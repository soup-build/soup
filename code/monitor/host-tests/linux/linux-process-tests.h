// <copyright file="linux-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that are specific to the ptrace monitor: system calls that fail on their
	/// arguments, and the warning about what a program leaves behind.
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
		void LeftBehind_OneProcess_IsReported() {
			auto result = m_context.Run({"leave-behind", "1"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("1 process(es) of the operation had not exited"),
				"Verify the warning");
			Assert::IsTrue(
				result.HasLogContaining(std::format("({})", processIds[0])),
				"Verify the warning names the process");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreReported() {
			auto result = m_context.Run({"leave-behind", "100"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)100, processIds.size(), "Verify the processes were started");
			TestContext::VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("100 process(es) of the operation had not exited"),
				"Verify the warning");
			Platform::VerifyNothingAttached();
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

		// [[Fact]]
		void ChildrenThatExitByThemselves_AreNotReported() {
			// Children that had ended before the main process, but were not collected by
			// it, were not killed. Their last events race with the exit of the main
			// process, so try a number of times.
			for (int i = 0; i < 20; i++) {
				auto result = m_context.Run({"children-exit-early"});

				Assert::AreEqual(0, result.ExitCode, "Verify exit code");
				Assert::IsFalse(result.HasLogContaining("had not exited"), "Verify no warning");
			}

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
		state += RunTest(className, "LeftBehind_OneProcess_IsReported", [&]() {
			testClass->LeftBehind_OneProcess_IsReported();
		});
		state += RunTest(className, "LeftBehind_ManyProcesses_AreReported", [&]() {
			testClass->LeftBehind_ManyProcesses_AreReported();
		});
		state += RunTest(className, "LeftBehind_ExecFromThread_IsEndedAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsEndedAndReported();
		});
		state += RunTest(className, "ChildrenThatExitByThemselves_AreNotReported", [&]() {
			testClass->ChildrenThatExitByThemselves_AreNotReported();
		});
		return state;
	}
}
