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
		std::set<std::string> _input;
		std::set<std::string> _inputMissing;
		std::set<std::string> _enumeratedDirectory;
		std::set<std::string> _deleted;
		std::set<std::string> _transient;
		std::set<std::string> _output;
		std::set<std::string> _deleteOnClose;

		// What is known about each path, where a path that is not here is unknown
		std::map<std::string, Monitor::PathKind> _kind;

	public:
		SystemAccessTracker()
			: _activeProcessCount(0),
			  _input(),
			  _output(),
			  _deleteOnClose(),
			  _kind() {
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
		std::map<std::string, Monitor::PathKind> GetInput() {
			return ToPaths(_input);
		}

		/// <summary>
		/// The directories whose entries the operation read
		/// </summary>
		std::map<std::string, Monitor::PathKind> GetEnumeratedDirectory() {
			return ToPaths(_enumeratedDirectory);
		}

		/// <summary>
		/// What the operation wrote and left behind
		/// </summary>
		std::map<std::string, Monitor::PathKind> GetOutput() {
			return ToPaths(_output);
		}

		/// <summary>
		/// What the operation deleted without having written it, and did not write
		/// afterwards. It was there before the operation ran.
		/// </summary>
		std::map<std::string, Monitor::PathKind> GetDeleted() {
			return ToPaths(_deleted);
		}

		/// <summary>
		/// What the operation wrote and then deleted
		/// </summary>
		std::map<std::string, Monitor::PathKind> GetTransient() {
			return ToPaths(_transient);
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
				auto value = ToName(directoryPath, Monitor::PathKind::Directory);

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

		virtual void TouchPathRename(Path oldPath, Path newPath, bool wasBlocked) override final {
			if (wasBlocked) {
				// TODO: Warning
				Log::Info("FileRenameBlocked: {} {}", oldPath.ToString(), newPath.ToString());
			} else {
				auto oldName = ToName(oldPath, Monitor::PathKind::Unknown);

#ifdef TRACE_SYSTEM_ACCESS
				Log::Diag("TouchPathRename {} {}", oldName, newPath.ToString());
#endif

				// The path itself is deleted under the old name and written under the new one
				Remove(oldName);
				auto newName = ToName(newPath, Monitor::PathKind::Unknown);
				_deleted.erase(newName);
				_output.insert(newName);

				// What is there moves with a directory. What the operation deleted from it
				// was deleted under the old name, and stays there.
				auto oldDirectory = oldName + "/";
				auto newDirectory = newName + "/";
				MoveBelow(_input, oldDirectory, newDirectory);
				MoveBelow(_inputMissing, oldDirectory, newDirectory);
				MoveBelow(_enumeratedDirectory, oldDirectory, newDirectory);
				MoveBelow(_output, oldDirectory, newDirectory);
				MoveBelow(_deleteOnClose, oldDirectory, newDirectory);
				MoveBelow(_kind, oldDirectory, newDirectory);

				// Deleted to be replaced by what was moved in, which makes it an output
				auto output = _output.lower_bound(newDirectory);
				while (output != _output.end() && output->starts_with(newDirectory)) {
					_deleted.erase(*output);
					output++;
				}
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
		/// The name a path is tracked by, which is the same with and without a trailing
		/// separator. What the access knows about the path is kept with it.
		/// </summary>
		std::string ToName(const Path &path, Monitor::PathKind kind) {
			auto name = path.ToString();
			if (kind == Monitor::PathKind::Directory && path.HasFileName())
				throw std::runtime_error(
					"A directory was reported without a trailing separator: " + name);

			if (!path.HasFileName()) {
				// Only a directory has a trailing separator, which a root keeps
				kind = Monitor::PathKind::Directory;
				auto isRoot = path.HasRoot() && name.size() == path.GetRoot().size() + 1;
				if (!isRoot)
					name.pop_back();
			}

			if (kind != Monitor::PathKind::Unknown)
				_kind.insert_or_assign(name, kind);

			return name;
		}

		/// <summary>
		/// The paths with what is known about each, where a directory has a trailing
		/// separator
		/// </summary>
		std::map<std::string, Monitor::PathKind> ToPaths(const std::set<std::string> &names) const {
			auto result = std::map<std::string, Monitor::PathKind>();
			for (auto &name : names) {
				auto findKind = _kind.find(name);
				auto kind = findKind != _kind.end() ? findKind->second : Monitor::PathKind::Unknown;
				auto isDirectory = kind == Monitor::PathKind::Directory && !name.ends_with('/');
				result.emplace(isDirectory ? name + "/" : name, kind);
			}

			return result;
		}

		/// <summary>
		/// Move the names below a renamed directory to the same place below its new name
		/// </summary>
		static void MoveBelow(
			std::set<std::string> &names,
			const std::string &oldDirectory,
			const std::string &newDirectory) {
			auto moved = std::set<std::string>();
			auto current = names.lower_bound(oldDirectory);
			while (current != names.end() && current->starts_with(oldDirectory)) {
				moved.insert(newDirectory + current->substr(oldDirectory.size()));
				current = names.erase(current);
			}

			names.merge(moved);
		}

		/// <summary>
		/// Move the kinds below a renamed directory, which replace what the new name had
		/// </summary>
		static void MoveBelow(
			std::map<std::string, Monitor::PathKind> &kinds,
			const std::string &oldDirectory,
			const std::string &newDirectory) {
			auto moved = std::map<std::string, Monitor::PathKind>();
			auto current = kinds.lower_bound(oldDirectory);
			while (current != kinds.end() && current->first.starts_with(oldDirectory)) {
				moved.emplace(
					newDirectory + current->first.substr(oldDirectory.size()), current->second);
				current = kinds.erase(current);
			}

			moved.merge(kinds);
			kinds = std::move(moved);
		}

		/// <summary>
		/// Forget a path that was deleted, and keep whether the operation wrote it
		/// </summary>
		void Remove(const std::string &value) {
			_input.erase(value);
			_enumeratedDirectory.erase(value);
			_kind.erase(value);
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
