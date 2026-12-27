// <copyright file="imonitor-process.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

namespace Monitor {
	/// <summary>
	/// A process that was still running when the main process of an operation exited
	/// </summary>
	export struct LeftBehindProcess {
		int64_t Id;

		// The file name of the executable, without a directory. Not set when the process
		// could not be identified.
		std::optional<std::string> ExecutableName;

		std::string ToString() const {
			return std::format("{} ({})", ExecutableName.value_or("<unidentified>"), Id);
		}

		bool operator==(const LeftBehindProcess &rhs) const = default;
	};

	/// <summary>
	/// A process that runs under the monitor
	/// </summary>
	export class IMonitorProcess : public Opal::System::IProcess {
	public:
		/// <summary>
		/// Get the processes the main process left running. They have been ended. A process
		/// that exited by itself is not in the list, one that could not be identified is.
		/// </summary>
		virtual std::vector<LeftBehindProcess> GetLeftBehindProcesses() = 0;
	};

	/// <summary>
	/// Name the processes for a message
	/// </summary>
	std::string ToString(const std::vector<LeftBehindProcess> &processes) {
		auto result = std::string();
		for (auto &process : processes) {
			if (!result.empty())
				result += ", ";
			result += process.ToString();
		}

		return result;
	}
}
