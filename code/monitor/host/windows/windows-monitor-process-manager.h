// <copyright file="windows-monitor-process-manager.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once
#include "imonitor-process-manager.h"
#include "windows-monitor-process.h"

namespace Monitor::Windows {
	/// <summary>
	/// A windows platform specific process executable using system
	/// </summary>
	export class WindowsMonitorProcessManager : public IMonitorProcessManager {
	private:
		// The most processes of one operation that can be connected at the same time. Far more
		// than a build step runs, it stops one that starts processes without end.
		static constexpr size_t DefaultMaxConnections = 1024;

		size_t m_maxConnections;

	public:
		/// <summary>
		/// Initializes a new instance of the <see cref='WindowsMonitorProcessManager'/> class.
		/// </summary>
		WindowsMonitorProcessManager(size_t maxConnections = DefaultMaxConnections)
			: m_maxConnections(maxConnections) {
		}

		/// <summary>
		/// Creates a process for the provided executable path
		/// </summary>
		std::shared_ptr<Opal::System::IProcess> CreateMonitorProcess(
			const Path &executable,
			std::vector<std::string> arguments,
			const Path &workingDirectory,
			const std::map<std::string, std::string> &environmentVariables,
			std::shared_ptr<ISystemAccessMonitor> monitor,
			bool enableAccessChecks,
			bool partialMonitor,
			std::vector<Path> allowedReadAccess,
			std::vector<Path> allowedWriteAccess) override final {
			return std::make_shared<WindowsMonitorProcess>(
				executable,
				std::move(arguments),
				workingDirectory,
				environmentVariables,
				std::move(monitor),
				enableAccessChecks,
				partialMonitor,
				std::move(allowedReadAccess),
				std::move(allowedWriteAccess),
				m_maxConnections);
		}
	};
}
