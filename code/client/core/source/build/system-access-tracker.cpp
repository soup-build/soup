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

		// Paths that were probed as missing and then created by a write. Tracked
		// so the dependency on the path being missing can be restored if the
		// operation deletes it again.
		std::set<std::string> _inputMissingCreated;

	public:
		SystemAccessTracker()
			: _activeProcessCount(0),
			  _input(),
			  _inputMissing(),
			  _output(),
			  _deleteOnClose(),
			  _inputMissingCreated() {
		}

		void VerifyResult() {
			if (_activeProcessCount != 0) {
				Log::Warning("A child process is still running in the background");
			}

			// Cleanup on close delete files
			for (auto &file : _deleteOnClose) {
				auto extractOutputResult = _output.extract(file);
				auto extractInputResult = _input.extract(file);
				RestoreInputMissing(file);
			}
		}

		std::set<std::string> GetInput() {
			return _input;
		}

		/// <summary>
		/// The set of paths that were read while they did not exist and were not
		/// created by the operation itself
		/// </summary>
		std::set<std::string> GetInputMissing() {
			return _inputMissing;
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
					// The file was found, the operation does not also depend on it
					// being missing. It was created without a write that was seen,
					// remember it so the dependency is restored if the operation
					// deletes it.
					CreateInputMissing(value);
					_input.insert(std::move(value));
				} else if (!ContainsEitherForm(_input, value) && !ContainsEitherForm(_output, value)) {
					// Only depend on the file being missing when the operation has
					// not seen it exist and did not create it itself
					_inputMissing.insert(std::move(value));
				}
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

				// An operation that probes for a path and then creates it must not
				// depend on the path being missing
				CreateInputMissing(value);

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
				auto extractOutputResult = _output.extract(value);
				auto extractInputResult = _input.extract(value);

				// If the operation created this path after finding it missing then
				// it is missing again, leave the dependency as it was
				RestoreInputMissing(value);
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
		/// A directory create is recorded with a trailing separator while a probe
		/// for the same path is not. Get the other form of the same path.
		/// </summary>
		static std::string GetAlternateForm(const std::string &value) {
			if (!value.empty() && value.back() == '/')
				return value.substr(0, value.size() - 1);
			else
				return value + "/";
		}

		static bool ContainsEitherForm(
			const std::set<std::string> &values, const std::string &value) {
			return values.contains(value) || values.contains(GetAlternateForm(value));
		}

		void CreateInputMissing(const std::string &value) {
			auto alternate = GetAlternateForm(value);
			auto extractResult = _inputMissing.extract(value);
			if (!extractResult.empty())
				_inputMissingCreated.insert(std::move(extractResult));
			auto extractAlternateResult = _inputMissing.extract(alternate);
			if (!extractAlternateResult.empty())
				_inputMissingCreated.insert(std::move(extractAlternateResult));
		}

		void RestoreInputMissing(const std::string &value) {
			auto alternate = GetAlternateForm(value);
			auto extractResult = _inputMissingCreated.extract(value);
			if (!extractResult.empty())
				_inputMissing.insert(std::move(extractResult));
			auto extractAlternateResult = _inputMissingCreated.extract(alternate);
			if (!extractAlternateResult.empty())
				_inputMissing.insert(std::move(extractAlternateResult));
		}
	};
}
