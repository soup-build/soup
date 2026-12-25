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

	TestState RunWindowsProcessTests(const TestContext &context) {
		auto className = "WindowsProcessTests";
		auto testClass = std::make_shared<WindowsProcessTests>(context);
		TestState state = {0, 0};
		state += RunMonitorTest(className, "Read_LongPath_IsReported", [&]() {
			testClass->Read_LongPath_IsReported();
		});
		return state;
	}
}
