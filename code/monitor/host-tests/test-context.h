// <copyright file="test-context.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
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
#if defined(__linux__)
			m_manager = std::make_shared<Monitor::Linux::LinuxMonitorProcessManager>();
#elif defined(_WIN32)
			m_manager = std::make_shared<Monitor::Windows::WindowsMonitorProcessManager>();
#endif
		}

		const std::string &GetTarget() const {
			return m_target;
		}

		/// <summary>
		/// A path in the working directory of the tests, with forward slashes
		/// </summary>
		std::string GetFile(std::string_view name) const {
			return (m_root / name).generic_string();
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
			return Run(m_target, m_root.generic_string() + "/", std::move(arguments), false);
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
