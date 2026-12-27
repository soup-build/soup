// <copyright file="system-access-tracker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <map>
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
		// The same directory is reported with and without a trailing separator, so a
		// path is tracked without it and each set keeps which form it reports
		std::map<std::string, bool> _input;
		std::map<std::string, bool> _inputMissing;
		std::map<std::string, bool> _output;
		std::set<std::string> _deleteOnClose;

	public:
		SystemAccessTracker()
			: _activeProcessCount(0),
			  _input(),
			  _inputMissing(),
			  _output(),
			  _deleteOnClose() {
		}

		void VerifyResult() {
			if (_activeProcessCount != 0) {
				Log::Warning("A child process is still running in the background");
			}

			// Cleanup on close delete files
			for (auto &file : _deleteOnClose) {
				_output.erase(file);
				_input.erase(file);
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
				auto value = filePath.ToString();
				auto hasSeparator = RemoveSeparator(value);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileRead {} {}", FormatUtils::FormatBool(exists), value);
#endif

				if (exists) {
					// A path the operation saw exist does not depend on being missing
					_inputMissing.erase(value);

					// With a separator only the existence of the directory matters,
					// a read without one depends on its content as well
					auto [entry, wasInserted] = _input.emplace(std::move(value), hasSeparator);
					entry->second = entry->second && hasSeparator;
				} else if (!_input.contains(value) && !_output.contains(value)) {
					_inputMissing.emplace(std::move(value), hasSeparator);
				}
			}
		}

		virtual void TouchFileWrite(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileWriteBlocked: {}", filePath.ToString());
			} else {
				auto value = filePath.ToString();
				auto hasSeparator = RemoveSeparator(value);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileWrite {}", value);
#endif

				// A path the operation created does not depend on being missing
				_inputMissing.erase(value);
				_output.insert_or_assign(std::move(value), hasSeparator);
			}
		}

		virtual void TouchFileDelete(Path filePath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileDeleteBlocked: {}", filePath.ToString());
			} else {
				auto value = filePath.ToString();
				RemoveSeparator(value);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchFileDelete {}", value);
#endif

				// If this was an output file extract it as it was a transient
				// file
				// TODO: May want to track if we created the file
				_output.erase(value);
				_input.erase(value);
			}
		}

		virtual void TouchFileDeleteOnClose(Path filePath) override final {
			auto value = filePath.ToString();
			RemoveSeparator(value);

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
		/// Remove the trailing separator of a path and return if it had one
		/// </summary>
		static bool RemoveSeparator(std::string &value) {
			auto hasSeparator = value.ends_with('/');
			if (hasSeparator) {
				value.pop_back();
			}

			return hasSeparator;
		}

		static std::set<std::string> ToReportedForm(const std::map<std::string, bool> &values) {
			auto result = std::set<std::string>();
			for (auto &[value, hasSeparator] : values) {
				result.insert(hasSeparator ? value + "/" : value);
			}

			return result;
		}
	};
}
