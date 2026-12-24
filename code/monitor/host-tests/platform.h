// <copyright file="platform.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

namespace Monitor::Tests {
	/// <summary>
	/// The few things the tests have to ask the operating system. Everything else in
	/// the shared tests is the same on every platform.
	/// </summary>
	class Platform {
	public:
		/// <summary>
		/// The tests the monitor of this platform does not pass yet, with the reason.
		/// The name is "Class::Test". Take a test out of this list in the change that
		/// fixes the monitor. Returns nothing for a test that runs.
		/// </summary>
		static std::string_view GetDisabledReason(std::string_view testName) {
#if defined(_WIN32)
			const std::string_view LeftBehind =
				"the Windows monitor does not end or report processes that are left behind";
			if (testName == "ProcessTests::LeftBehind_OneProcess_IsEnded" ||
				testName == "ProcessTests::LeftBehind_OneProcess_IsReported" ||
				testName == "ProcessTests::LeftBehind_ManyProcesses_AreEnded" ||
				testName == "ProcessTests::LeftBehind_ManyProcesses_AreReported")
				return LeftBehind;

			// It would pass, without a check of anything but the exit code
			if (testName == "ProcessTests::ChildrenThatExitByThemselves_AreNotReported")
				return LeftBehind;
			if (testName == "ProcessTests::MonitorThrows_NextOperationIsClean")
				return "the Windows monitor drops an error of the callback";
			if (testName == "ProcessTests::Read_PathTooLong_IsNotAnError")
				return "the Windows client ends the program when a path does not fit in a message";
#else
			(void)testName;
#endif
			return std::string_view();
		}

		static long long GetOwnProcessId() {
#if defined(__linux__)
			return (long long)getpid();
#elif defined(_WIN32)
			return (long long)::GetCurrentProcessId();
#endif
		}

		/// <summary>
		/// A program that ends on an error must end, not wait for someone to close a
		/// dialog. On a build machine nobody does, and the build waits for its time
		/// limit.
		/// </summary>
		static void DisableErrorDialogs() {
#if defined(_WIN32)
			SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
			_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#if defined(_DEBUG)
			_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
			_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
			_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
			_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
#endif
		}

		/// <summary>
		/// What the monitor of this platform needs next to the test executable.
		/// Returns the path of a file that is missing, or nothing.
		/// </summary>
		static std::string FindMissingRequirement() {
#if defined(_WIN32)
			// The monitor loads the dll it injects from the folder of the executable
			char path[MAX_PATH];
			auto length = GetModuleFileNameA(nullptr, path, MAX_PATH);
			auto client = std::filesystem::path(std::string(path, length)).parent_path() /
						  "monitor-client.64.dll";
			if (!std::filesystem::exists(client))
				return client.string();
#endif
			return std::string();
		}

		/// <summary>
		/// A process is running: it exists and has not ended
		/// </summary>
		static bool IsProcessRunning(long long processId) {
#if defined(__linux__)
			auto file = std::ifstream(std::format("/proc/{}/stat", processId));
			auto content = std::string();
			if (!file.is_open() || !std::getline(file, content))
				return false;

			// pid (name) state ... A zombie has ended and only waits for its parent
			auto end = content.rfind(')');
			if (end == std::string::npos || end + 2 >= content.size())
				return false;
			auto state = content[end + 2];
			return state != 'Z' && state != 'X';
#elif defined(_WIN32)
			auto process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)processId);
			if (process == nullptr)
				return false;
			DWORD exitCode = 0;
			bool isRunning = GetExitCodeProcess(process, &exitCode) && exitCode == STILL_ACTIVE;
			CloseHandle(process);
			return isRunning;
#endif
		}

		/// <summary>
		/// Fail when the monitor still holds on to a process of an operation that is
		/// over.
		/// </summary>
		static void VerifyNothingAttached() {
#if defined(__linux__)
			// Every traced task is a child of this thread for wait, whoever started it.
			// When wait has nothing left, nothing is traced any more.
			int status;
			auto result = waitpid(-1, &status, __WALL | WNOHANG);
			if (result != -1 || errno != ECHILD)
				Assert::Fail(std::format("A task is still attached to the test: {}", result));
#endif
		}
	};
}
