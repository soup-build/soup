// <copyright file="mock-monitor-process-manager.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "../imonitor-process-manager.h"
#include "mock-monitor-process.h"

namespace Monitor {
	/// <summary>
	/// The mock monitor process manager
	/// TODO: Move into test project
	/// </summary>
	export class MockMonitorProcessManager : public IMonitorProcessManager {
	private:
		std::atomic<int> m_uniqueId;
		std::vector<std::string> _requests;
		std::map<std::string, std::string> _executeResults;
		std::map<std::string, std::function<void(ISystemAccessMonitor &)>> _executeMonitors;
		std::map<std::string, std::vector<LeftBehindProcess>> _leftBehindProcesses;
		std::map<std::string, int> _exitCodes;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='MockMonitorProcessManager'/> class.
		/// </summary>
		MockMonitorProcessManager()
			: m_uniqueId(1),
			  _requests(),
			  _executeResults() {
		}

		/// <summary>
		/// Create a result
		/// </summary>
		void RegisterExecuteResult(std::string command, std::string output) {
			_executeResults.emplace(std::move(command), std::move(output));
		}

		/// <summary>
		/// Create a result
		/// </summary>
		void RegisterExecuteCallback(
			std::string command, std::function<void(ISystemAccessMonitor &)> monitor) {
			_executeMonitors.emplace(std::move(command), std::move(monitor));
		}

		/// <summary>
		/// Set the processes that a command leaves running
		/// </summary>
		void RegisterLeftBehindProcesses(
			std::string command, std::vector<LeftBehindProcess> processes) {
			_leftBehindProcesses.emplace(std::move(command), std::move(processes));
		}

		/// <summary>
		/// Set the exit code of a command, it is zero otherwise
		/// </summary>
		void RegisterExitCode(std::string command, int exitCode) {
			_exitCodes.emplace(std::move(command), exitCode);
		}

		/// <summary>
		/// Get the load requests
		/// </summary>
		const std::vector<std::string> &GetRequests() const {
			return _requests;
		}

		/// <summary>
		/// Creates a process for the provided executable path
		/// </summary>
		std::shared_ptr<IMonitorProcess> CreateMonitorProcess(
			const Path &executable,
			std::vector<std::string> arguments,
			const Path &workingDirectory,
			const std::map<std::string, std::string> &environmentVariables,
			std::shared_ptr<ISystemAccessMonitor> monitor,
			bool enableAccessChecks,
			bool partialMonitor,
			std::vector<Path> allowedReadAccess,
			std::vector<Path> allowedWriteAccess) override final {
			std::stringstream message;
			auto id = m_uniqueId++;
			message << "CreateMonitorProcess: " << id << " [" << workingDirectory.ToString() << "] "
					<< executable.ToString();
			for (auto &argument : arguments)
				message << " " << argument;
			message << " Environment [" << environmentVariables.size() << "]";
			message << " " << enableAccessChecks;
			message << " " << partialMonitor;
			message << " AllowedRead [" << allowedReadAccess.size() << "]";
			message << " AllowedWrite [" << allowedWriteAccess.size() << "]";

			_requests.push_back(message.str());

			// Check if there is a registered monitor
			auto findMonitor = _executeMonitors.find(message.str());
			if (findMonitor != _executeMonitors.end()) {
				findMonitor->second(*monitor);
			}

			// Check if there is a registered output
			auto output = std::string();
			auto findOutput = _executeResults.find(message.str());
			if (findOutput != _executeResults.end())
				output = findOutput->second;

			// Check if there are registered left behind processes
			auto leftBehindProcesses = std::vector<LeftBehindProcess>();
			auto findLeftBehind = _leftBehindProcesses.find(message.str());
			if (findLeftBehind != _leftBehindProcesses.end())
				leftBehindProcesses = findLeftBehind->second;

			// Check if there is a registered exit code
			auto findExitCode = _exitCodes.find(message.str());
			auto exitCode = findExitCode != _exitCodes.end() ? findExitCode->second : 0;

			return std::make_shared<MockMonitorProcess>(
				id,
				_requests,
				exitCode,
				std::move(output),
				std::string(),
				std::move(leftBehindProcesses));
		}
	};
}
