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
		std::set<std::string> _input;
		std::set<std::string> _inputMissing;
		std::set<std::string> _enumeratedDirectory;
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
		std::set<std::string> GetEnumeratedDirectory() {
			return _enumeratedDirectory;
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

		virtual void TouchPathRead(
			Path path, Monitor::PathKind kind, bool exists, bool wasBlocked) override final {
			if (wasBlocked) {
				Log::Warning("FileReadBlocked: {}", path.ToString());
			} else {
				auto value = ToName(path, kind);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchPathRead {} {}", FormatUtils::FormatBool(exists), value);
#endif

				if (exists) {
					_input.insert(std::move(value));
				} else {
					_inputMissing.insert(std::move(value));
				}
			}
		}

		virtual void TouchDirectoryEnumerate(Path directoryPath, bool wasBlocked) override final {
			if (wasBlocked) {
				Log::Warning("DirectoryEnumerateBlocked: {}", directoryPath.ToString());
			} else {
				auto value = directoryPath.ToString();

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchDirectoryEnumerate {}", value);
#endif

				// A directory the operation made is its output, what is put in it later
				// is still an input
				if (!_output.contains(value)) {
					_input.insert(value);
				}

				_enumeratedDirectory.insert(std::move(value));
			}
		}

		virtual void TouchPathWrite(
			Path path, Monitor::PathKind kind, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileWriteBlocked: {}", path.ToString());
			} else {
				auto value = ToName(path, kind);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchPathWrite {}", value);
#endif

				// Deleted to be written again, which makes it an output
				_deleted.erase(value);

				_output.insert(std::move(value));
			}
		}

		virtual void TouchPathDelete(
			Path path, Monitor::PathKind kind, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileDeleteBlocked: {}", path.ToString());
			} else {
				auto value = ToName(path, kind);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchPathDelete {}", value);
#endif

				// If this was an output file extract it as it was a transient
				// file
				// TODO: May want to track if we created the file
				Remove(value);
			}
		}

		virtual void TouchPathDeleteOnClose(Path path, Monitor::PathKind kind) override final {
			auto value = ToName(path, kind);

#ifdef TRACE_SYSTEM_ACCESS
			Log::Diag("TouchPathDeleteOnClose {}", value);
#endif

			_deleteOnClose.insert(std::move(value));
		}

		virtual void SearchPath(std::string_view path, std::string_view filename) override final {
			Log::Warning("Search Path encountered: {} - {}", path, filename);
		}

	private:
		/// <summary>
		/// The name a path is tracked by. A directory is reported with a trailing
		/// separator.
		/// </summary>
		std::string ToName(const Path &path, Monitor::PathKind kind) {
			auto name = path.ToString();
			if (kind == Monitor::PathKind::Directory && !name.ends_with('/'))
				throw std::runtime_error(
					"A directory was reported without a trailing separator: " + name);

			return name;
		}

		/// <summary>
		/// Forget a path that was deleted, and keep whether the operation wrote it
		/// </summary>
		void Remove(const std::string &value) {
			_input.erase(value);
			_enumeratedDirectory.erase(value);
			auto wasOutput = _output.erase(value) > 0;
			auto isKnown = _deleted.contains(value) || _transient.contains(value);

			if (!isKnown) {
				if (wasOutput)
					_transient.insert(value);
				else
					_deleted.insert(value);
			}
		}
	};
}
