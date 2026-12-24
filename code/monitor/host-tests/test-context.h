// <copyright file="test-context.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "platform.h"
#include "recording-monitor.h"

namespace Monitor::Tests {
	/// <summary>
	/// The result of one program that ran under the monitor
	/// </summary>
	struct RunResult {
		int ExitCode;
		std::string StandardOutput;
		std::string StandardError;
		std::vector<std::string> Events;
		std::vector<std::string> Log;

		bool HasEvent(std::string_view value) const {
			return std::find(Events.begin(), Events.end(), value) != Events.end();
		}

		bool HasEventContaining(std::string_view value) const {
			return std::any_of(Events.begin(), Events.end(), [&](const std::string &event) {
				return event.find(value) != std::string::npos;
			});
		}

		bool HasLogContaining(std::string_view value) const {
			return std::any_of(Log.begin(), Log.end(), [&](const std::string &line) {
				return line.find(value) != std::string::npos;
			});
		}
	};

	/// <summary>
	/// What every test needs: the test program, a directory to work in and a way to
	/// run the test program under the monitor of this platform.
	/// </summary>
	class TestContext {
	public:
		TestContext(std::string target, std::filesystem::path root)
			: m_target(std::move(target)), m_root(std::move(root)) {
			// The same services the client registers at its start. The Windows monitor
			// asks the process manager for the folder of the running executable, where
			// it loads the client dll from.
#if defined(__linux__)
			System::IProcessManager::Register(std::make_shared<System::LinuxProcessManager>());
			m_manager = std::make_shared<Monitor::Linux::LinuxMonitorProcessManager>();
#elif defined(_WIN32)
			System::IProcessManager::Register(std::make_shared<System::WindowsProcessManager>());
			m_manager = std::make_shared<Monitor::Windows::WindowsMonitorProcessManager>();
#endif
		}

		const std::string &GetTarget() const {
			return m_target;
		}

		/// <summary>
		/// A path in the working directory of the tests, in the form the tests compare
		/// paths in
		/// </summary>
		std::string GetFile(std::string_view name) const {
			return RecordingMonitor::NormalizePath((m_root / name).generic_string());
		}

		/// <summary>
		/// The process ids, one on each line, that the test program printed
		/// </summary>
		static std::vector<long long> ParseProcessIds(const std::string &output) {
			auto result = std::vector<long long>();
			auto stream = std::istringstream(output);
			long long value;
			while (stream >> value)
				result.push_back(value);
			return result;
		}

		static void VerifyNotRunning(const std::vector<long long> &processIds) {
			for (auto processId : processIds) {
				if (Platform::IsProcessRunning(processId))
					Assert::Fail(std::format("Process {} is still running", processId));
			}
		}

		void WriteFile(std::string_view name) const {
			auto file = std::ofstream(m_root / name);
			file << "content" << std::endl;
		}

		bool Exists(std::string_view name) const {
			return std::filesystem::exists(m_root / name);
		}

		/// <summary>
		/// Run the test program with the arguments under the monitor
		/// </summary>
		RunResult Run(std::vector<std::string> arguments) const {
			return Run(m_target, GetFile(""), std::move(arguments), false);
		}

		RunResult Run(
			const std::string &executable,
			const std::string &workingDirectory,
			std::vector<std::string> arguments,
			bool throwOnWrite) const {
			auto log = std::make_shared<TestTraceListener>();
			auto scopedLog = ScopedTraceListenerRegister(log);

			auto monitor = std::make_shared<RecordingMonitor>();
			monitor->ThrowOnWrite = throwOnWrite;

			auto process = m_manager->CreateMonitorProcess(
				Path::Parse(executable),
				std::move(arguments),
				Path::Parse(workingDirectory),
				{},
				monitor,
				false,
				false,
				{},
				{});
			process->Start();
			process->WaitForExit();

			return {
				process->GetExitCode(),
				process->GetStandardOutput(),
				process->GetStandardError(),
				monitor->GetEvents(),
				log->GetMessages(),
			};
		}

	private:
		std::string m_target;
		std::filesystem::path m_root;
		std::shared_ptr<IMonitorProcessManager> m_manager;
	};
}
