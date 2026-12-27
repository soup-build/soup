// <copyright file="windows-process-tests.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../test-context.h"

namespace Monitor::Tests {
	/// <summary>
	/// Cases that only exist on Windows.
	/// </summary>
	class WindowsProcessTests {
	public:
		WindowsProcessTests(const TestContext &context)
			: m_context(context) {
		}

		// A path of about 2500 characters does not fit in one monitor message, wide
		// or narrow, so the client sends it in parts. The access must still be
		// reported, with the whole path.
		// Windows only: the Linux monitor reads at most 1024 bytes of a path.
		// [[Fact]]
		void Read_LongPath_IsReported() {
			auto directory = m_context.GetRoot() / "long-path";
			auto file = directory;
			for (int i = 0; i < 12; i++)
				file /= std::string(200, 'd');
			file /= "long.txt";

			// Paths past MAX_PATH need the extended prefix
			auto extendedDirectory = std::filesystem::path(L"\\\\?\\" + directory.native());
			auto extendedFile = std::filesystem::path(L"\\\\?\\" + file.native());
			auto cleanup = RemoveOnExit{extendedDirectory};
			std::filesystem::create_directories(extendedFile.parent_path());
			std::ofstream(extendedFile) << "content";

			auto result = m_context.Run({"read", extendedFile.string()});

			result.VerifyExitCode(0);
			result.VerifyEvent(
				std::format("read: {} exists", Path::Parse(file.generic_string()).ToString()));
		}

		// A program that is started without a console starts a console host for itself, which
		// is still running when it exits. With the hidden console nothing is left behind.
		// [[Fact]]
		void LeftBehind_NoConsole_HiddenConsole() {
			char executable[MAX_PATH];
			GetModuleFileNameA(nullptr, executable, MAX_PATH);
			auto commandLine = std::format(
				"\"{}\" hidden-console \"{}\" \"{}\"",
				executable,
				m_context.GetTarget(),
				m_context.GetRoot().generic_string());

			auto outputFile = m_context.GetRoot() / "hidden-console.txt";
			SECURITY_ATTRIBUTES securityAttributes = {};
			securityAttributes.nLength = sizeof(SECURITY_ATTRIBUTES);
			securityAttributes.bInheritHandle = TRUE;
			auto output = CreateFileW(
				outputFile.c_str(),
				GENERIC_WRITE,
				FILE_SHARE_READ,
				&securityAttributes,
				CREATE_ALWAYS,
				FILE_ATTRIBUTE_NORMAL,
				nullptr);
			Assert::IsTrue(output != INVALID_HANDLE_VALUE, "Verify output file is created");

			STARTUPINFOA startupInfo = {};
			startupInfo.cb = sizeof(startupInfo);
			startupInfo.dwFlags = STARTF_USESTDHANDLES;
			startupInfo.hStdOutput = output;
			startupInfo.hStdError = output;
			PROCESS_INFORMATION processInfo = {};
			auto isStarted = CreateProcessA(
				executable,
				commandLine.data(),
				nullptr,
				nullptr,
				TRUE,
				DETACHED_PROCESS,
				nullptr,
				nullptr,
				&startupInfo,
				&processInfo);
			CloseHandle(output);
			Assert::IsTrue(isStarted != FALSE, "Verify the process is started");

			WaitForSingleObject(processInfo.hProcess, INFINITE);
			DWORD exitCode = 1;
			GetExitCodeProcess(processInfo.hProcess, &exitCode);
			CloseHandle(processInfo.hThread);
			CloseHandle(processInfo.hProcess);

			auto text = m_context.ReadFile("hidden-console.txt");
			std::cout << text;
			VerifyEqual(0, (int)exitCode, "Verify the checks without a console pass");
			Assert::IsTrue(
				text.find("Checked the hidden console") != std::string::npos,
				"Verify the output still arrives after the console is gone");
		}

	private:
		// The test directory is removed without the extended prefix, which cannot
		// reach this deep
		struct RemoveOnExit {
			std::filesystem::path Directory;

			~RemoveOnExit() {
				std::error_code ignored;
				std::filesystem::remove_all(Directory, ignored);
			}
		};

		const TestContext &m_context;
	};

	/// <summary>
	/// The part of LeftBehind_NoConsole_HiddenConsole that runs in a process without a console
	/// </summary>
	int CheckHiddenConsole(const std::string &target, const std::string &root) {
		using Monitor::Windows::HiddenConsole;
		const int Count = 20;
		auto context = TestContext(target, root);
		auto countLeftBehind = [&]() {
			auto count = 0;
			for (int i = 0; i < Count; i++) {
				auto result = context.Run({"exit", "0"});
				result.VerifyExitCode(0);
				count += (int)result.LeftBehind.size();
			}
			return count;
		};
		auto getConsoleProcesses = []() {
			DWORD ids[16];
			auto count = GetConsoleProcessList(ids, 16);
			return std::vector<DWORD>(ids, ids + (count <= 16 ? count : 0));
		};
		auto isWindowVisible = []() {
			auto window = GetConsoleWindow();
			return window != nullptr && IsWindowVisible(window);
		};

		// Only printed: it is what Windows does, and not something Soup relies on
		Assert::IsFalse(HiddenConsole::HasConsole(), "Verify there is no console");
		std::cout << "Left behind without a console: " << countLeftBehind() << " of " << Count
				  << std::endl;

		auto standardOutput = GetStdHandle(STD_OUTPUT_HANDLE);
		{
			auto console = HiddenConsole();
			Assert::IsTrue(HiddenConsole::HasConsole(), "Verify there is a console");
			Assert::IsFalse(isWindowVisible(), "Verify it has no visible window");
			Assert::IsTrue(
				GetStdHandle(STD_OUTPUT_HANDLE) == standardOutput, "Verify stdout is the same");

			// The process that made the console is gone
			auto processes = std::vector<DWORD>({GetCurrentProcessId()});
			Assert::IsTrue(getConsoleProcesses() == processes, "Verify nothing else uses it");
			VerifyEqual(0, countLeftBehind(), "Verify nothing is left behind");

			// Nothing changes when there is a console
			auto window = GetConsoleWindow();
			{
				auto second = HiddenConsole();
				Assert::IsTrue(GetConsoleWindow() == window, "Verify it is the same console");
				Assert::IsTrue(getConsoleProcesses() == processes, "Verify nothing joined it");
			}
			Assert::IsTrue(HiddenConsole::HasConsole(), "Verify the console is still there");
		}

		Assert::IsFalse(HiddenConsole::HasConsole(), "Verify the console is gone");
		Assert::IsTrue(
			GetStdHandle(STD_OUTPUT_HANDLE) == standardOutput, "Verify stdout is still the same");
		std::cout << "Checked the hidden console" << std::endl;
		return 0;
	}

	TestState RunWindowsProcessTests(const TestContext &context) {
		auto className = "WindowsProcessTests";
		auto testClass = std::make_shared<WindowsProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "Read_LongPath_IsReported", [&]() {
			testClass->Read_LongPath_IsReported();
		});
		state += RunMonitorTest(className, "LeftBehind_NoConsole_HiddenConsole", [&]() {
			testClass->LeftBehind_NoConsole_HiddenConsole();
		});
		return state;
	}
}
