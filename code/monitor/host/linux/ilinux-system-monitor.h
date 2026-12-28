#pragma once

namespace Monitor::Linux {
	/// <summary>
	/// What a call found at a path. A directory is recorded with a trailing separator,
	/// a file without one and a dangling link as missing.
	/// </summary>
	enum class PathQueryTarget {
		None,
		File,
		Directory,
		DanglingLink,
	};

	class ILinuxSystemMonitor {
	public:
		virtual void OnInitialize() = 0;
		virtual void OnShutdown(bool hadError) = 0;
		virtual void OnError(std::string_view message) = 0;

		// FileApi
		virtual void OnCreat(std::string_view pathname, int32_t result) = 0;
		virtual void OnLink(std::string_view oldpath, std::string_view newpath, int32_t result) = 0;
		virtual void OnLinkAt(
			int32_t olddirfd,
			std::string_view oldpath,
			int32_t newdirfd,
			std::string_view newpath,
			int32_t flags,
			int32_t result) = 0;
		virtual void OnMkdir(std::string_view path, uint32_t mode, int32_t result) = 0;
		virtual void OnMkdirAt(
			int32_t dirfd, std::string_view path, uint32_t mode, int32_t result) = 0;
		virtual void OnOpen(
			std::string_view path,
			int32_t oflag,
			int32_t result,
			int32_t error,
			PathQueryTarget target) = 0;
		virtual void OnOpenAt(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget target) = 0;
		virtual void OnOpenAt2(
			int32_t dirfd,
			std::string_view pathname,
			int32_t flags,
			int32_t result,
			int32_t error,
			PathQueryTarget target) = 0;
		virtual void OnRemove(std::string_view pathname, int32_t result) = 0;
		virtual void OnRename(
			std::string_view oldpath,
			std::string_view newpath,
			int32_t result,
			PathQueryTarget target) = 0;
		virtual void OnRenameAt(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			int32_t result,
			PathQueryTarget target) = 0;
		virtual void OnRenameAt2(
			int32_t oldfd,
			std::string_view oldpath,
			int32_t newfd,
			std::string_view newpath,
			uint32_t flags,
			int32_t result,
			PathQueryTarget target,
			PathQueryTarget exchangedTarget) = 0;
		virtual void OnRmdir(std::string_view pathname, int32_t result) = 0;
		virtual void OnGetDents(std::string_view directory, int32_t result) = 0;
		virtual void OnSymlink(
			std::string_view linkpath, int32_t result, PathQueryTarget target) = 0;

		virtual void OnStat(
			std::string_view pathname,
			bool followSymlinks,
			int32_t result,
			int32_t error,
			PathQueryTarget target) = 0;
		virtual void OnAccess(
			std::string_view pathname,
			bool followSymlinks,
			int32_t result,
			int32_t error,
			PathQueryTarget target) = 0;
		virtual void OnReadLink(
			std::string_view pathname, int32_t result, int32_t error, PathQueryTarget target) = 0;
		virtual void OnUnlink(std::string_view pathname, int32_t result) = 0;
		virtual void OnTruncate(std::string_view path, int32_t result) = 0;
		virtual void OnUtime(std::string_view path, int32_t result, PathQueryTarget target) = 0;
		virtual void OnMknod(std::string_view path, int32_t result) = 0;
		virtual void OnBind(std::string_view path, int32_t result) = 0;

		// ProcessApi
		virtual void OnClone(int32_t result) = 0;
		virtual void OnClone3(int32_t result) = 0;
		virtual void OnExecve(std::string_view file, int32_t result) = 0;
		virtual void OnExecveAt(std::string_view file, int32_t result) = 0;
		virtual void OnFork(int32_t result) = 0;
		virtual void OnVFork(int32_t result) = 0;
	};
}
