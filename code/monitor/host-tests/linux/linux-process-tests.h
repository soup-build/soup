// <copyright file="linux-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that are specific to the ptrace monitor: how a program that cannot be
	/// started is reported, system calls that fail on their arguments and the cleanup
	/// of everything a program leaves behind.
	/// </summary>
	class LinuxProcessTests {
	public:
		LinuxProcessTests(const TestContext &context) : m_context(context) {
		}

		// [[Fact]]
		void MissingExecutable_FailsOperation() {
			auto executable = m_context.GetFile("does-not-exist");

			auto result = m_context.Run(executable, m_context.GetFile(""), {}, false);

			Assert::AreEqual(127, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.StandardError.find("Failed to start child") != std::string::npos,
				"Verify the reason is in stderr");
			Assert::IsTrue(
				result.StandardError.find(executable) != std::string::npos,
				"Verify the executable is named");
			VerifyNoChildren();
		}

		// [[Fact]]
		void MissingWorkingDirectory_FailsOperation() {
			auto directory = m_context.GetFile("does-not-exist/");

			auto result = m_context.Run(m_context.GetTarget(), directory, {"exit", "0"}, false);

			Assert::AreEqual(127, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.StandardError.find("Failed to set working directory") != std::string::npos,
				"Verify the reason is in stderr");
			VerifyNoChildren();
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
		void LeftBehind_OneProcess_IsKilledAndReported() {
			auto result = m_context.Run({"leave-behind", "1"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("1 process(es) of the operation had not exited"),
				"Verify the warning");
			Assert::IsTrue(
				result.HasLogContaining(std::format("({})", processIds[0])),
				"Verify the warning names the process");
			VerifyNoChildren();
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreKilled() {
			auto result = m_context.Run({"leave-behind", "100"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)100, processIds.size(), "Verify the processes were started");
			VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("100 process(es) of the operation had not exited"),
				"Verify the warning");
			VerifyNoChildren();
		}

		// [[Fact]]
		void LeftBehind_ExecFromThread_IsKilledAndReported() {
			// The former main thread reports its exit before the new program takes
			// over its id, the process must still count as running
			auto result = m_context.Run({"leave-behind-thread-exec"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			VerifyNotRunning(processIds);
			Assert::IsTrue(
				result.HasLogContaining("1 process(es) of the operation had not exited"),
				"Verify the warning");
			VerifyNoChildren();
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

			VerifyNoChildren();
		}

		// [[Fact]]
		void MonitorThrows_NothingSurvives() {
			// The callback fails while a child of the program is in the middle of a
			// system call and its parent waits for it
			auto file = m_context.GetFile("monitor-throws.txt");

			bool threw = false;
			try {
				m_context.Run(m_context.GetTarget(), m_context.GetFile(""), {"spawn", "write", file}, true);
			} catch (const std::runtime_error &error) {
				threw = std::string_view(error.what()).find("write rejected") != std::string::npos;
			}

			Assert::IsTrue(threw, "Verify the error of the callback is passed on");
			VerifyNoChildren();

			// The thread can trace the next operation, and sees nothing of the last one
			auto next = m_context.GetFile("monitor-throws-next.txt");
			auto result = m_context.Run({"write", next});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(result.HasEvent(std::format("write: {}", next)), "Verify next write");
			Assert::IsFalse(
				result.HasEventContaining("monitor-throws.txt"),
				"Verify the abandoned operation is not reported for the next");
			VerifyNoChildren();
		}

	private:
		static std::vector<pid_t> ParseProcessIds(const std::string &output) {
			auto result = std::vector<pid_t>();
			auto stream = std::istringstream(output);
			pid_t value;
			while (stream >> value)
				result.push_back(value);
			return result;
		}

		/// <summary>
		/// A process is gone, or is a zombie that only waits for its parent
		/// </summary>
		static bool IsRunning(pid_t processId) {
			auto file = std::ifstream(std::format("/proc/{}/stat", processId));
			auto content = std::string();
			if (!file.is_open() || !std::getline(file, content))
				return false;

			// pid (name) state ...
			auto end = content.rfind(')');
			if (end == std::string::npos || end + 2 >= content.size())
				return false;
			auto state = content[end + 2];
			return state != 'Z' && state != 'X';
		}

		static void VerifyNotRunning(const std::vector<pid_t> &processIds) {
			for (auto processId : processIds) {
				if (IsRunning(processId))
					Assert::Fail(std::format("Process {} is still running", processId));
			}
		}

		/// <summary>
		/// Every traced task is a child of this thread for wait, whoever started it.
		/// When wait has nothing left, nothing is traced any more.
		/// </summary>
		static void VerifyNoChildren() {
			int status;
			auto result = waitpid(-1, &status, __WALL | WNOHANG);
			if (result != -1 || errno != ECHILD)
				Assert::Fail(std::format("A task is still attached to the test: {}", result));
		}

		const TestContext &m_context;
	};

	TestState RunLinuxProcessTests(const TestContext &context) {
		auto className = "LinuxProcessTests";
		auto testClass = std::make_shared<LinuxProcessTests>(context);
		TestState state = {0, 0};
		state += RunTest(className, "MissingExecutable_FailsOperation", [&]() {
			testClass->MissingExecutable_FailsOperation();
		});
		state += RunTest(className, "MissingWorkingDirectory_FailsOperation", [&]() {
			testClass->MissingWorkingDirectory_FailsOperation();
		});
		state += RunTest(className, "BadPointers_AreNotAnError", [&]() {
			testClass->BadPointers_AreNotAnError();
		});
		state += RunTest(className, "LeftBehind_OneProcess_IsKilledAndReported", [&]() {
			testClass->LeftBehind_OneProcess_IsKilledAndReported();
		});
		state += RunTest(className, "LeftBehind_ManyProcesses_AreKilled", [&]() {
			testClass->LeftBehind_ManyProcesses_AreKilled();
		});
		state += RunTest(className, "LeftBehind_ExecFromThread_IsKilledAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsKilledAndReported();
		});
		state += RunTest(className, "ChildrenThatExitByThemselves_AreNotReported", [&]() {
			testClass->ChildrenThatExitByThemselves_AreNotReported();
		});
		state += RunTest(className, "MonitorThrows_NothingSurvives", [&]() {
			testClass->MonitorThrows_NothingSurvives();
		});
		return state;
	}
}
