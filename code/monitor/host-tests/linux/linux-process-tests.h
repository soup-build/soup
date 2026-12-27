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

		// A link that can be read is recorded under its own name.
		// [[Fact]]
		void ReadLink_SymbolicLink_IsReported() {
			m_context.WriteFile("readlink-target.txt");
			std::filesystem::create_symlink(
				m_context.GetRoot() / "readlink-target.txt", m_context.GetRoot() / "readlink-link");
			auto link = m_context.GetFile("readlink-link");

			auto result = m_context.Run({"readlink", link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", link));
		}

		// Asking about a directory does not depend on what is in it, the trailing
		// separator records that only its existence matters.
		// Linux only: the Windows monitor does not tell a directory from a file here.
		// [[Fact]]
		void Exists_Directory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "exists-directory");
			auto directory = m_context.GetFile("exists-directory");

			auto result = m_context.Run({"exists", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
		}

		// A file the operation wrote is an output, asking about it afterwards must
		// not make it an input as well.
		// Linux only: the Windows monitor reports the query as a read.
		// [[Fact]]
		void Exists_OwnOutput_IsNotAnInput() {
			auto file = m_context.GetFile("exists-own-output.txt");

			auto result = m_context.Run({"write-exists", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", file));
			result.VerifyNoEventContaining(std::format("read: {}", file));
		}

		// A second name the operation gave a file is its output too.
		// Linux only: uses link.
		// [[Fact]]
		void Exists_OwnHardLink_IsNotAnInput() {
			m_context.WriteFile("exists-link-source.txt");
			auto source = m_context.GetFile("exists-link-source.txt");
			auto link = m_context.GetFile("exists-link-name.txt");

			auto result = m_context.Run({"link-exists", source, link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", link));
			result.VerifyNoEventContaining(std::format("read: {}", link));
			result.VerifyEvent(std::format("read: {} exists", source));
		}

		// The same for a symbolic link the operation made.
		// [[Fact]]
		void Exists_OwnSymbolicLink_IsNotAnInput() {
			m_context.WriteFile("exists-symlink-target.txt");
			auto target = m_context.GetFile("exists-symlink-target.txt");
			auto link = m_context.GetFile("exists-symlink-name");

			auto result = m_context.Run({"symlink-exists", target, link});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("write: {}", link));
			result.VerifyNoEventContaining(std::format("read: {}", link));
		}

		// A file that was there before the operation wrote it is an output, what the
		// operation was told about the old file is dropped again.
		// [[Fact]]
		void Exists_ThenWrite_IsAnOutput() {
			m_context.WriteFile("exists-then-write.txt");
			auto file = m_context.GetFile("exists-then-write.txt");

			auto result = m_context.Run({"exists-write", file});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {} exists", file));
			result.VerifyEvent(std::format("delete: {}", file));
			result.VerifyEvent(std::format("write: {}", file));
		}

		// What a call that succeeded asked about is an input. When it cannot be told
		// the operation fails, a silent gap would be a build that is not run again.
		// [[Fact]]
		void Exists_UnreadablePath_FailsOperation() {
			m_context.WriteFile("exists-unreadable.txt");
			auto file = m_context.GetFile("exists-unreadable.txt");

			auto outcome = std::string("The run ended without an error");
			try {
				m_context.Run({"non-dumpable-exists", file});
			} catch (const std::runtime_error &error) {
				outcome = error.what();
			}

			Assert::AreEqual(
				std::string("Failed to read the path of a system call that succeeded"),
				outcome,
				"Verify the operation failed");
			Platform::VerifyNothingAttached();
		}

		// Every call that asks about a path is decoded on its own, and the C library
		// only uses some of them.
		// [[Fact]]
		void SystemCall_File_IsReported() {
			m_context.WriteFile("syscall-file.txt");
			auto file = m_context.GetFile("syscall-file.txt");

			for (auto call : {"stat", "lstat", "newfstatat", "statx", "faccessat", "faccessat2"}) {
				auto result = m_context.Run({"syscall", call, file});

				result.VerifyExitCode(0);
				result.VerifyEvent(std::format("read: {} exists", file));
			}
		}

		// stat reads the kind of path from its result, access has to look it up.
		// [[Fact]]
		void SystemCall_Directory_IsReportedAsDirectory() {
			std::filesystem::create_directory(m_context.GetRoot() / "syscall-directory");
			auto directory = m_context.GetFile("syscall-directory");

			for (auto call : {"stat", "statx", "faccessat", "faccessat2"}) {
				auto result = m_context.Run({"syscall", call, directory});

				result.VerifyExitCode(0);
				result.VerifyEvent(std::format("read: {}/ exists", directory));
			}

			auto result = m_context.Run({"access", directory});

			result.VerifyExitCode(0);
			result.VerifyEvent(std::format("read: {}/ exists", directory));
		}

		// [[Fact]]
		void SystemCall_LinkCalls_AreReported() {
			m_context.WriteFile("syscall-link-source.txt");
			auto source = m_context.GetFile("syscall-link-source.txt");
			auto hardLink = m_context.GetFile("syscall-hard-link.txt");
			auto symbolicLink = m_context.GetFile("syscall-symbolic-link");

			auto linkResult = m_context.Run({"syscall", "linkat", source, hardLink});
			auto symlinkResult = m_context.Run({"syscall", "symlinkat", source, symbolicLink});
			auto readResult = m_context.Run({"syscall", "readlinkat", symbolicLink});

			linkResult.VerifyExitCode(0);
			linkResult.VerifyEvent(std::format("write: {}", hardLink));
			linkResult.VerifyEvent(std::format("read: {} exists", source));
			symlinkResult.VerifyExitCode(0);
			symlinkResult.VerifyEvent(std::format("write: {}", symbolicLink));
			readResult.VerifyExitCode(0);
			readResult.VerifyEvent(std::format("read: {} exists", symbolicLink));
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
			result.VerifyLeftBehind(processIds, m_context.GetTargetName());
			Platform::VerifyNothingAttached();
		}

		// The link to the executable is marked when the file is gone. The mark is not a
		// part of the name.
		// Linux only: Windows does not delete the file of a running program.
		// [[Fact]]
		void LeftBehind_DeletedProgram_IsNamed() {
			auto name = std::string("deleted-helper");
			auto result =
				m_context.Run({"leave-behind-deleted-program", m_context.CopyTarget(name)});

			result.VerifyExitCode(0);
			result.Verify(!m_context.Exists(name), "Verify the program is deleted");
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLeftBehind(processIds, name);
		}

		// A file name that looks like the mark of a deleted file is still the name.
		// [[Fact]]
		void LeftBehind_NameEndsLikeDeletedProgram_IsNamed() {
			auto name = std::string("helper (deleted)");
			auto result = m_context.Run({"leave-behind-program", m_context.CopyTarget(name)});

			result.VerifyExitCode(0);
			result.VerifyLeftBehind(TestContext::ParseProcessIds(result.StandardOutput), name);
		}

		// The main thread has no executable any more when it ended before the others. The
		// process is found and named by the thread that still runs.
		// [[Fact]]
		void LeftBehind_WithoutMainThread_IsEndedAndReported() {
			auto result = m_context.Run({"leave-behind-without-main-thread"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLeftBehind(processIds, m_context.GetTargetName());
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// A non-dumpable process does not let the monitor see its executable. It must be
		// in the list without a name and not go missing. Root can see it anyway.
		// [[Fact]]
		void LeftBehind_NonDumpable_IsReportedAsUnidentified() {
			auto result = m_context.Run({"leave-behind-non-dumpable"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			auto name = geteuid() == 0 ? std::optional<std::string>(m_context.GetTargetName())
									   : std::nullopt;
			result.VerifyLeftBehind(processIds, name);
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// The main process ends while its child still runs the program of its parent. The
		// child is named after the program it starts, that is what an approval is for.
		// Linux only: Windows has no fork.
		// [[Fact]]
		void LeftBehind_NotStartedYet_IsNamedAfterItsProgram() {
			auto name = std::string("starting-helper");
			auto program = m_context.CopyTarget(name);
			for (auto delay : {"50", "0", "0", "0", "0", "0", "0", "0", "0", "0"}) {
				auto result = m_context.Run({"leave-behind-starting", program, delay});

				result.VerifyExitCode(0);
				auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
				VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
				result.VerifyLeftBehind(processIds, name);
				TestContext::VerifyNotRunning(processIds);
				Platform::VerifyNothingAttached();
			}
		}

		// A copy that never starts a program cannot be told from one that is about to. It
		// is reported without a name, the one of its parent could be wrong.
		// [[Fact]]
		void LeftBehind_Fork_IsReportedAsUnidentified() {
			auto result = m_context.Run({"leave-behind-fork"});

			result.VerifyExitCode(0);
			auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
			VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
			result.VerifyLeftBehind(processIds, std::nullopt);
			TestContext::VerifyNotRunning(processIds);
			Platform::VerifyNothingAttached();
		}

		// A child the operation ended itself was not left behind, even when it is not gone
		// yet when the main process exits. Which one is first depends on timing, so repeat.
		// [[Fact]]
		void ChildrenKilledByTheOperation_AreNotReported() {
			for (auto signal : {SIGTERM, SIGKILL}) {
				for (int i = 0; i < 100; i++) {
					auto result =
						m_context.Run({"kill-child", "wait-forever", std::to_string(signal)});

					result.VerifyExitCode(0);
					result.VerifyLeftBehind({}, std::nullopt);
				}

				for (int i = 0; i < 50; i++) {
					auto result =
						m_context.Run({"kill-starting-child", std::to_string(signal), "none"});

					result.VerifyExitCode(0);
					result.VerifyLeftBehind({}, std::nullopt);
				}
			}

			Platform::VerifyNothingAttached();
		}

		// One thread has taken the signal while another one still runs. Which of the two the
		// monitor sees first depends on timing, so repeat.
		// [[Fact]]
		void ChildWithBusyThreadKilled_IsNotReported() {
			for (int i = 0; i < 50; i++) {
				auto result =
					m_context.Run({"kill-child", "wait-busy-thread", std::to_string(SIGTERM)});

				result.VerifyExitCode(0);
				result.VerifyLeftBehind({}, std::nullopt);
			}

			Platform::VerifyNothingAttached();
		}

		// The C library blocks every signal while it starts a thread. The signal ends the
		// process a moment later. With real threads it takes many runs to hit that moment.
		// [[Fact]]
		void ChildStartingThreadsKilled_IsNotReported() {
			for (int i = 0; i < 105; i++) {
				auto mode = i < 5 ? "wait-all-blocked-briefly" : "wait-starting-threads";
				auto result = m_context.Run({"kill-child", mode, std::to_string(SIGTERM)});

				result.VerifyExitCode(0);
				result.VerifyLeftBehind({}, std::nullopt);
			}

			Platform::VerifyNothingAttached();
		}

		// The main thread blocks the signal, but another thread is about to take it.
		// [[Fact]]
		void ChildKilledThroughAnotherThread_IsNotReported() {
			for (int i = 0; i < 5; i++) {
				auto result = m_context.Run(
					{"kill-child", "wait-sigterm-blocked-one-thread", std::to_string(SIGTERM)});

				result.VerifyExitCode(0);
				result.VerifyLeftBehind({}, std::nullopt);
				Platform::VerifyNothingAttached();
			}
		}

		// Before it starts its program a child has the signal handlers of its parent. A
		// shell ends in its handler then, which is not the same as staying around.
		// [[Fact]]
		void ChildrenKilledBeforeTheyStart_WithHandler_AreNotReported() {
			for (int i = 0; i < 5; i++) {
				auto result =
					m_context.Run({"kill-starting-child", std::to_string(SIGTERM), "ends"});

				result.VerifyExitCode(0);
				result.VerifyLeftBehind({}, std::nullopt);
				Platform::VerifyNothingAttached();
			}
		}

		// The same when the child gets over the signal and starts its program after all.
		// [[Fact]]
		void LeftBehind_StartsAfterSigterm_IsEndedAndReported() {
			for (int i = 0; i < 5; i++) {
				auto result =
					m_context.Run({"kill-starting-child", std::to_string(SIGTERM), "returns"});

				result.VerifyExitCode(0);
				auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
				VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
				result.VerifyLeftBehind(processIds, m_context.GetTargetName());
				TestContext::VerifyNotRunning(processIds);
				Platform::VerifyNothingAttached();
			}
		}

		// A child that does not end on SIGTERM is still running and has to be reported, also
		// when it ends by itself a moment later.
		// [[Fact]]
		void LeftBehind_SurvivesSigterm_IsEndedAndReported() {
			for (auto mode : {"wait-sigterm-ignored",
							  "wait-sigterm-caught",
							  "wait-sigterm-blocked",
							  "wait-sigterm-blocked-ends",
							  "wait-all-blocked"}) {
				for (int i = 0; i < 5; i++) {
					auto result = m_context.Run({"kill-child", mode, std::to_string(SIGTERM)});

					result.VerifyExitCode(0);
					auto processIds = TestContext::ParseProcessIds(result.StandardOutput);
					VerifyEqual((size_t)1, processIds.size(), "Verify one process was started");
					result.VerifyLeftBehind(processIds, m_context.GetTargetName());
					TestContext::VerifyNotRunning(processIds);
					Platform::VerifyNothingAttached();
				}
			}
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
		state += RunMonitorTest(className, "ReadLink_SymbolicLink_IsReported", [&]() {
			testClass->ReadLink_SymbolicLink_IsReported();
		});
		state += RunMonitorTest(className, "Exists_Directory_IsReportedAsDirectory", [&]() {
			testClass->Exists_Directory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "Exists_OwnOutput_IsNotAnInput", [&]() {
			testClass->Exists_OwnOutput_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_OwnHardLink_IsNotAnInput", [&]() {
			testClass->Exists_OwnHardLink_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_OwnSymbolicLink_IsNotAnInput", [&]() {
			testClass->Exists_OwnSymbolicLink_IsNotAnInput();
		});
		state += RunMonitorTest(className, "Exists_ThenWrite_IsAnOutput", [&]() {
			testClass->Exists_ThenWrite_IsAnOutput();
		});
		state += RunMonitorTest(className, "Exists_UnreadablePath_FailsOperation", [&]() {
			testClass->Exists_UnreadablePath_FailsOperation();
		});
		state += RunMonitorTest(className, "SystemCall_File_IsReported", [&]() {
			testClass->SystemCall_File_IsReported();
		});
		state += RunMonitorTest(className, "SystemCall_Directory_IsReportedAsDirectory", [&]() {
			testClass->SystemCall_Directory_IsReportedAsDirectory();
		});
		state += RunMonitorTest(className, "SystemCall_LinkCalls_AreReported", [&]() {
			testClass->SystemCall_LinkCalls_AreReported();
		});
		state += RunMonitorTest(className, "LeftBehind_ExecFromThread_IsEndedAndReported", [&]() {
			testClass->LeftBehind_ExecFromThread_IsEndedAndReported();
		});
		state += RunMonitorTest(className, "LeftBehind_DeletedProgram_IsNamed", [&]() {
			testClass->LeftBehind_DeletedProgram_IsNamed();
		});
		state += RunMonitorTest(className, "LeftBehind_NameEndsLikeDeletedProgram_IsNamed", [&]() {
			testClass->LeftBehind_NameEndsLikeDeletedProgram_IsNamed();
		});
		state +=
			RunMonitorTest(className, "LeftBehind_WithoutMainThread_IsEndedAndReported", [&]() {
				testClass->LeftBehind_WithoutMainThread_IsEndedAndReported();
			});
		state +=
			RunMonitorTest(className, "LeftBehind_NonDumpable_IsReportedAsUnidentified", [&]() {
				testClass->LeftBehind_NonDumpable_IsReportedAsUnidentified();
			});
		state +=
			RunMonitorTest(className, "LeftBehind_NotStartedYet_IsNamedAfterItsProgram", [&]() {
				testClass->LeftBehind_NotStartedYet_IsNamedAfterItsProgram();
			});
		state += RunMonitorTest(className, "LeftBehind_Fork_IsReportedAsUnidentified", [&]() {
			testClass->LeftBehind_Fork_IsReportedAsUnidentified();
		});
		state += RunMonitorTest(className, "ChildrenKilledByTheOperation_AreNotReported", [&]() {
			testClass->ChildrenKilledByTheOperation_AreNotReported();
		});
		state += RunMonitorTest(className, "ChildWithBusyThreadKilled_IsNotReported", [&]() {
			testClass->ChildWithBusyThreadKilled_IsNotReported();
		});
		state += RunMonitorTest(className, "ChildStartingThreadsKilled_IsNotReported", [&]() {
			testClass->ChildStartingThreadsKilled_IsNotReported();
		});
		state += RunMonitorTest(className, "ChildKilledThroughAnotherThread_IsNotReported", [&]() {
			testClass->ChildKilledThroughAnotherThread_IsNotReported();
		});
		state += RunMonitorTest(className, "LeftBehind_SurvivesSigterm_IsEndedAndReported", [&]() {
			testClass->LeftBehind_SurvivesSigterm_IsEndedAndReported();
		});
		state += RunMonitorTest(
			className, "ChildrenKilledBeforeTheyStart_WithHandler_AreNotReported", [&]() {
				testClass->ChildrenKilledBeforeTheyStart_WithHandler_AreNotReported();
			});
		state +=
			RunMonitorTest(className, "LeftBehind_StartsAfterSigterm_IsEndedAndReported", [&]() {
				testClass->LeftBehind_StartsAfterSigterm_IsEndedAndReported();
			});
		return state;
	}
}
