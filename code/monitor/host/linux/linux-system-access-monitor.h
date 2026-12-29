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

		// The files the operation read and the directories it enumerated, inputs that stay
		// one when they are also asked about
		std::unordered_set<std::string> _opened;

		// What the operation only asked about, with the name it was recorded under.
		// Removed as an input again when the operation then writes it.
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

		void OnSymlink(
			std::string_view linkpath, int32_t result, PathQueryTarget target) override final {
			if (result != -1)
				TouchWrite(linkpath, target);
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

		void OnOpen(
			std::string_view path,
			int32_t oflag,
			int32_t result,
			int32_t error,
			PathQueryTarget target) override final {
			TouchOpen(path, oflag, result, error, target);
		}

		void OnOpenAt(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget target) override final {
			TouchOpen(pathname, flags, result, error, target);
		}

		void OnOpenAt2(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget target) override final {
			TouchOpen(pathname, flags, result, error, target);
		}

		void OnRemove(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileDelete(pathname, wasBlocked);
		}

		void OnRename(
			std::string_view oldpath,
			std::string_view newpath,
			int32_t result,
			PathQueryTarget target) override final {
			if (result != -1)
				TouchRename(oldpath, newpath, target);
		}

		void OnRenameAt(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result,
			PathQueryTarget target) override final {
			if (result != -1)
				TouchRename(oldpath, newpath, target);
		}

		void OnRenameAt2(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			uint32_t flags,
			int32_t result,
			PathQueryTarget target,
			PathQueryTarget exchangedTarget) override final {
			if (result != -1) {
				if (exchangedTarget != PathQueryTarget::None) {
					// Both names are still there, each with what the other had
					TouchWrite(oldpath, exchangedTarget);
					TouchWrite(newpath, target);
				} else {
					TouchRename(oldpath, newpath, target);
				}
			}
		}

		void OnRmdir(std::string_view pathname, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchDirectoryDelete(pathname, wasBlocked);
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
				TouchFileDelete(pathname, wasBlocked);
		}

		void OnTruncate(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileWrite(path, wasBlocked);
		}

		void OnUtime(std::string_view path, int32_t result, PathQueryTarget target) override final {
			// The write time is what the build compares
			if (result != -1)
				TouchWrite(path, target);
		}

		void OnMknod(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileWrite(path, wasBlocked);
		}

		void OnBind(std::string_view path, int32_t result) override final {
			bool wasBlocked = false;
			if (result != -1)
				TouchFileWrite(path, wasBlocked);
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
				if (exists) {
					auto path = ToFilePath(fileName);
					auto key = GetKey(path);
					_queried.erase(key);
					_opened.insert(std::move(key));
					_monitor->TouchFileRead(std::move(path), true, wasBlocked);
				} else {
					// Nothing is there to be a file or a directory, keep what was asked for
					_monitor->TouchFileRead(Path::Parse(fileName), false, wasBlocked);
				}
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
			PathQueryTarget target) {
			bool isWriteOnly = (flags & O_ACCMODE) == O_WRONLY;
			bool isReadWrite = (flags & O_ACCMODE) == O_RDWR;
			bool isReadOnly = (flags & O_ACCMODE) == O_RDONLY;
			bool isUnnamed = (flags & O_TMPFILE) == O_TMPFILE;
			bool wasBlocked = false;

			if (result == -1) {
				if (target != PathQueryTarget::None) {
					// The open failed on something that is there, which the operation
					// now knows about
					TouchPathQuery(fileName, true, 0, target);
				} else if ((isReadWrite || isReadOnly) && (error == ENOENT || error == ENOTDIR)) {
					TouchFileRead(fileName, false, wasBlocked);
				}
			} else if (isUnnamed) {
				// The path is the directory the file is made in, the file has no name.
				// A link that gives it one is reported as a write of that name.
				TouchPathQuery(fileName, true, 0, PathQueryTarget::Directory);
			} else if (target == PathQueryTarget::Directory) {
				// Opening a directory only says that it is there, its entries are an
				// input once they are read
				TouchPathQuery(fileName, true, 0, PathQueryTarget::Directory);
			} else {
				// TODO: Warn about RW
				if (isWriteOnly || isReadWrite)
					TouchFileWrite(fileName, wasBlocked);

				if (isReadWrite || isReadOnly)
					TouchFileRead(fileName, true, wasBlocked);
			}
		}

		/// <summary>
		/// The entries of an enumerated directory are an input, not only that it exists
		/// </summary>
		void TouchDirectoryEnumerate(std::string_view directory, bool wasBlocked) {
			if (!IsSpecialFile(directory)) {
				auto path = ToDirectoryPath(directory);
				auto key = GetKey(path);
				_queried.erase(key);
				_opened.insert(std::move(key));
				_monitor->TouchDirectoryEnumerate(std::move(path), wasBlocked);
			}
		}

		/// <summary>
		/// The old name is gone and the new name is an output
		/// </summary>
		void TouchRename(
			std::string_view oldpath, std::string_view newpath, PathQueryTarget target) {
			bool wasBlocked = false;
			if (target == PathQueryTarget::Directory)
				TouchDirectoryDelete(oldpath, wasBlocked);
			else
				TouchFileDelete(oldpath, wasBlocked);

			TouchWrite(newpath, target);
		}

		/// <summary>
		/// Record an output in the form of what it is
		/// </summary>
		void TouchWrite(std::string_view fileName, PathQueryTarget target) {
			bool wasBlocked = false;
			if (target == PathQueryTarget::Directory)
				TouchDirectoryWrite(fileName, wasBlocked);
			else
				TouchFileWrite(fileName, wasBlocked);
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
				if (error == ENOENT || error == ENOTDIR)
					_monitor->TouchFileRead(Path::Parse(fileName), false, wasBlocked);
			} else {
				// Asking about its own output does not make it an input
				auto name = std::string(TrimTrailingSeparator(fileName));
				auto key = GetKey(Path::Parse(name));
				if (!_written.contains(key) && !IsAboveRoot(key)) {
					if (target == PathQueryTarget::DanglingLink) {
						// Inputs are checked through the link, where there is nothing
						_monitor->TouchFileRead(Path::Parse(name), false, wasBlocked);
					} else {
						auto recorded = target == PathQueryTarget::Directory ? ToDirectoryPath(name)
																			 : ToFilePath(name);
						if (!_opened.contains(key))
							_queried.insert_or_assign(std::move(key), recorded.ToString());
						_monitor->TouchFileRead(std::move(recorded), true, wasBlocked);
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

			TouchFileWrite(newpath, wasBlocked);
		}

		// ".." from the root directory is the root directory
		static bool IsAboveRoot(std::string_view key) {
			return key == "/.." || key.starts_with("/../");
		}

		void TouchFileWrite(std::wstring_view fileName, bool wasBlocked) {
			TouchFileWrite(StringConverter::ToUTF8(fileName), wasBlocked);
		}

		void TouchFileWrite(std::string_view fileName, bool wasBlocked) {
			// Verify not a special file
			if (!IsSpecialFile(fileName)) {
				auto path = ToFilePath(fileName);
				auto key = GetKey(path);
				ForgetQuery(key);
				_written.insert(std::move(key));
				_monitor->TouchFileWrite(std::move(path), wasBlocked);
			}
		}

		/// <summary>
		/// The process now writes a path it asked about. What it was told about its
		/// own output from an earlier run is not an input.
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
				auto path = ToDirectoryPath(directory);
				auto key = GetKey(path);
				ForgetQuery(key);
				_written.insert(std::move(key));
				_monitor->TouchFileWrite(std::move(path), wasBlocked);
			}
		}

		void TouchFileDelete(std::wstring_view fileName, bool wasBlocked) {
			TouchFileDelete(StringConverter::ToUTF8(fileName), wasBlocked);
		}

		void TouchFileDelete(std::string_view fileName, bool wasBlocked) {
			TouchDelete(ToFilePath(fileName), wasBlocked);
		}

		void TouchDirectoryDelete(std::string_view directory, bool wasBlocked) {
			TouchDelete(ToDirectoryPath(directory), wasBlocked);
		}

		/// <summary>
		/// Whatever was recorded under the name is gone, a link to a directory is
		/// recorded as a directory and removed as a file
		/// </summary>
		void TouchDelete(Path path, bool wasBlocked) {
			auto key = GetKey(path);
			_written.erase(key);
			_opened.erase(key);
			_queried.erase(key);
			_monitor->TouchFileDelete(std::move(path), wasBlocked);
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
		/// A file is reported without trailing separator
		/// </summary>
		static Path ToFilePath(std::string_view fileName) {
			return Path::Parse(TrimTrailingSeparator(fileName));
		}

		/// <summary>
		/// A directory is reported with a trailing separator
		/// </summary>
		static Path ToDirectoryPath(std::string_view directory) {
			auto value = std::string(TrimTrailingSeparator(directory));
			if (value != "/")
				value += "/";
			return Path::Parse(value);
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
