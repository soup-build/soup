// <copyright file="process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Behaviour every platform's monitor must have.
	/// </summary>
	class ProcessTests {
	public:
		ProcessTests(const TestContext &context) : m_context(context) {
		}

		// The exit code of the program is the exit code of the operation.
		// [[Fact]]
		void ExitCode_Zero() {
			auto result = m_context.Run({"exit", "0"});

			result.VerifyExitCode(0);
		}

		// A failing program is reported with its own exit code, not a generic failure.
		// [[Fact]]
		void ExitCode_NonZero() {
			auto result = m_context.Run({"exit", "3"});

			result.VerifyExitCode(3);
		}

		// stdout and stderr are captured separately and unchanged.
		// [[Fact]]
		void Output_Captured() {
			auto result = m_context.Run({"print", "to-out", "to-error"});

			result.VerifyExitCode(0);
			Assert::AreEqual(std::string("to-out"), result.StandardOutput, "Verify stdout");
			Assert::AreEqual(std::string("to-error"), result.StandardError, "Verify stderr");
		}

		// 512 KB on each stream, well past the size of a pipe. A monitor that does not
		// drain the pipes while the program runs would hang here.
		// [[Fact]]
		void Output_LargerThanPipe() {
			auto result = m_context.Run({"flood", "512"});

			result.VerifyExitCode(0);
			VerifyEqual(
				(size_t)512 * 1024, result.StandardOutput.size(), "Verify all of stdout is read");
			VerifyEqual(
				(size_t)512 * 1024, result.StandardError.size(), "Verify all of stderr is read");
		}

		// A read of a file that exists is reported as an input.
		// [[Fact]]
		void Read_ExistingFile() {
			m_context.WriteFile("read-existing.txt");
			auto file = m_context.GetFile("read-existing.txt");

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
		}

		// A failed read is still reported: the build depends on the file being absent.
		// [[Fact]]
		void Read_MissingFile() {
			auto file = m_context.GetFile("read-missing.txt");

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", file));
		}

		// A build can depend on a file it only asks about, such as a header probed
		// with stat, so a query counts as a read.
		// [[Fact]]
		void Exists_ExistingFile_IsReported() {
			m_context.WriteFile("exists-existing.txt");
			auto file = m_context.GetFile("exists-existing.txt");

			auto result = m_context.Run({"exists", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
		}

		// A missing file is reported too, the answer can change when it is created.
		// [[Fact]]
		void Exists_MissingFile_IsReported() {
			auto file = m_context.GetFile("exists-missing.txt");

			auto result = m_context.Run({"exists", file});

			result.VerifyExitCode(1);
			result.VerifyEvent(std::format("read: {} missing", file));
		}

		// The open fails inside the program. The monitor must let the program handle it
		// and not fail the operation itself.
		// [[Fact]]
		void Read_PathTooLong_IsNotAnError() {
			auto file = m_context.GetFile(std::string(5000, 'a'));

			auto result = m_context.Run({"read", file});

			result.VerifyExitCode(1);
			Platform::VerifyNothingAttached();
		}

		// A write is reported as an output.
		// [[Fact]]
		void Write_File() {
			auto file = m_context.GetFile("write.txt");

			auto result = m_context.Run({"write", file});

			result.VerifyExitCode(0);
			result.Verify(m_context.Exists("write.txt"), "Verify file is written");
			result.VerifyEvent(std::format("write: {}", file));
		}

		// A delete is reported.
		// [[Fact]]
		void Delete_File() {
			m_context.WriteFile("delete.txt");
			auto file = m_context.GetFile("delete.txt");

			auto result = m_context.Run({"delete", file});

			result.VerifyExitCode(0);
			result.Verify(!m_context.Exists("delete.txt"), "Verify file is deleted");
			result.VerifyEvent(std::format("delete: {}", file));
		}

		// Child processes are monitored too.
		// [[Fact]]
		void ChildProcess_WriteIsReported() {
			auto file = m_context.GetFile("child-write.txt");

			auto result = m_context.Run({"spawn", "write", file});

			result.VerifyExitCode(0);
			result.Verify(m_context.Exists("child-write.txt"), "Verify file is written");
			result.VerifyEvent(std::format("write: {}", file));
		}

		// The exit code comes from the main process, whatever its children return.
		// [[Fact]]
		void ChildProcess_ExitCodeIsOfMainProcess() {
			auto result = m_context.Run({"spawn", "exit", "5"});

			result.VerifyExitCode(5);
		}

		// Each operation reports only its own accesses.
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

		// A program that cannot start fails the operation with exit code 127 and the
		// reason in stderr, like a shell. It must not throw and abort the build.
		// [[Fact]]
		void MissingExecutable_FailsOperation() {
			auto executable = m_context.GetFile("does-not-exist");

			auto result = m_context.Run(executable, m_context.GetFile(""), {}, false);

			result.VerifyExitCode(127);
			result.Verify(
				result.StandardError.find(executable) != std::string::npos,
				"Verify stderr names the executable");
			Platform::VerifyNothingAttached();
		}

		// Same as a missing executable: exit code 127 and the reason in stderr.
		// [[Fact]]
		void MissingWorkingDirectory_FailsOperation() {
			auto directory = m_context.GetFile("does-not-exist");

			auto result =
				m_context.Run(m_context.GetTarget(), directory + "/", {"exit", "0"}, false);

			result.VerifyExitCode(127);
			result.Verify(
				result.StandardError.find(directory) != std::string::npos,
				"Verify stderr names the directory");
			Platform::VerifyNothingAttached();
		}

		// A process still running when the main process exits is killed. Otherwise it
		// could keep writing files after the operation was recorded.
		// [[Fact]]
		void LeftBehind_OneProcess_IsEnded() {
			auto result = m_context.Run({"leave-behind", "1"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// The caller decides what a left behind process means, so it gets the process and
		// the monitor logs nothing about it.
		// [[Fact]]
		void LeftBehind_OneProcess_IsReported() {
			auto result = m_context.Run({"leave-behind", "1"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLeftBehind(processIds, m_context.GetTargetName());
			result.VerifyNoLogContaining("WARN:");
		}

		// The name is of the program that was left behind, not of the one that started it,
		// and it is complete: Linux keeps only 15 characters of it as the process name.
		// [[Fact]]
		void LeftBehind_OtherProgram_IsNamed() {
			auto name = std::string("helper-with-a-long-name.exe");
			auto result = m_context.Run({"leave-behind-program", m_context.CopyTarget(name)});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLeftBehind(processIds, name);
			TestContext::VerifyNotRunning(processIds);
		}

		// A process that starts others while it is being ended. The starter writes down
		// every process it started and each of those leaves a file when it runs, so one
		// that the monitor missed is noticed. Which ones show up late depends on timing.
		// [[Fact]]
		void LeftBehind_StillStartingProcesses_AreEndedAndReported() {
			for (int i = 0; i < 5; i++) {
				auto name = std::format("started-{}.txt", i);
				auto result =
					m_context.Run({"leave-behind-starter", "200", m_context.GetFile(name)});

				result.VerifyExitCode(0);
				auto expected = TestContext::ParseProcessIds(result.StandardOutput);
				VerifyEqual((size_t)1, expected.size(), "Verify the starter was started");
				auto startedIds = TestContext::ParseProcessIds(m_context.ReadFile(name));
				result.Verify(!startedIds.empty(), "Verify the starter has started processes");
				TestContext::VerifyNotRunning(expected);
				TestContext::VerifyNotRunning(startedIds);

				auto isReported = [&](long long processId) {
					return std::ranges::any_of(
						result.LeftBehind, [&](auto &process) { return process.Id == processId; });
				};

				// Windows lets the starter believe that it started a process that the
				// closed job has refused. Such a process has not run and is not reported.
				// Every one from there on is refused, so none is missing in between.
				auto isClosed = false;
				for (auto processId : startedIds) {
#if defined(_WIN32)
					isClosed = isClosed || !isReported(processId);
#endif
					auto hasRun = m_context.Exists(std::format("{}-ran-{}", name, processId));
					if (isClosed && !hasRun) {
						result.Verify(
							!isReported(processId),
							std::format("Verify {} is reported like the ones after it", processId));
					} else {
						expected.push_back(processId);
					}
				}

				// The starter can be ended between the start of a process and the write of
				// its id, for the last one only
				auto notRecorded = std::vector<long long>();
				for (auto &process : result.LeftBehind) {
					if (std::ranges::find(expected, process.Id) == expected.end())
						notRecorded.push_back(process.Id);
				}
				result.Verify(notRecorded.size() <= 1, "Verify the processes are recorded");
				TestContext::VerifyNotRunning(notRecorded);
				expected.insert(expected.end(), notRecorded.begin(), notRecorded.end());

				result.VerifyLeftBehind(expected, m_context.GetTargetName());
				Platform::VerifyNothingAttached();
			}
		}

		// A process left behind by a child that has itself exited is found too.
		// [[Fact]]
		void LeftBehind_Grandchild_IsEndedAndReported() {
			auto result = m_context.Run({"spawn", "leave-behind", "1"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			TestContext::VerifyNotRunning(processIds);
			result.VerifyLeftBehind(processIds, m_context.GetTargetName());
			Platform::VerifyNothingAttached();
		}

		// As above with 100 processes, to catch limits on how many can be tracked.
		// [[Fact]]
		void LeftBehind_ManyProcesses_AreEnded() {
			auto result = m_context.Run({"leave-behind", "100"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)100, processIds.size(), "Verify the processes were started");
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// Every process is in the list, none missed and none twice.
		// [[Fact]]
		void LeftBehind_ManyProcesses_AreReported() {
			auto result = m_context.Run({"leave-behind", "100"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)100, processIds.size(), "Verify the processes were started");
			result.VerifyLeftBehind(processIds, m_context.GetTargetName());
		}

		// Children that already exited were not left behind and must not be
		// reported. Their exit races with the main process, so repeat to catch it.
		// [[Fact]]
		void ChildrenThatExitByThemselves_AreNotReported() {
			for (int i = 0; i < 20; i++) {
				auto result = m_context.Run({"children-exit-early"});

				result.VerifyExitCode(0);
				result.VerifyLeftBehind({}, std::nullopt);
			}

			Platform::VerifyNothingAttached();
		}

		// An error from the monitor callback reaches the caller, and the failed
		// operation leaves nothing behind that could affect the next one.
		// [[Fact]]
		void MonitorThrows_NextOperationIsClean() {
			// Fail in the middle of a child's write, while its parent waits for it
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
		state += RunMonitorTest(className, "Exists_ExistingFile_IsReported", [&]() {
			testClass->Exists_ExistingFile_IsReported();
		});
		state += RunMonitorTest(className, "Exists_MissingFile_IsReported", [&]() {
			testClass->Exists_MissingFile_IsReported();
		});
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
		state += RunMonitorTest(className, "LeftBehind_OtherProgram_IsNamed", [&]() {
			testClass->LeftBehind_OtherProgram_IsNamed();
		});
		state += RunMonitorTest(
			className, "LeftBehind_StillStartingProcesses_AreEndedAndReported", [&]() {
				testClass->LeftBehind_StillStartingProcesses_AreEndedAndReported();
			});
		state += RunMonitorTest(className, "LeftBehind_Grandchild_IsEndedAndReported", [&]() {
			testClass->LeftBehind_Grandchild_IsEndedAndReported();
		});
		state += RunMonitorTest(className, "LeftBehind_ManyProcesses_AreEnded", [&]() {
			testClass->LeftBehind_ManyProcesses_AreEnded();
		});
		state += RunMonitorTest(className, "LeftBehind_ManyProcesses_AreReported", [&]() {
			testClass->LeftBehind_ManyProcesses_AreReported();
		});
		state += RunMonitorTest(className, "ChildrenThatExitByThemselves_AreNotReported", [&]() {
			testClass->ChildrenThatExitByThemselves_AreNotReported();
		});
		state += RunMonitorTest(className, "MonitorThrows_NextOperationIsClean", [&]() {
			testClass->MonitorThrows_NextOperationIsClean();
		});
		return state;
	}
}
