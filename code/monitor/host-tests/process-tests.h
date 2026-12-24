// <copyright file="process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// What a monitored process has to do on every platform: run the program, hand
	/// back its result and report the files it touched.
	/// </summary>
	class ProcessTests {
	public:
		ProcessTests(const TestContext &context) : m_context(context) {
		}

		// [[Fact]]
		void ExitCode_Zero() {
			auto result = m_context.Run({"exit", "0"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void ExitCode_NonZero() {
			auto result = m_context.Run({"exit", "3"});

			Assert::AreEqual(3, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void Output_Captured() {
			auto result = m_context.Run({"print", "to-out", "to-error"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::AreEqual(std::string("to-out"), result.StandardOutput, "Verify stdout");
			Assert::AreEqual(std::string("to-error"), result.StandardError, "Verify stderr");
		}

		// [[Fact]]
		void Output_LargerThanPipe() {
			// A program that writes more than a pipe holds must not stall
			auto result = m_context.Run({"flood", "512"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::AreEqual(
				(size_t)512 * 1024, result.StandardOutput.size(), "Verify all of stdout is read");
			Assert::AreEqual(
				(size_t)512 * 1024, result.StandardError.size(), "Verify all of stderr is read");
		}

		// [[Fact]]
		void Read_ExistingFile() {
			m_context.WriteFile("read-existing.txt");
			auto file = m_context.GetFile("read-existing.txt");

			auto result = m_context.Run({"read", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.HasEvent(std::format("read: {} exists", file)), "Verify read is reported");
		}

		// [[Fact]]
		void Read_MissingFile() {
			auto file = m_context.GetFile("read-missing.txt");

			auto result = m_context.Run({"read", file});

			Assert::AreEqual(1, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.HasEvent(std::format("read: {} missing", file)),
				"Verify failed read is reported");
		}

		// [[Fact]]
		void Read_PathTooLong_IsNotAnError() {
			// The call fails in the program on its argument. That is the business of the
			// program, not a failure of the monitor.
			auto file = m_context.GetFile(std::string(5000, 'a'));

			auto result = m_context.Run({"read", file});

			Assert::AreEqual(1, result.ExitCode, "Verify exit code");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void Write_File() {
			auto file = m_context.GetFile("write.txt");

			auto result = m_context.Run({"write", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(m_context.Exists("write.txt"), "Verify file is written");
			Assert::IsTrue(
				result.HasEvent(std::format("write: {}", file)), "Verify write is reported");
		}

		// [[Fact]]
		void Delete_File() {
			m_context.WriteFile("delete.txt");
			auto file = m_context.GetFile("delete.txt");

			auto result = m_context.Run({"delete", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsFalse(m_context.Exists("delete.txt"), "Verify file is deleted");
			Assert::IsTrue(
				result.HasEvent(std::format("delete: {}", file)), "Verify delete is reported");
		}

		// [[Fact]]
		void ChildProcess_WriteIsReported() {
			auto file = m_context.GetFile("child-write.txt");

			auto result = m_context.Run({"spawn", "write", file});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(m_context.Exists("child-write.txt"), "Verify file is written");
			Assert::IsTrue(
				result.HasEvent(std::format("write: {}", file)),
				"Verify write of the child is reported");
		}

		// [[Fact]]
		void ChildProcess_ExitCodeIsOfMainProcess() {
			auto result = m_context.Run({"spawn", "exit", "5"});

			Assert::AreEqual(5, result.ExitCode, "Verify exit code");
		}

		// [[Fact]]
		void Sequential_NothingCarriesOver() {
			auto first = m_context.GetFile("sequential-first.txt");
			auto second = m_context.GetFile("sequential-second.txt");

			auto firstResult = m_context.Run({"write", first});
			auto secondResult = m_context.Run({"write", second});

			Assert::IsTrue(firstResult.HasEvent(std::format("write: {}", first)), "Verify first");
			Assert::IsTrue(secondResult.HasEvent(std::format("write: {}", second)), "Verify second");
			Assert::IsFalse(
				secondResult.HasEventContaining("sequential-first.txt"),
				"Verify the first operation is not reported for the second");
		}

		// [[Fact]]
		void MissingExecutable_FailsOperation() {
			// A program that cannot be started is a failed operation with the reason in
			// its output, the same as a program that starts and fails
			auto executable = m_context.GetFile("does-not-exist");

			auto result = m_context.Run(executable, m_context.GetFile(""), {}, false);

			Assert::AreEqual(127, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				RecordingMonitor::NormalizePath(result.StandardError).find(executable) !=
					std::string::npos,
				"Verify stderr names the executable");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void MissingWorkingDirectory_FailsOperation() {
			auto directory = m_context.GetFile("does-not-exist/");

			auto result = m_context.Run(m_context.GetTarget(), directory, {"exit", "0"}, false);

			Assert::AreEqual(127, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				RecordingMonitor::NormalizePath(result.StandardError).find(directory) !=
					std::string::npos,
				"Verify stderr names the directory");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_OneProcess_IsEnded() {
			// What an operation started does not outlive it
			auto result = m_context.Run({"leave-behind", "1"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_OneProcess_IsReported() {
			// Ending a process can cut its work short, the author of the build is told
			auto result = m_context.Run({"leave-behind", "1"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)1, processIds.size(), "Verify one process was started");
			Assert::IsTrue(
				result.HasLogContaining("1 process(es) of the operation had not exited"),
				"Verify the warning");
			Assert::IsTrue(
				result.HasLogContaining(std::format("({})", processIds[0])),
				"Verify the warning names the process");
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreEnded() {
			auto result = m_context.Run({"leave-behind", "100"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			Assert::AreEqual((size_t)100, processIds.size(), "Verify the processes were started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreReported() {
			auto result = m_context.Run({"leave-behind", "100"});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(
				result.HasLogContaining("100 process(es) of the operation had not exited"),
				"Verify the warning");
		}

		// [[Fact]]
		void ChildrenThatExitByThemselves_AreNotReported() {
			// Children that had ended before the main process were not left behind. On
			// Linux their last events race with the exit of the main process, so try a
			// number of times.
			for (int i = 0; i < 20; i++) {
				auto result = m_context.Run({"children-exit-early"});

				Assert::AreEqual(0, result.ExitCode, "Verify exit code");
				Assert::IsFalse(result.HasLogContaining("had not exited"), "Verify no warning");
			}

			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void MonitorThrows_NextOperationIsClean() {
			// The callback fails while a child of the program is in the middle of a
			// write and its parent waits for it
			auto file = m_context.GetFile("monitor-throws.txt");

			bool threw = false;
			try {
				m_context.Run(
					m_context.GetTarget(), m_context.GetFile(""), {"spawn", "write", file}, true);
			} catch (const std::runtime_error &error) {
				threw = std::string_view(error.what()).find("write rejected") != std::string::npos;
			}

			Assert::IsTrue(threw, "Verify the error of the callback is passed on");
			Platform::VerifyNothingAttached();

			// The next operation runs, and sees nothing of the last one
			auto next = m_context.GetFile("monitor-throws-next.txt");
			auto result = m_context.Run({"write", next});

			Assert::AreEqual(0, result.ExitCode, "Verify exit code");
			Assert::IsTrue(result.HasEvent(std::format("write: {}", next)), "Verify next write");
			Assert::IsFalse(
				result.HasEventContaining("monitor-throws.txt"),
				"Verify the abandoned operation is not reported for the next");
			Platform::VerifyNothingAttached();
		}

	private:
		const TestContext &m_context;
	};

	TestState RunProcessTests(const TestContext &context) {
		auto className = "ProcessTests";
		auto testClass = std::make_shared<ProcessTests>(context);
		TestState state = {0, 0};
		state += RunTest(className, "ExitCode_Zero", [&]() { testClass->ExitCode_Zero(); });
		state += RunTest(className, "ExitCode_NonZero", [&]() { testClass->ExitCode_NonZero(); });
		state += RunTest(className, "Output_Captured", [&]() { testClass->Output_Captured(); });
		state += RunTest(
			className, "Output_LargerThanPipe", [&]() { testClass->Output_LargerThanPipe(); });
		state += RunTest(className, "Read_ExistingFile", [&]() { testClass->Read_ExistingFile(); });
		state += RunTest(className, "Read_MissingFile", [&]() { testClass->Read_MissingFile(); });
		state += RunTest(className, "Read_PathTooLong_IsNotAnError", [&]() {
			testClass->Read_PathTooLong_IsNotAnError();
		});
		state += RunTest(className, "Write_File", [&]() { testClass->Write_File(); });
		state += RunTest(className, "Delete_File", [&]() { testClass->Delete_File(); });
		state += RunTest(className, "ChildProcess_WriteIsReported", [&]() {
			testClass->ChildProcess_WriteIsReported();
		});
		state += RunTest(className, "ChildProcess_ExitCodeIsOfMainProcess", [&]() {
			testClass->ChildProcess_ExitCodeIsOfMainProcess();
		});
		state += RunTest(className, "Sequential_NothingCarriesOver", [&]() {
			testClass->Sequential_NothingCarriesOver();
		});
		state += RunTest(className, "MissingExecutable_FailsOperation", [&]() {
			testClass->MissingExecutable_FailsOperation();
		});
		state += RunTest(className, "MissingWorkingDirectory_FailsOperation", [&]() {
			testClass->MissingWorkingDirectory_FailsOperation();
		});
		state += RunTest(className, "LeftBehind_OneProcess_IsEnded", [&]() {
			testClass->LeftBehind_OneProcess_IsEnded();
		});
		state += RunTest(className, "LeftBehind_OneProcess_IsReported", [&]() {
			testClass->LeftBehind_OneProcess_IsReported();
		});
		state += RunTest(className, "LeftBehind_ManyProcesses_AreEnded", [&]() {
			testClass->LeftBehind_ManyProcesses_AreEnded();
		});
		state += RunTest(className, "LeftBehind_ManyProcesses_AreReported", [&]() {
			testClass->LeftBehind_ManyProcesses_AreReported();
		});
		state += RunTest(className, "ChildrenThatExitByThemselves_AreNotReported", [&]() {
			testClass->ChildrenThatExitByThemselves_AreNotReported();
		});
		state += RunTest(className, "MonitorThrows_NextOperationIsClean", [&]() {
			testClass->MonitorThrows_NextOperationIsClean();
		});
		return state;
	}
}
