// <copyright file="hidden-console.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

namespace Monitor::Windows {
	/// <summary>
	/// Gives this process a console without a window for as long as the object exists, when
	/// it has none. Does nothing when there is a console.
	///
	/// Windows starts a console host (conhost.exe) for every console program whose parent has
	/// no console. That host belongs to the operation and is still running when the program
	/// exits. A program that inherits a console does not get one of its own.
	/// </summary>
	export class HiddenConsole {
	private:
		bool m_isAttached = false;

	public:
		HiddenConsole() {
			if (HasConsole())
				return;

			try {
				Attach();
				m_isAttached = true;
			} catch (const std::exception &error) {
				// The build can run without it. The console hosts of the operations are then
				// treated like any other process that is left behind.
				Log::Warning(
					"Failed to create a hidden console: {}. Any operation can now leave "
					"conhost.exe "
					"running and fail for it.",
					error.what());
			}
		}

		~HiddenConsole() {
			if (m_isAttached) {
				auto standardHandles = StandardHandles();
				FreeConsole();
			}
		}

		HiddenConsole(const HiddenConsole &) = delete;
		HiddenConsole &operator=(const HiddenConsole &) = delete;

		static bool HasConsole() {
			// Fails without a console. A console always has this process in the list.
			DWORD processId;
			return GetConsoleProcessList(&processId, 1) != 0;
		}

	private:
		/// <summary>
		/// Windows replaces the standard handles when a process gets or leaves a console. The
		/// ones this process was started with have to stay.
		/// </summary>
		struct StandardHandles {
			static constexpr std::array<DWORD, 3> Ids = {
				STD_INPUT_HANDLE,
				STD_OUTPUT_HANDLE,
				STD_ERROR_HANDLE,
			};
			std::array<HANDLE, 3> Values;

			StandardHandles() {
				for (size_t i = 0; i < Ids.size(); i++)
					Values[i] = GetStdHandle(Ids[i]);
			}

			~StandardHandles() {
				for (size_t i = 0; i < Ids.size(); i++)
					SetStdHandle(Ids[i], Values[i]);
			}
		};

		/// <summary>
		/// AllocConsole shows a window and only recent versions of Windows have a way to turn
		/// that off. A child process can be started with a hidden console on all of them, so
		/// start one, join its console and end it. The console stays until the last process
		/// that uses it is gone.
		/// </summary>
		static void Attach() {
			char systemDirectory[MAX_PATH];
			auto length = GetSystemDirectoryA(systemDirectory, MAX_PATH);
			if (length == 0 || length >= MAX_PATH)
				throw std::runtime_error(
					std::format("GetSystemDirectory failed: {}", GetLastError()));

			// It waits for input from a pipe that never has any
			SECURITY_ATTRIBUTES securityAttributes = {};
			securityAttributes.nLength = sizeof(SECURITY_ATTRIBUTES);
			securityAttributes.bInheritHandle = true;
			HANDLE inputRead;
			HANDLE inputWrite;
			if (!CreatePipe(&inputRead, &inputWrite, &securityAttributes, 0))
				throw std::runtime_error(std::format("CreatePipe failed: {}", GetLastError()));
			auto inputReadHandle = Opal::System::SmartHandle(inputRead);
			auto inputWriteHandle = Opal::System::SmartHandle(inputWrite);
			if (!SetHandleInformation(inputWrite, HANDLE_FLAG_INHERIT, 0))
				throw std::runtime_error(
					std::format("SetHandleInformation failed: {}", GetLastError()));

			auto output = CreateFileA(
				"NUL",
				GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				&securityAttributes,
				OPEN_EXISTING,
				0,
				nullptr);
			if (output == INVALID_HANDLE_VALUE)
				throw std::runtime_error(std::format("Open NUL failed: {}", GetLastError()));
			auto outputHandle = Opal::System::SmartHandle(output);

			STARTUPINFOA startupInfo = {};
			startupInfo.cb = sizeof(startupInfo);
			startupInfo.dwFlags = STARTF_USESTDHANDLES;
			startupInfo.hStdInput = inputRead;
			startupInfo.hStdOutput = output;
			startupInfo.hStdError = output;

			auto executable = std::string(systemDirectory, length) + "\\cmd.exe";
			auto commandLine = std::format("\"{}\" /d /q", executable);
			PROCESS_INFORMATION processInfo = {};
			if (!CreateProcessA(
					executable.c_str(),
					commandLine.data(),
					nullptr,
					nullptr,
					true,
					CREATE_NO_WINDOW,
					nullptr,
					systemDirectory,
					&startupInfo,
					&processInfo)) {
				throw std::runtime_error(std::format("CreateProcess failed: {}", GetLastError()));
			}

			auto processHandle = Opal::System::SmartHandle(processInfo.hProcess);
			auto threadHandle = Opal::System::SmartHandle(processInfo.hThread);

			// The console is not there until the new process has started
			auto standardHandles = StandardHandles();
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
			DWORD error = ERROR_SUCCESS;
			while (!AttachConsole(processInfo.dwProcessId)) {
				error = GetLastError();
				if (std::chrono::steady_clock::now() > deadline ||
					WaitForSingleObject(processInfo.hProcess, 5) != WAIT_TIMEOUT) {
					break;
				}
			}

			auto isAttached = HasConsole();
			TerminateProcess(processInfo.hProcess, 0);
			WaitForSingleObject(processInfo.hProcess, INFINITE);
			if (!isAttached)
				throw std::runtime_error(std::format("AttachConsole failed: {}", error));
		}
	};
}
