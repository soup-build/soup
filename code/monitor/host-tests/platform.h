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
