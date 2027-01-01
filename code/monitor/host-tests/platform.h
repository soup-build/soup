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
			// One for each architecture of the programs that are run
			for (auto client : {GetClient(), GetClient().replace_filename("monitor-client.32.dll")}) {
				if (!std::filesystem::exists(client))
					return client.string();
			}
#endif
			return std::string();
		}

#if defined(_WIN32)
		/// <summary>
		/// The dll that the monitor injects, it loads it from the folder of the executable
		/// </summary>
		static std::filesystem::path GetClient() {
			char path[MAX_PATH];
			auto length = GetModuleFileNameA(nullptr, path, MAX_PATH);
			return std::filesystem::path(std::string(path, length)).parent_path() /
				   "monitor-client.64.dll";
		}
#endif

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
		/// What is reported for a read of a path that is too long to open. Linux has no
		/// file with such a path, so its monitor leaves it out. The Windows monitor
		/// reports it like any other open that failed.
		/// </summary>
		static std::vector<std::string> GetPathTooLongEvents(
			[[maybe_unused]] const std::string &path) {
			auto result = std::vector<std::string>();
#if defined(_WIN32)
			result.push_back(std::format("read: {} missing", path));
#endif
			return result;
		}

		/// <summary>
		/// What is reported when the test program leaves a process behind. On Windows the
		/// parent starts it with calls of its own, which look for the program and for the
		/// working directory. On Linux it only forks.
		/// </summary>
		static std::vector<std::string> GetLeaveBehindEvents(
			[[maybe_unused]] const std::string &program) {
			auto result = std::vector<std::string>();
#if defined(_WIN32)
			char directory[MAX_PATH];
			auto length = GetSystemDirectoryA(directory, MAX_PATH);
			Assert::IsTrue(length > 0 && length < MAX_PATH, "Verify system directory is found");
			auto workingDirectory = std::filesystem::path(directory).generic_string();
			result.push_back(std::format("read: {} exists", program));
			result.push_back(std::format("read: {}/ exists", workingDirectory));
#endif
			return result;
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
