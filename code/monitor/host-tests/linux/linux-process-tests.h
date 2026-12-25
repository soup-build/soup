// <copyright file="linux-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that only exist on Linux.
	/// </summary>
	class LinuxProcessTests {
	public:
		LinuxProcessTests(const TestContext &context) : m_context(context) {
		}

		// A system call given an unreadable pointer fails with EFAULT. The monitor
		// must skip it, not fail the operation because it cannot read the path either.
		// Linux only: on Windows a bad pointer crashes the program before any call
		// the monitor sees.
		// [[Fact]]
		void BadPointers_AreNotAnError() {
			auto result = m_context.Run({"bad-pointers"});

			Assert::AreEqual(std::string(), result.StandardError, "Verify stderr");
			result.VerifyExitCode(0);
		}

		// access() is how a tool checks a path without opening it.
		// Linux only: Windows has no separate call for it.
		// [[Fact]]
		void Access_IsReported() {
			m_context.WriteFile("access-existing.txt");
			auto existing = m_context.GetFile("access-existing.txt");
			auto missing = m_context.GetFile("access-missing.txt");

			auto existingResult = m_context.Run({"access", existing});
			auto missingResult = m_context.Run({"access", missing});

			existingResult.VerifyExitCode(0);
			existingResult.VerifyEvent(std::format("read: {} exists", existing));
			missingResult.VerifyExitCode(1);
			missingResult.VerifyEvent(std::format("read: {} missing", missing));
		}

		// readlink on a regular file fails with EINVAL, which still tells the
		// program the path exists.
		// Linux only: there is no readlink on Windows.
		// [[Fact]]
		void ReadLink_IsReported() {
			m_context.WriteFile("readlink-existing.txt");
			auto existing = m_context.GetFile("readlink-existing.txt");
			auto missing = m_context.GetFile("readlink-missing.txt");

			auto existingResult = m_context.Run({"readlink", existing});
			auto missingResult = m_context.Run({"readlink", missing});

			existingResult.VerifyExitCode(1);
			existingResult.VerifyEvent(std::format("read: {} exists", existing));
			missingResult.VerifyExitCode(1);
			missingResult.VerifyEvent(std::format("read: {} missing", missing));
		}

		// After exec from a secondary thread the old main thread reports its exit
		// before the new program takes over its id. The process must still count as
		// running, so it is ended and reported like any other left behind.
		// Linux only: Windows has no exec that replaces a running program.
		// [[Fact]]
		void LeftBehind_ExecFromThread_IsEndedAndReported() {
			auto result = m_context.Run({"leave-behind-thread-exec"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			result.VerifyLogContaining("1 process(es) of the operation had not exited");
			Platform::VerifyNothingAttached();
		}

	private:
		const TestContext &m_context;
	};

	TestState RunLinuxProcessTests(const TestContext &context) {
		auto className = "LinuxProcessTests";
		auto testClass = std::make_shared<LinuxProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "BadPointers_AreNotAnError", [&]() {
			testClass->BadPointers_AreNotAnError();
		});
		state += RunMonitorTest(
			className, "Access_IsReported", [&]() { testClass->Access_IsReported(); });
		state += RunMonitorTest(
			className, "ReadLink_IsReported", [&]() { testClass->ReadLink_IsReported(); });
		state += RunMonitorTest(className, "LeftBehind_ExecFromThread_IsEndedAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsEndedAndReported();
		});
		return state;
	}
}
