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

			result.VerifyExitCode(0);
		}

		// [[Fact]]
		void ExitCode_NonZero() {
			auto result = m_context.Run({"exit", "3"});

			result.VerifyExitCode(3);
		}

		// [[Fact]]
		void Output_Captured() {
			auto result = m_context.Run({"print", "to-out", "to-error"});

			result.VerifyExitCode(0);
			Assert::AreEqual(std::string("to-out"), result.StandardOutput, "Verify stdout");
			Assert::AreEqual(std::string("to-error"), result.StandardError, "Verify stderr");
		}

		// [[Fact]]
		void Output_LargerThanPipe() {
			// A program that writes more than a pipe holds must not stall
			auto result = m_context.Run({"flood", "512"});

			result.VerifyExitCode(0);
			VerifyEqual(
				(size_t)512 * 1024, result.StandardOutput.size(), "Verify all of stdout is read");
			VerifyEqual(
				(size_t)512 * 1024, result.StandardError.size(), "Verify all of stderr is read");
		}

		// [[Fact]]
		void Read_ExistingFile() {
			m_context.WriteFile("read-existing.txt");
			auto file = m_context.GetFile("read-existing.txt");

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
		}

		// [[Fact]]
		void Read_MissingFile() {
			auto file = m_context.GetFile("read-missing.txt");

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", file));
		}

		// [[Fact]]
		void Read_PathTooLong_IsNotAnError() {
			// The call fails in the program on its argument. That is the business of the
			// program, not a failure of the monitor.
			auto file = m_context.GetFile(std::string(5000, 'a'));

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(1);
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void Write_File() {
			auto file = m_context.GetFile("write.txt");

			auto result = m_context.Run({"write", file});

			result.VerifyExitCode(0);
			result.Verify(m_context.Exists("write.txt"), "Verify file is written");
			result.VerifyEvent(std::format("write: {}", file));
		}

		// [[Fact]]
		void Delete_File() {
			m_context.WriteFile("delete.txt");
			auto file = m_context.GetFile("delete.txt");

			auto result = m_context.Run({"delete", file});

			result.VerifyExitCode(0);
			result.Verify(!m_context.Exists("delete.txt"), "Verify file is deleted");
			result.VerifyEvent(std::format("delete: {}", file));
		}

		// [[Fact]]
		void ChildProcess_WriteIsReported() {
			auto file = m_context.GetFile("child-write.txt");

			auto result = m_context.Run({"spawn", "write", file});

			result.VerifyExitCode(0);
			result.Verify(m_context.Exists("child-write.txt"), "Verify file is written");
			result.VerifyEvent(std::format("write: {}", file));
		}

		// [[Fact]]
		void ChildProcess_ExitCodeIsOfMainProcess() {
			auto result = m_context.Run({"spawn", "exit", "5"});

			result.VerifyExitCode(5);
		}

		// [[Fact]]
		void Sequential_NothingCarriesOver() {
			auto first = m_context.GetFile("sequential-first.txt");
			auto second = m_context.GetFile("sequential-second.txt");

			auto firstResult = m_context.Run({"write", first});
			auto secondResult = m_context.Run({"write", second});

			firstResult.VerifyEvent(std::format("write: {}", first));
			secondResult.VerifyEvent(std::format("write: {}", second));
			secondResult.VerifyNoEventContaining("sequential-first.txt");
		}

		// [[Fact]]
		void MissingExecutable_FailsOperation() {
			// A program that cannot be started is a failed operation with the reason in
			// its output, the same as a program that starts and fails
			auto executable = m_context.GetFile("does-not-exist");

			auto result = m_context.Run(executable, m_context.GetFile(""), {}, false);

			result.VerifyExitCode(127);
			result.Verify(
				RecordingMonitor::NormalizePath(result.StandardError).find(executable) !=
					std::string::npos,
				"Verify stderr names the executable");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void MissingWorkingDirectory_FailsOperation() {
			auto directory = m_context.GetFile("does-not-exist");

			auto result =
				m_context.Run(m_context.GetTarget(), directory + "/", {"exit", "0"}, false);

			result.VerifyExitCode(127);
			result.Verify(
				RecordingMonitor::NormalizePath(result.StandardError).find(directory) !=
					std::string::npos,
				"Verify stderr names the directory");
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_OneProcess_IsEnded() {
			// What an operation started does not outlive it
			auto result = m_context.Run({"leave-behind", "1"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_OneProcess_IsReported() {
			// Ending a process can cut its work short, the author of the build is told
			auto result = m_context.Run({"leave-behind", "1"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLogContaining("1 process(es) of the operation had not exited");
			result.VerifyLogContaining(std::format("({})", processIds[0]));
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreEnded() {
			auto result = m_context.Run({"leave-behind", "100"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)100, processIds.size(), "Verify the processes were started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void LeftBehind_ManyProcesses_AreReported() {
			auto result = m_context.Run({"leave-behind", "100"});

			result.VerifyExitCode(0);
			result.VerifyLogContaining("100 process(es) of the operation had not exited");
		}

		// [[Fact]]
		void ChildrenThatExitByThemselves_AreNotReported() {
			// Children that had ended before the main process were not left behind. On
			// Linux their last events race with the exit of the main process, so try a
			// number of times.
			for (int i = 0; i < 20; i++) {
				auto result = m_context.Run({"children-exit-early"});

				result.VerifyExitCode(0);
				result.VerifyNoLogContaining("had not exited");
			}

			Platform::VerifyNothingAttached();
		}

		// [[Fact]]
		void MonitorThrows_NextOperationIsClean() {
			// The callback fails while a child of the program is in the middle of a
			// write and its parent waits for it
			auto file = m_context.GetFile("monitor-throws.txt");

			auto outcome = std::string();
			try {
				auto abandoned = m_context.Run(
					m_context.GetTarget(), m_context.GetFile(""), {"spawn", "write", file}, true);
				outcome = "The run ended without an error\n" + abandoned.Describe();
			} catch (const std::runtime_error &error) {
				if (std::string_view(error.what()).find("write rejected") == std::string::npos)
					outcome = std::format("The run ended with another error: {}", error.what());
			}

			if (!outcome.empty())
				Assert::Fail("Verify the error of the callback is passed on. " + outcome);
			Platform::VerifyNothingAttached();

			// The next operation runs, and sees nothing of the last one
			auto next = m_context.GetFile("monitor-throws-next.txt");
			auto result = m_context.Run({"write", next});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", next));
			result.VerifyNoEventContaining("monitor-throws.txt");
			Platform::VerifyNothingAttached();
		}

	private:
		const TestContext &m_context;
	};

	TestState RunProcessTests(const TestContext &context) {
		auto className = "ProcessTests";
		auto testClass = std::make_shared<ProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "ExitCode_Zero", [&]() { testClass->ExitCode_Zero(); });
		state +=
			RunMonitorTest(className, "ExitCode_NonZero", [&]() { testClass->ExitCode_NonZero(); });
		state +=
			RunMonitorTest(className, "Output_Captured", [&]() { testClass->Output_Captured(); });
		state += RunMonitorTest(
			className, "Output_LargerThanPipe", [&]() { testClass->Output_LargerThanPipe(); });
		state += RunMonitorTest(
			className, "Read_ExistingFile", [&]() { testClass->Read_ExistingFile(); });
		state +=
			RunMonitorTest(className, "Read_MissingFile", [&]() { testClass->Read_MissingFile(); });
		state += RunMonitorTest(className, "Read_PathTooLong_IsNotAnError", [&]() {
			testClass->Read_PathTooLong_IsNotAnError();
		});
		state += RunMonitorTest(className, "Write_File", [&]() { testClass->Write_File(); });
		state += RunMonitorTest(className, "Delete_File", [&]() { testClass->Delete_File(); });
		state += RunMonitorTest(className, "ChildProcess_WriteIsReported", [&]() {
			testClass->ChildProcess_WriteIsReported();
		});
		state += RunMonitorTest(className, "ChildProcess_ExitCodeIsOfMainProcess", [&]() {
			testClass->ChildProcess_ExitCodeIsOfMainProcess();
		});
		state += RunMonitorTest(className, "Sequential_NothingCarriesOver", [&]() {
			testClass->Sequential_NothingCarriesOver();
		});
		state += RunMonitorTest(className, "MissingExecutable_FailsOperation", [&]() {
			testClass->MissingExecutable_FailsOperation();
		});
		state += RunMonitorTest(className, "MissingWorkingDirectory_FailsOperation", [&]() {
			testClass->MissingWorkingDirectory_FailsOperation();
		});
		state += RunMonitorTest(className, "LeftBehind_OneProcess_IsEnded", [&]() {
			testClass->LeftBehind_OneProcess_IsEnded();
		});
		state += RunMonitorTest(className, "LeftBehind_OneProcess_IsReported", [&]() {
			testClass->LeftBehind_OneProcess_IsReported();
		});
		state += RunMonitorTest(className, "LeftBehind_ManyProcesses_AreEnded", [&]() {
			testClass->LeftBehind_ManyProcesses_AreEnded();
		});
		state += RunMonitorTest(className, "LeftBehind_ManyProcesses_AreReported", [&]() {
			testClass->LeftBehind_ManyProcesses_AreReported();
		});
		// TEMPORARY: repeat to catch a failure that comes and goes on Windows
		for (int i = 0; i < 40; i++) {
			state += RunMonitorTest(className, "LeftBehind_ManyProcesses_AreReported", [&]() {
				testClass->LeftBehind_ManyProcesses_AreReported();
			});
		}
		state += RunMonitorTest(className, "ChildrenThatExitByThemselves_AreNotReported", [&]() {
			testClass->ChildrenThatExitByThemselves_AreNotReported();
		});
		state += RunMonitorTest(className, "MonitorThrows_NextOperationIsClean", [&]() {
			testClass->MonitorThrows_NextOperationIsClean();
		});
		return state;
	}
}
