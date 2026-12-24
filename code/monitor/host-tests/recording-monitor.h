// <copyright file="recording-monitor.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

namespace Monitor::Tests {
	/// <summary>
	/// Keeps what the monitor reports so a test can check it. The same interface is
	/// called by the Linux and the Windows monitor, so the checks are shared.
	/// </summary>
	class RecordingMonitor : public ISystemAccessMonitor {
	public:
		/// <summary>
		/// The form in which the tests compare paths. Windows reports a path the way
		/// the program wrote it, in any case and with either separator.
		/// </summary>
		static std::string NormalizePath(std::string value) {
#if defined(_WIN32)
			if (value.starts_with("\\\\?\\"))
				value = value.substr(4);
			for (auto &character : value) {
				if (character == '\\')
					character = '/';
				else
					character = (char)std::tolower((unsigned char)character);
			}
#endif
			return value;
		}

		// Throw from the first write that is reported, the way a failing build
		// callback would
		bool ThrowOnWrite = false;

		void OnCreateProcess(std::string_view applicationName, bool wasDetoured) override final {
			Add(std::format("process: {}", applicationName));
		}

		void TouchFileRead(Path filePath, bool exists, bool wasBlocked) override final {
			Add(std::format("read: {} {}", NormalizePath(filePath.ToString()), exists ? "exists" : "missing"));
		}

		void TouchFileWrite(Path filePath, bool wasBlocked) override final {
			Add(std::format("write: {}", NormalizePath(filePath.ToString())));
			if (ThrowOnWrite)
				throw std::runtime_error("RecordingMonitor: write rejected");
		}

		void TouchFileDelete(Path filePath, bool wasBlocked) override final {
			Add(std::format("delete: {}", NormalizePath(filePath.ToString())));
		}

		void TouchFileDeleteOnClose(Path filePath) override final {
			Add(std::format("delete: {}", NormalizePath(filePath.ToString())));
		}

		void SearchPath(std::string_view path, std::string_view filename) override final {
			Add(std::format("search: {} {}", path, filename));
		}

		std::vector<std::string> GetEvents() {
			auto lock = std::lock_guard(m_mutex);
			return m_events;
		}

	private:
		void Add(std::string value) {
			// The Windows monitor reports from its own threads
			auto lock = std::lock_guard(m_mutex);
			m_events.push_back(std::move(value));
		}

		std::mutex m_mutex;
		std::vector<std::string> m_events;
	};
}
