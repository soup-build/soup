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
		// Fail every reported write, like a build callback that throws
		bool ThrowOnWrite = false;

		void OnCreateProcess(std::string_view applicationName, bool) override final {
			Add(std::format("process: {}", applicationName));
		}

		void TouchPathRead(Path path, PathKind kind, bool exists, bool) override final {
			Add(std::format("read: {} {}", ToName(path, kind), exists ? "exists" : "missing"));
		}

		void TouchDirectoryEnumerate(Path directoryPath, bool) override final {
			Add(std::format("enumerate: {}", directoryPath.ToString()));
		}

		void TouchPathWrite(Path path, PathKind kind, bool) override final {
			Add(std::format("write: {}", ToName(path, kind)));
			if (ThrowOnWrite)
				throw std::runtime_error("RecordingMonitor: write rejected");
		}

		void TouchPathDelete(Path path, PathKind kind, bool) override final {
			Add(std::format("delete: {}", ToName(path, kind)));
		}

		void TouchPathRename(Path oldPath, Path newPath, bool) override final {
			Add(std::format("rename: {} {}", oldPath.ToString(), newPath.ToString()));
		}

		void TouchPathDeleteOnClose(Path path, PathKind kind) override final {
			Add(std::format("delete: {}", ToName(path, kind)));
		}

		void SearchPath(std::string_view path, std::string_view filename) override final {
			Add(std::format("search: {} {}", path, filename));
		}

		std::vector<std::string> GetEvents() {
			auto lock = std::lock_guard(m_mutex);
			return m_events;
		}

	private:
		/// <summary>
		/// A path known to be a file is also kept as an event of its own, and one known
		/// to be a directory as well
		/// </summary>
		std::string ToName(const Path &path, PathKind kind) {
			auto name = path.ToString();
			if (kind == PathKind::Directory)
				Add(std::format("directory: {}", name));
			else if (kind == PathKind::File)
				Add(std::format("file: {}", name));

			return name;
		}

		void Add(std::string value) {
			// The Windows monitor reports from its own threads
			auto lock = std::lock_guard(m_mutex);
			m_events.push_back(std::move(value));
		}

		std::mutex m_mutex;
		std::vector<std::string> m_events;
	};
}
