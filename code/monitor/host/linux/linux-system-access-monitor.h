#pragma once
#include "ilinux-system-monitor.h"

namespace Monitor::Linux {
	/// The monitor wrapper that maps Linux events to the shared events
	class LinuxSystemAccessMonitor : public ILinuxSystemMonitor {
	private:
		std::shared_ptr<ISystemAccessMonitor> _monitor;

		// What the operation wrote, so that asking about its own output does not
		// make it an input
		std::unordered_set<std::string> _written;

		// What the operation opened, an input that stays one when it is also asked about
		std::unordered_set<std::string> _opened;

		// What the operation only asked about, with the kind it was reported as.
		// Removed as an input again when the operation then writes it.
		std::unordered_map<std::string, PathKind> _queried;

	public:
		LinuxSystemAccessMonitor(std::shared_ptr<ISystemAccessMonitor> monitor)
			: _monitor(std::move(monitor)) {
		}

		void OnInitialize() override final {
			Log::Diag("LinuxSystemAccessMonitor::OnInitialize");
		}

		void OnShutdown(bool hadError) override final {
			Log::Diag("LinuxSystemAccessMonitor::OnShutdown {}", hadError);

			// TODO: Exit with failure
		}

		void OnError(std::string_view message) override final {
			Log::Error("LinuxSystemAccessMonitor::Error - {}", message);
		}

		// FileApi
		void OnCreat(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(pathname, PathKind::File, wasBlocked);
		}

		void OnLink(
			std::string_view oldpath, std::string_view newpath, int32_t result) override final {
			if (result != -1)
				TouchLink(oldpath, newpath);
		}

		void OnLinkAt(
			int32_t olddirfd,
			std::string_view oldpath,
			int32_t newdirfd,
			std::string_view newpath,
			int32_t flags,
			int32_t result) override final {
			if (result != -1)
				TouchLink(oldpath, newpath);
		}

		void OnSymlink(std::string_view linkpath, int32_t result) override final {
			bool wasBlocked = false;
			// A link is the kind of what it leads to, which the call does not say
			if (result != -1)
				TouchPathWrite(linkpath, PathKind::Unknown, wasBlocked);
		}

		void OnMkdir(std::string_view path, uint32_t mode, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::Directory, wasBlocked);
		}

		void OnMkdirAt(
			int32_t dirfd, std::string_view path, uint32_t mode, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::Directory, wasBlocked);
		}

		void OnOpen(
			std::string_view path,
			int32_t oflag,
			int32_t result,
			int32_t error,
			PathQueryTarget failedTarget) override final {
			TouchOpen(path, oflag, result, error, failedTarget);
		}

		void OnOpenAt(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget failedTarget) override final {
			TouchOpen(pathname, flags, result, error, failedTarget);
		}

		void OnOpenAt2(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget failedTarget) override final {
			TouchOpen(pathname, flags, result, error, failedTarget);
		}

		void OnRemove(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathDelete(pathname, PathKind::Unknown, wasBlocked);
		}

		void OnRename(
			std::string_view oldpath, std::string_view newpath, int32_t result) override final {
			if (result != -1)
				TouchPathRename(oldpath, newpath);
		}

		void OnRenameAt(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result) override final {
			if (result != -1)
				TouchPathRename(oldpath, newpath);
		}

		void OnRenameAt2(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result) override final {
			if (result != -1)
				TouchPathRename(oldpath, newpath);
		}

		void OnRmdir(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathDelete(pathname, PathKind::Directory, wasBlocked);
		}

		void OnGetDents(std::string_view directory, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchDirectoryEnumerate(directory, wasBlocked);
		}

		void OnStat(
			std::string_view pathname,
			bool followSymlinks,
			int32_t result,
			int32_t error,
			PathQueryTarget target) override final {
			TouchPathQuery(pathname, result != -1, error, target);
		}

		void OnAccess(
			std::string_view pathname,
			bool followSymlinks,
			int32_t result,
			int32_t error,
			PathQueryTarget target) override final {
			TouchPathQuery(pathname, result != -1, error, target);
		}

		void OnReadLink(
			std::string_view pathname, int32_t result, int32_t error, PathQueryTarget target)
			override final {
			// EINVAL: not a symbolic link, which still says the path exists
			bool succeeded = result != -1 || error == EINVAL;
			TouchPathQuery(pathname, succeeded, error, target);
		}

		void OnUnlink(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathDelete(pathname, PathKind::File, wasBlocked);
		}

		void OnTruncate(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::File, wasBlocked);
		}

		void OnUtime(std::string_view path, int32_t result) override final {
			// The write time is what the build compares, of a file or a directory
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::Unknown, wasBlocked);
		}

		void OnMknod(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::File, wasBlocked);
		}

		void OnBind(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchPathWrite(path, PathKind::File, wasBlocked);
		}

		// ProcessApi
		void OnClone(int32_t result) override final {
		}

		void OnClone3(int32_t result) override final {
		}

		void OnExecve(std::string_view file, int32_t result) override final {
			bool wasBlocked = false;
			bool exists = result != -1;
			TouchPathRead(file, exists ? PathKind::File : PathKind::Unknown, exists, wasBlocked);
		}

		void OnExecveAt(std::string_view file, int32_t result) override final {
		}

		void OnFork(int32_t result) override final {
		}

		void OnVFork(int32_t result) override final {
		}

	private:
		void OnCreateProcess(bool wasDetoured, std::wstring_view applicationName) {
			OnCreateProcess(wasDetoured, StringConverter::ToUTF8(applicationName));
		}

		void OnCreateProcess(bool wasDetoured, std::string_view applicationName) {
			_monitor->OnCreateProcess(applicationName, wasDetoured);
		}

		void TouchPathRead(std::string_view fileName, PathKind kind, bool exists, bool wasBlocked) {
			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = ToPath(fileName, kind);
				if (exists) {
					auto key = GetKey(path);
					_queried.erase(key);
					_opened.insert(std::move(key));
				}

				_monitor->TouchPathRead(std::move(path), kind, exists, wasBlocked);
			}
		}

		/// <summary>
		/// Record what an open call did
		/// </summary>
		void TouchOpen(
			std::string_view fileName,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget failedTarget) {
			bool isWriteOnly = (flags & O_ACCMODE) == O_WRONLY;
			bool isReadWrite = (flags & O_ACCMODE) == O_RDWR;
			bool isReadOnly = (flags & O_ACCMODE) == O_RDONLY;
			bool isUnnamed = (flags & O_TMPFILE) == O_TMPFILE;
			bool isDirectoryOnly = (flags & O_DIRECTORY) == O_DIRECTORY;
			bool wasBlocked = false;

			if (result == -1) {
				if (failedTarget != PathQueryTarget::None) {
					// The open failed on something that is there, which the operation
					// now knows about
					TouchPathQuery(fileName, true, 0, failedTarget);
				} else if ((isReadWrite || isReadOnly) && (error == ENOENT || error == ENOTDIR)) {
					TouchPathRead(fileName, PathKind::Unknown, false, wasBlocked);
				}
			} else if (isUnnamed) {
				// The path is the directory the file is made in, the file has no name.
				// A link that gives it one is reported as a write of that name.
				TouchPathQuery(fileName, true, 0, PathQueryTarget::Directory);
			} else {
				// A directory can not be opened to write, and only a directory opens
				// when one is asked for
				auto kind = PathKind::Unknown;
				if (isWriteOnly || isReadWrite)
					kind = PathKind::File;
				else if (isDirectoryOnly)
					kind = PathKind::Directory;

				// TODO: Warn about RW
				if (isWriteOnly || isReadWrite)
					TouchPathWrite(fileName, kind, wasBlocked);

				if (isReadWrite || isReadOnly)
					TouchPathRead(fileName, kind, true, wasBlocked);
			}
		}

		/// <summary>
		/// Record a path the operation asked about without opening it as a read
		/// </summary>
		void TouchPathQuery(
			std::string_view fileName, bool succeeded, int32_t error, PathQueryTarget target) {
			bool wasBlocked = false;

			if (IsSpecialFile(fileName)) {
				// Never an input
			} else if (!succeeded) {
				// Other failures (permissions, link loops) say nothing about existence
				if (error == ENOENT || error == ENOTDIR) {
					auto kind = PathKind::Unknown;
					auto path = ToPath(fileName, kind);
					_monitor->TouchPathRead(std::move(path), kind, false, wasBlocked);
				}
			} else {
				// Asking about its own output does not make it an input
				auto name = std::string(TrimTrailingSeparator(fileName));
				auto key = GetKey(Path::Parse(name));
				if (!_written.contains(key) && !IsAboveRoot(key)) {
					if (target == PathQueryTarget::DanglingLink) {
						// Inputs are checked through the link, where there is nothing
						_monitor->TouchPathRead(
							Path::Parse(name), PathKind::Unknown, false, wasBlocked);
					} else {
						auto kind = PathKind::Unknown;
						if (target == PathQueryTarget::Directory)
							kind = PathKind::Directory;
						else if (target == PathQueryTarget::File)
							kind = PathKind::File;

						_monitor->TouchPathRead(ToPath(name, kind), kind, true, wasBlocked);
						if (!_opened.contains(key))
							_queried.insert_or_assign(std::move(key), kind);
					}
				}
			}
		}

		/// <summary>
		/// The new name is an output, and its content is that of the file it was
		/// linked from
		/// </summary>
		void TouchLink(std::string_view oldpath, std::string_view newpath) {
			bool wasBlocked = false;

			// Empty when the link is made from a file descriptor
			if (oldpath.starts_with('/'))
				TouchPathQuery(oldpath, true, 0, PathQueryTarget::File);

			TouchPathWrite(newpath, PathKind::File, wasBlocked);
		}

		// ".." from the root directory is the root directory
		static bool IsAboveRoot(std::string_view key) {
			return key == "/.." || key.starts_with("/../");
		}

		void TouchPathWrite(std::string_view fileName, PathKind kind, bool wasBlocked) {
			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = ToPath(fileName, kind);
				auto key = GetKey(path);
				ForgetQuery(key);
				_written.insert(std::move(key));
				_monitor->TouchPathWrite(std::move(path), kind, wasBlocked);
			}
		}

		/// <summary>
		/// The process now writes a path it asked about. What it was told about its
		/// own output from an earlier run is not an input.
		/// </summary>
		void ForgetQuery(const std::string &key) {
			auto findQuery = _queried.find(key);
			if (findQuery != _queried.end()) {
				auto kind = findQuery->second;
				_monitor->TouchPathDelete(ToPath(key, kind), kind, false);
				_queried.erase(findQuery);
			}
		}

		/// <summary>
		/// The entries of an enumerated directory are an input, not only that it exists
		/// </summary>
		void TouchDirectoryEnumerate(std::string_view directory, bool wasBlocked) {
			if (!IsSpecialFile(directory)) {
				auto trimmed = std::string(TrimTrailingSeparator(directory));
				auto key = GetKey(Path::Parse(trimmed));
				_queried.erase(key);
				_opened.insert(std::move(key));
				if (trimmed != "/")
					trimmed += "/";
				_monitor->TouchDirectoryEnumerate(Path::Parse(trimmed), wasBlocked);
			}
		}

		void TouchPathDelete(std::string_view fileName, PathKind kind, bool wasBlocked) {
			auto path = ToPath(fileName, kind);
			auto key = GetKey(path);
			_written.erase(key);
			_opened.erase(key);
			_queried.erase(key);
			_monitor->TouchPathDelete(std::move(path), kind, wasBlocked);
		}

		/// <summary>
		/// What is remembered for the old name and below it is now at the new name
		/// </summary>
		void TouchPathRename(std::string_view oldName, std::string_view newName) {
			bool wasBlocked = false;
			if (IsSpecialFile(newName)) {
				TouchPathDelete(oldName, PathKind::Unknown, wasBlocked);
			} else {
				auto oldKind = PathKind::Unknown;
				auto oldPath = ToPath(oldName, oldKind);
				auto oldKey = GetKey(oldPath);
				_written.erase(oldKey);
				_opened.erase(oldKey);
				_queried.erase(oldKey);

				auto newKind = PathKind::Unknown;
				auto newPath = ToPath(newName, newKind);
				auto newKey = GetKey(newPath);
				ForgetQuery(newKey);
				_written.insert(newKey);

				MoveBelow(_written, oldKey, newKey);
				MoveBelow(_opened, oldKey, newKey);
				MoveBelow(_queried, oldKey, newKey);
				_monitor->TouchPathRename(std::move(oldPath), std::move(newPath), wasBlocked);
			}
		}

		/// <summary>
		/// Move the names below a renamed directory to the same place below its new name
		/// </summary>
		static void MoveBelow(
			std::unordered_set<std::string> &names,
			std::string_view oldKey,
			std::string_view newKey) {
			auto oldDirectory = std::format("{}/", oldKey);
			auto moved = std::vector<std::string>();
			for (auto &name : names) {
				if (name.starts_with(oldDirectory))
					moved.push_back(name);
			}

			for (auto &name : moved) {
				names.erase(name);
				names.insert(std::format("{}/{}", newKey, name.substr(oldDirectory.size())));
			}
		}

		static void MoveBelow(
			std::unordered_map<std::string, PathKind> &kinds,
			std::string_view oldKey,
			std::string_view newKey) {
			auto oldDirectory = std::format("{}/", oldKey);
			auto moved = std::vector<std::pair<std::string, PathKind>>();
			for (auto &value : kinds) {
				if (value.first.starts_with(oldDirectory))
					moved.push_back(value);
			}

			for (auto &[name, kind] : moved) {
				kinds.erase(name);
				kinds.insert_or_assign(
					std::format("{}/{}", newKey, name.substr(oldDirectory.size())), kind);
			}
		}

		/// <summary>
		/// The path that is reported for a call. Only a directory can be reached through
		/// a trailing separator, and a directory is reported with one.
		/// </summary>
		static Path ToPath(std::string_view fileName, PathKind &kind) {
			auto path = Path::Parse(fileName);
			if (!path.HasFileName())
				kind = PathKind::Directory;
			else if (kind == PathKind::Directory)
				path = Path::Parse(std::format("{}/", fileName));

			return path;
		}

		bool IsSpecialFile(std::string_view fileName) {
			// Check if the file name is a special file
			// Device and kernel file systems change on use and are never build inputs.
			// An executable that was removed while running is reported with a suffix.
			return fileName.starts_with("/proc/") || fileName.starts_with("/dev/") ||
				   fileName.starts_with("/sys/") || fileName == "/proc" || fileName == "/dev" ||
				   fileName == "/sys" || fileName.ends_with(" (deleted)");
		}

		/// <summary>
		/// The name a path is remembered under: normalized, so that "/w/./out" and
		/// "/w/out" match, and without trailing separator.
		/// </summary>
		static std::string GetKey(const Path &path) {
			return std::string(TrimTrailingSeparator(path.ToString()));
		}

		/// <summary>
		/// Remove any trailing separator from a path
		/// </summary>
		static std::string_view TrimTrailingSeparator(std::string_view fileName) {
			while (fileName.size() > 1 && fileName.ends_with('/'))
				fileName.remove_suffix(1);
			return fileName;
		}

		void SearchPath(std::wstring_view path, std::wstring_view filename) {
			auto pathString = StringConverter::ToUTF8(path);
			auto filenameString = StringConverter::ToUTF8(filename);
			SearchPath(pathString, filenameString);
		}

		void SearchPath(std::string_view path, std::string_view filename) {
			_monitor->SearchPath(path, filename);
		}
	};
}
