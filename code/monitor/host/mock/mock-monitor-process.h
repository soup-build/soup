// <copyright file="mock-monitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../imonitor-process.h"

namespace Monitor {
	/// <summary>
	/// A mock process with a set of left behind processes
	/// </summary>
	export class MockMonitorProcess : public IMonitorProcess {
	private:
		Opal::System::MockProcess m_process;
		std::vector<LeftBehindProcess> m_leftBehindProcesses;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='MockMonitorProcess'/> class.
		/// </summary>
		MockMonitorProcess(
			int id,
			std::vector<std::string> &requests,
			int exitCode,
			std::string stdOut,
			std::string stdErr,
			std::vector<LeftBehindProcess> leftBehindProcesses)
			: m_process(id, requests, exitCode, std::move(stdOut), std::move(stdErr)),
			  m_leftBehindProcesses(std::move(leftBehindProcesses)) {
		}

		void Start() override final {
			m_process.Start();
		}

		void WaitForExit() override final {
			m_process.WaitForExit();
		}

		int GetExitCode() override final {
			return m_process.GetExitCode();
		}

		std::string GetStandardOutput() override final {
			return m_process.GetStandardOutput();
		}

		std::string GetStandardError() override final {
			return m_process.GetStandardError();
		}

		std::vector<LeftBehindProcess> GetLeftBehindProcesses() override final {
			return m_leftBehindProcesses;
		}
	};
}
