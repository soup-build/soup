// <copyright file="system-access-tracker.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

module;

#include <array>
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
		std::set<std::string> _input;
		std::set<std::string> _inputMissing;
		std::set<std::string> _listedDirectory;
		std::set<std::string> _deleted;
		std::set<std::string> _transient;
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

		/// <summary>
		/// What the operation read that was there
		/// </summary>
		std::set<std::string> GetInput() {
			return _input;
		}

		/// <summary>
		/// The directories whose entries the operation read
		/// </summary>
		std::set<std::string> GetListedDirectory() {
			return _listedDirectory;
		}

		/// <summary>
		/// What the operation wrote and left behind
		/// </summary>
		std::set<std::string> GetOutput() {
			return _output;
		}

		/// <summary>
		/// What the operation deleted without having written it, and did not write
		/// afterwards. It was there before the operation ran.
		/// </summary>
		std::set<std::string> GetDeleted() {
			return _deleted;
		}

		/// <summary>
		/// What the operation wrote and then deleted
		/// </summary>
		std::set<std::string> GetTransient() {
			return _transient;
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

		virtual void TouchDirectoryList(Path directoryPath, bool wasBlocked) override final {
			if (wasBlocked) {
				Log::Warning("DirectoryListBlocked: {}", directoryPath.ToString());
			} else {
				auto value = directoryPath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchDirectoryList {}", value);
#endif

				// A directory the operation made is its output, what is put in it later
				// is still an input
				if (!_output.contains(value)) {
					_input.insert(value);
				}

				_listedDirectory.insert(std::move(value));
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

				// Deleted to be written again, which makes it an output
				for (auto &form : ToForms(value))
					_deleted.erase(form);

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
		/// A path as a file and as a directory. A monitor that cannot tell which one
		/// was deleted reports either form, or both.
		/// </summary>
		static std::array<std::string, 2> ToForms(const std::string &value) {
			auto file = value;
			if (file.size() > 1 && file.ends_with('/'))
				file.pop_back();

			auto directory = file + "/";
			return {std::move(file), std::move(directory)};
		}

		/// <summary>
		/// Forget a path that was deleted, and keep whether the operation wrote it
		/// </summary>
		void Remove(const std::string &value) {
			auto wasOutput = false;
			auto isKnown = false;
			for (auto &form : ToForms(value)) {
				_input.erase(form);
				_listedDirectory.erase(form);
				wasOutput |= _output.erase(form) > 0;
				isKnown |= _deleted.contains(form) || _transient.contains(form);
			}

			if (!isKnown) {
				if (wasOutput)
					_transient.insert(value);
				else
					_deleted.insert(value);
			}
		}
	};
}
