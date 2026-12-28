// <copyright file="system-access-tracker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <set>
#include <sstream>
#include <string>

export module Soup.Core:SystemAccessTracker;

import Opal;
import Monitor.Host;
import :FormatUtils;

using namespace Opal;

namespace Soup::Core {
	export class SystemAccessTracker : public Monitor::ISystemAccessMonitor {
	private:
		int _activeProcessCount;
		// Paths are kept as reported, the monitor decides if one ends in a separator
		std::set<std::string> _input;
		std::set<std::string> _inputMissing;
		// Directories whose entries are an input
		std::set<std::string> _openedDirectory;
		std::set<std::string> _output;
		std::set<std::string> _deleteOnClose;

	public:
		SystemAccessTracker()
			: _activeProcessCount(0),
			  _input(),
			  _output(),
			  _deleteOnClose() {
		}

		void VerifyResult() {
			if (_activeProcessCount != 0) {
				Log::Warning("A child process is still running in the background");
			}

			// Cleanup on close delete files
			for (auto &file : _deleteOnClose) {
				Remove(file);
			}
		}

		std::set<std::string> GetInput() {
			return _input;
		}

		std::set<std::string> GetOpenedDirectory() {
			return _openedDirectory;
		}

		std::set<std::string> GetOutput() {
			return _output;
		}

		virtual void OnCreateProcess(
			std::string_view applicationName, bool wasDetoured) override final {
			if (wasDetoured)
				Log::Diag("SystemAccessTracker::OnCreateDetouredProcess - {}", applicationName);
			else
				Log::Diag("SystemAccessTracker::OnCreateProcess - {}", applicationName);
		}

		virtual void TouchFileRead(Path filePath, bool exists, bool wasBlocked) override final {
			if (wasBlocked) {
				Log::Warning("FileReadBlocked: {}", filePath.ToString());
			} else {
				auto value = filePath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileRead {} {}", FormatUtils::FormatBool(exists), value);
#endif

				if (exists) {
					_input.insert(std::move(value));
				} else {
					_inputMissing.insert(std::move(value));
				}
			}
		}

		virtual void TouchDirectoryOpen(Path directoryPath, bool wasBlocked) override final {
			if (wasBlocked) {
				Log::Warning("DirectoryOpenBlocked: {}", directoryPath.ToString());
			} else {
				auto value = directoryPath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchDirectoryOpen {}", value);
#endif

				// A directory the operation made is its output, what is put in it later
				// is still an input
				if (!_output.contains(value)) {
					_input.insert(value);
				}

				_openedDirectory.insert(std::move(value));
			}
		}

		virtual void TouchFileWrite(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileWriteBlocked: {}", filePath.ToString());
			} else {
				auto value = filePath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileWrite {}", value);
#endif

				_output.insert(std::move(value));
			}
		}

		virtual void TouchFileDelete(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileDeleteBlocked: {}", filePath.ToString());
			} else {
				auto value = filePath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileDelete {}", value);
#endif

				// If this was an output file extract it as it was a transient
				// file
				// TODO: May want to track if we created the file
				Remove(value);
			}
		}

		virtual void TouchFileDeleteOnClose(Path filePath) override final {
			auto value = filePath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
			Log::Diag("TouchFileDeleteOnClose {}", value);
#endif

			_deleteOnClose.insert(std::move(value));
		}

		virtual void SearchPath(std::string_view path, std::string_view filename) override final {
			Log::Warning("Search Path encountered: {} - {}", path, filename);
		}

	private:
		/// <summary>
		/// Forget a path that was deleted. A link to a directory is reported as a
		/// directory and deleted as a file, so the name is removed in both forms.
		/// </summary>
		void Remove(const std::string &value) {
			auto file = value;
			if (file.size() > 1 && file.ends_with('/')) {
				file.pop_back();
			}

			auto directory = file + "/";
			for (auto values : {&_input, &_openedDirectory, &_output}) {
				values->erase(file);
				values->erase(directory);
			}
		}
	};
}
