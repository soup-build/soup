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
	class SystemAccessTracker : public Monitor::ISystemAccessMonitor {
	private:
		int _activeProcessCount;
		std::set<std::string> _input;
		std::set<std::string> _inputMissing;
		std::set<std::string> _output;
		std::set<std::string> _deleteOnClose;

		// Paths that were reported with a trailing separator. The same directory is
		// reported with and without one, so every set holds the path without it.
		std::set<std::string> _directories;

	public:
		SystemAccessTracker()
			: _activeProcessCount(0),
			  _input(),
			  _inputMissing(),
			  _output(),
			  _deleteOnClose(),
			  _directories() {
		}

		void VerifyResult() {
			if (_activeProcessCount != 0) {
				Log::Warning("A child process is still running in the background");
			}

			// Cleanup on close delete files
			for (auto &file : _deleteOnClose) {
				auto extractOutputResult = _output.extract(file);
				auto extractInputResult = _input.extract(file);
			}
		}

		std::set<std::string> GetInput() {
			return ToReportedForm(_input);
		}

		/// <summary>
		/// The paths the operation looked for, did not find and never saw exist
		/// </summary>
		std::set<std::string> GetInputMissing() {
			return ToReportedForm(_inputMissing);
		}

		std::set<std::string> GetOutput() {
			return ToReportedForm(_output);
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
				auto value = Normalize(filePath);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileRead {} {}", FormatUtils::FormatBool(exists), value);
#endif

				if (exists) {
					// A path the operation saw exist does not depend on being missing
					_inputMissing.erase(value);
					_input.insert(std::move(value));
				} else if (!_input.contains(value) && !_output.contains(value)) {
					_inputMissing.insert(std::move(value));
				}
			}
		}

		virtual void TouchFileWrite(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileWriteBlocked: {}", filePath.ToString());
			} else {
				auto value = Normalize(filePath);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileWrite {}", value);
#endif

				// A path the operation created does not depend on being missing
				_inputMissing.erase(value);
				_output.insert(std::move(value));
			}
		}

		virtual void TouchFileDelete(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileDeleteBlocked: {}", filePath.ToString());
			} else {
				auto value = Normalize(filePath);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileDelete {}", value);
#endif

				// If this was an output file extract it as it was a transient
				// file
				// TODO: May want to track if we created the file
				auto extractOutputResult = _output.extract(value);
				auto extractInputResult = _input.extract(value);
			}
		}

		virtual void TouchFileDeleteOnClose(Path filePath) override final {
			auto value = Normalize(filePath);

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
		/// Remove the trailing separator of a directory and remember that it had one
		/// </summary>
		std::string Normalize(const Path &filePath) {
			auto value = filePath.ToString();
			// A root keeps its separator
			auto isDirectory =
				value.size() > 1 && value.ends_with('/') && value[value.size() - 2] != ':';
			if (isDirectory) {
				value.pop_back();
				_directories.insert(value);
			}

			return value;
		}

		/// <summary>
		/// Give the known directories their trailing separator back
		/// </summary>
		std::set<std::string> ToReportedForm(const std::set<std::string> &values) const {
			auto result = std::set<std::string>();
			for (auto &value : values) {
				result.insert(_directories.contains(value) ? value + "/" : value);
			}

			return result;
		}
	};
}
