// <copyright file="test-context.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "platform.h"
#include "recording-monitor.h"

namespace Monitor::Tests {
	/// <summary>
	/// Check two values and put both in the message of the failure
	/// </summary>
	template <typename T>
	void VerifyEqual(const T &expected, const T &actual, std::string_view message) {
		if (!(expected == actual)) {
			Assert::Fail(std::format("{} Expected<{}> Actual<{}>", message, expected, actual));
		}
	}

	/// <summary>
	/// Print the test name first, so a crash shows which test was running
	/// </summary>
	template <typename T>
	TestState RunMonitorTest(std::string className, std::string testName, T test) {
		std::cout << "RUN: " << className << "::" << testName << std::endl;
		return RunTest(std::move(className), std::move(testName), std::move(test));
	}

	/// <summary>
	/// Run a theory that takes its cases from a list, each case is a test of its own
	/// </summary>
	template <typename TCases, typename T>
	TestState RunMonitorTheory(
		const std::string &className, const std::string &testName, const TCases &cases, T test) {
		TestState state = {0, 0};
		for (const std::string value : cases) {
			state += RunMonitorTest(className, std::format("{}(\"{}\")", testName, value), [&]() {
				test(value);
			});
		}

		return state;
	}

	/// <summary>
	/// The result of one program that ran under the monitor
	/// </summary>
	struct RunResult {
		int ExitCode;
		std::string StandardOutput;
		std::string StandardError;
		std::vector<std::string> Events;
		std::vector<std::string> Log;

		// The events a VerifyEvent asked for
		mutable std::set<std::string> Verified = {};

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

		void VerifyExitCode(int expected) const {
			if (ExitCode != expected) {
				Assert::Fail(
					std::format(
						"Verify exit code Expected<{}> Actual<{}>\n{}",
						expected,
						ExitCode,
						Describe()));
			}
		}

		/// <summary>
		/// Check anything else about the run, the message of the failure has the
		/// whole result
		/// </summary>
		void Verify(bool condition, std::string_view message) const {
			if (!condition)
				Assert::Fail(std::format("{}\n{}", message, Describe()));
		}

		void VerifyEvent(std::string_view expected) const {
			if (!HasEvent(expected))
				Assert::Fail(std::format("Verify <{}> is reported\n{}", expected, Describe()));

			Verified.insert(std::string(expected));
		}

		void VerifyEvents(const std::vector<std::string> &expected) const {
			for (auto &event : expected)
				VerifyEvent(event);
		}

		/// <summary>
		/// Fail on an access that no VerifyEvent asked for. What a program does before
		/// its main runs is different on every machine and is not looked at: the test
		/// program reports when it is about to start a program and when it has started.
		/// What kind of path an access touched is left to the tests that ask for it.
		/// </summary>
		void VerifyNoRemainingEvents() const {
			auto remaining = std::vector<std::string>();
			auto isStarting = true;
			for (auto &event : Events) {
				if (event.find("soup-monitor-test-starting") != std::string::npos)
					isStarting = true;
				else if (event.find("soup-monitor-test-started") != std::string::npos)
					isStarting = false;
				else if (!isStarting && !IsKind(event) && !Verified.contains(event))
					remaining.push_back(event);
			}

			if (!remaining.empty()) {
				auto message = std::stringstream();
				AppendLines(message, "Verify nothing else is reported, unexpected", remaining);
				Assert::Fail(std::format("{}{}", message.str(), Describe()));
			}
		}

		void VerifyNoEventContaining(std::string_view value) const {
			if (HasEventContaining(value)) {
				Assert::Fail(
					std::format("Verify nothing with <{}> is reported\n{}", value, Describe()));
			}
		}

		void VerifyLogContaining(std::string_view value) const {
			if (!HasLogContaining(value))
				Assert::Fail(std::format("Verify the log has <{}>\n{}", value, Describe()));
		}

		void VerifyNoLogContaining(std::string_view value) const {
			if (HasLogContaining(value))
				Assert::Fail(std::format("Verify the log has no <{}>\n{}", value, Describe()));
		}

		/// <summary>
		/// The whole result for the message of a failed check. The output of the build
		/// machine is often all there is to find out why a test failed.
		/// </summary>
		std::string Describe() const {
			auto result = std::stringstream();
			result << "  exit code: " << ExitCode << "\n";
			result << "  stdout: <" << Shorten(StandardOutput) << ">\n";
			result << "  stderr: <" << Shorten(StandardError) << ">\n";
			AppendLines(result, "events", Events);
			// Warnings and errors first, the access trace would push them out
			auto important = std::vector<std::string>();
			std::copy_if(
				Log.begin(), Log.end(), std::back_inserter(important), [](const std::string &line) {
					return !line.starts_with("DIAG:") && !line.starts_with("INFO:");
				});
			AppendLines(result, "warnings and errors", important);
			AppendLines(result, "log", Log);
			return result.str();
		}

	private:
		static bool IsKind(const std::string &event) {
			return event.starts_with("file: ") || event.starts_with("directory: ");
		}

		static std::string Shorten(const std::string &value) {
			const size_t Limit = 300;
			if (value.size() <= Limit)
				return value;
			return value.substr(0, Limit) + std::format("... ({} bytes)", value.size());
		}

		static void AppendLines(
			std::stringstream &result,
			std::string_view name,
			const std::vector<std::string> &lines) {
			const size_t Limit = 40;
			result << "  " << name << ": " << lines.size() << "\n";
			for (size_t i = 0; i < lines.size() && i < Limit; i++)
				result << "    " << Shorten(lines[i]) << "\n";
			if (lines.size() > Limit)
				result << "    ...\n";
		}
	};

	/// <summary>
	/// What every test needs: the test program, a directory to work in and a way to
	/// run the test program under the monitor of this platform.
	/// </summary>
	class TestContext {
	public:
		TestContext(std::string target, std::string otherTarget, std::filesystem::path root)
			: m_target(std::move(target)),
			  m_otherTarget(std::move(otherTarget)),
			  m_root(std::move(root)) {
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

		const std::filesystem::path &GetRoot() const {
			return m_root;
		}

		const std::string &GetTarget() const {
			return m_target;
		}

		/// <summary>
		/// The test program for the other architecture, only on Windows
		/// </summary>
		const std::string &GetOtherTarget() const {
			return m_otherTarget;
		}

		/// <summary>
		/// A path in the test directory, formatted the way the monitor reports paths
		/// </summary>
		std::string GetFile(std::string_view name) const {
			return Path::Parse((m_root / name).generic_string()).ToString();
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
			// A process that was ended can take a moment to be gone
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
			for (auto processId : processIds) {
				while (Platform::IsProcessRunning(processId)) {
					if (std::chrono::steady_clock::now() > deadline)
						Assert::Fail(std::format("Process {} is still running", processId));
					std::this_thread::sleep_for(std::chrono::milliseconds(10));
				}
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
			bool throwOnWrite,
			bool partialMonitor = false,
			IMonitorProcessManager *manager = nullptr) const {
			// A test can bring a manager with other limits than the one builds use
			if (manager == nullptr)
				manager = m_manager.get();

			auto log = std::make_shared<TestTraceListener>();
			auto scopedLog = ScopedTraceListenerRegister(log);

			auto monitor = std::make_shared<RecordingMonitor>();
			monitor->ThrowOnWrite = throwOnWrite;

			auto process = manager->CreateMonitorProcess(
				Path::Parse(executable),
				std::move(arguments),
				Path::Parse(workingDirectory),
				{},
				monitor,
				false,
				partialMonitor,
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
		std::string m_otherTarget;
		std::filesystem::path m_root;
		std::shared_ptr<IMonitorProcessManager> m_manager;
	};
}
