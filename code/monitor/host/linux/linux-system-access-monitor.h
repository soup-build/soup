#pragma once
#include "ilinux-system-monitor.h"

namespace Monitor::Linux {
	/// The monitor wrapper that maps Linux events to the shared events
	class LinuxSystemAccessMonitor : public ILinuxSystemMonitor {
	private:
		std::shared_ptr<ISystemAccessMonitor> _monitor;

		// The sets below are keyed on the normalized path without trailing separator, see
		// GetKey. The tracker normalizes what it is told the same way, "/w/./out" and
		// "/w/out" are one path to it.

		// The paths that were written by the monitored process
		std::unordered_set<std::string> _written;

		// The paths that were opened for read by the monitored process
		std::unordered_set<std::string> _opened;

		// The paths that are an input only because the monitored process asked about them,
		// with the name they were recorded under
		std::unordered_map<std::string, std::string> _queried;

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
				TouchFileWrite(pathname, wasBlocked);
		}

		void OnLink(
			std::string_view oldpath, std::string_view newpath, int32_t result) override final {
		}

		void OnLinkAt(
			int32_t olddirfd,
			std::string_view oldpath,
			int32_t newdirfd,
			std::string_view newpath,
			int32_t flags,
			int32_t result) override final {
		}

		void OnMkdir(std::string_view path, uint32_t mode, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchDirectoryWrite(path, wasBlocked);
		}

		void OnMkdirAt(
			int32_t dirfd, std::string_view path, uint32_t mode, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchDirectoryWrite(path, wasBlocked);
		}

		void OnOpen(std::string_view path, int32_t oflag, int32_t result) override final {
			bool isWriteOnly = (oflag & O_ACCMODE) == O_WRONLY;
			bool isReadWrite = (oflag & O_ACCMODE) == O_RDWR;
			bool isReadOnly = (oflag & O_ACCMODE) == O_RDONLY;
			bool wasBlocked = false;
			bool exists = result != -1;

			// TODO: Warn about RW

			// Treat a RW that does not exist as a read only for now
			if (exists && (isWriteOnly || isReadWrite)) {
				TouchFileWrite(path, wasBlocked);
			}

			if (isReadWrite || isReadOnly) {
				TouchFileRead(path, exists, wasBlocked);
			}
		}

		void OnOpenAt(int32_t dirfd, std::string_view pathname, int32_t flags, int32_t result)
			override final {
			bool isWriteOnly = (flags & O_ACCMODE) == O_WRONLY;
			bool isReadWrite = (flags & O_ACCMODE) == O_RDWR;
			bool isReadOnly = (flags & O_ACCMODE) == O_RDONLY;
			bool wasBlocked = false;
			bool exists = result != -1;

			// TODO: Warn about RW

			// Treat a RW that does not exist as a read only for now
			if (exists && (isWriteOnly || isReadWrite)) {
				TouchFileWrite(pathname, wasBlocked);
			}

			if (isReadWrite || isReadOnly) {
				TouchFileRead(pathname, exists, wasBlocked);
			}
		}

		void OnOpenAt2(int32_t dirfd, std::string_view pathname, int32_t flags, int32_t result)
			override final {
			bool isWriteOnly = (flags & O_ACCMODE) == O_WRONLY;
			bool isReadWrite = (flags & O_ACCMODE) == O_RDWR;
			bool isReadOnly = (flags & O_ACCMODE) == O_RDONLY;
			bool wasBlocked = false;
			bool exists = result != -1;

			// TODO: Warn about RW

			// Treat a RW that does not exist as a read only for now
			if (exists && (isWriteOnly || isReadWrite)) {
				TouchFileWrite(pathname, wasBlocked);
			}

			if (isReadWrite || isReadOnly) {
				TouchFileRead(pathname, exists, wasBlocked);
			}
		}

		void OnRemove(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileDelete(pathname, wasBlocked);
		}

		void OnRename(
			std::string_view oldpath, std::string_view newpath, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1) {
				TouchFileDelete(oldpath, wasBlocked);
				TouchFileWrite(newpath, wasBlocked);
			}
		}

		void OnRenameAt(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1) {
				TouchFileDelete(oldpath, wasBlocked);
				TouchFileWrite(newpath, wasBlocked);
			}
		}

		void OnRenameAt2(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1) {
				TouchFileDelete(oldpath, wasBlocked);
				TouchFileWrite(newpath, wasBlocked);
			}
		}

		void OnRmdir(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileDelete(pathname, wasBlocked);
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
			// Reading a link that is not a symbolic link fails, but tells the caller that
			// the path exists
			bool succeeded = result != -1 || error == EINVAL;
			TouchPathQuery(pathname, succeeded, error, target);
		}

		void OnUnlink(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileDelete(pathname, wasBlocked);
		}

		// ProcessApi
		void OnClone(int32_t result) override final {
		}

		void OnClone3(int32_t result) override final {
		}

		void OnExecve(std::string_view file, int32_t result) override final {
			bool wasBlocked = false;
			bool exists = result != -1;
			TouchFileRead(file, exists, wasBlocked);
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

		void TouchFileRead(std::wstring_view fileName, bool exists, bool wasBlocked) {
			TouchFileRead(StringConverter::ToUTF8(fileName), exists, wasBlocked);
		}

		void TouchFileRead(std::string_view fileName, bool exists, bool wasBlocked) {
			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = Path::Parse(fileName);
				if (exists) {
					auto key = GetKey(path);
					_queried.erase(key);
					_opened.insert(std::move(key));
				}

				_monitor->TouchFileRead(std::move(path), exists, wasBlocked);
			}
		}

		/// <summary>
		/// A call asked about a path without opening it (stat, access, readlink).
		/// The operation depends on what it was told: that the path is missing, that a
		/// directory exists or what the attributes of a file are.
		/// What the path is was seen by the traced task and is passed in. It is not asked
		/// for again from here: this process may have another root or working directory
		/// than the traced task and would describe a different file.
		/// </summary>
		void TouchPathQuery(
			std::string_view fileName, bool succeeded, int32_t error, PathQueryTarget target) {
			bool wasBlocked = false;

			// Without a root the path is relative to a directory that is not known
			if (!fileName.starts_with('/') || IsSpecialFile(fileName))
				return;

			if (!succeeded) {
				// Only a missing path is something a later build can check for. Other
				// failures (permissions, symbolic link loops) say nothing about existence.
				if (error == ENOENT || error == ENOTDIR)
					_monitor->TouchFileRead(Path::Parse(fileName), false, wasBlocked);
				return;
			}

			// What the process wrote itself is an output, asking about it afterwards does
			// not make it an input
			auto name = std::string(TrimTrailingSeparator(fileName));
			auto key = GetKey(Path::Parse(name));
			if (_written.contains(key))
				return;

			if (target == PathQueryTarget::DanglingLink) {
				// Inputs are checked through the link, where there is nothing. Recorded
				// as a path that does not exist the operation runs again when the target
				// of the link is created.
				_monitor->TouchFileRead(Path::Parse(name), false, wasBlocked);
				return;
			}

			auto recorded = name;
			if (target == PathQueryTarget::Directory) {
				// Asking about a directory does not read its entries, a trailing
				// separator records that only its existence matters
				if (recorded != "/")
					recorded += "/";
			}

			_monitor->TouchFileRead(Path::Parse(recorded), true, wasBlocked);
			if (!_opened.contains(key))
				_queried.insert_or_assign(std::move(key), std::move(recorded));
		}

		void TouchFileWrite(std::wstring_view fileName, bool wasBlocked) {
			TouchFileWrite(StringConverter::ToUTF8(fileName), wasBlocked);
		}

		void TouchFileWrite(std::string_view fileName, bool wasBlocked) {
			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = Path::Parse(fileName);
				auto key = GetKey(path);
				ForgetQuery(key);
				_written.insert(std::move(key));
				_monitor->TouchFileWrite(std::move(path), wasBlocked);
			}
		}

		/// <summary>
		/// A path the process asked about is now written by it. What it was told about
		/// its own output from an earlier run is not an input, remove it again.
		/// </summary>
		void ForgetQuery(const std::string &key) {
			auto findQuery = _queried.find(key);
			if (findQuery != _queried.end()) {
				_monitor->TouchFileDelete(Path::Parse(findQuery->second), false);
				_queried.erase(findQuery);
			}
		}

		void TouchDirectoryWrite(std::string_view directory, bool wasBlocked) {
			if (!IsSpecialFile(directory)) {
				auto trimmed = std::string(TrimTrailingSeparator(directory));
				auto key = GetKey(Path::Parse(trimmed));
				ForgetQuery(key);
				_written.insert(std::move(key));
				if (trimmed != "/")
					trimmed += "/";
				_monitor->TouchFileWrite(Path::Parse(trimmed), wasBlocked);
			}
		}

		void TouchFileDelete(std::wstring_view fileName, bool wasBlocked) {
			TouchFileDelete(StringConverter::ToUTF8(fileName), wasBlocked);
		}

		void TouchFileDelete(std::string_view fileName, bool wasBlocked) {
			auto trimmed = std::string(TrimTrailingSeparator(fileName));
			auto path = Path::Parse(trimmed);
			auto key = GetKey(path);
			_written.erase(key);
			_opened.erase(key);
			_queried.erase(key);
			_monitor->TouchFileDelete(std::move(path), wasBlocked);
			if (trimmed != "/")
				_monitor->TouchFileDelete(Path::Parse(trimmed + "/"), wasBlocked);
		}

		void TouchFileDeleteOnClose(std::wstring_view fileName) {
			TouchFileDeleteOnClose(StringConverter::ToUTF8(fileName));
		}

		void TouchFileDeleteOnClose(std::string_view fileName) {
			_monitor->TouchFileDeleteOnClose(Path::Parse(fileName));
		}

		bool IsSpecialFile(std::string_view fileName) {
			// Check if the file name is a special file
			// Device and kernel file systems change on use and are never build inputs.
			// An executable that was removed while running is reported with a suffix.
			return fileName.starts_with("/proc/") || fileName.starts_with("/dev/") ||
				fileName.starts_with("/sys/") || fileName.ends_with(" (deleted)");
		}

		/// <summary>
		/// The name a path is remembered under: normalized like the tracker does, so
		/// that different spellings of one path match, and without trailing separator,
		/// so that a directory matches whether or not it was named with one.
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
