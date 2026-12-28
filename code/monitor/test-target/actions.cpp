// <copyright file="actions.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// What the test program can do. Each function is one small behaviour that a test
// of the process monitor runs and checks.

module;

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>

#if defined(__linux__)
#include <fcntl.h>
#include <pthread.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#elif defined(_WIN32)
#define NOMINMAX
#include <crtdbg.h>
#include <fcntl.h>
#include <io.h>
#include <windows.h>

// The actions have these names
#ifdef DeleteFile
#undef DeleteFile
#endif
#endif

export module Monitor.TestTarget;

namespace Monitor::TestTarget {
	export int Fail(const std::string &message) {
		std::cerr << "monitor-test-target: " << message << std::endl;
		return 2;
	}

	// The longest a process that is left behind stays around when nothing ends it
	const int WaitForeverSeconds = 60;

	/// <summary>
	/// A program that ends on an error must end, not wait for someone to close a
	/// dialog: the monitor waits for this program without a time limit.
	/// </summary>
	export void DisableErrorDialogs() {
#if defined(_WIN32)
		SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
		_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#if defined(_DEBUG)
		_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
		_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
#endif
	}

	/// <summary>
	/// The path of this program
	/// </summary>
	std::string GetSelf() {
#if defined(__linux__)
		char path[4096];
		auto length = readlink("/proc/self/exe", path, sizeof(path));
		return std::string(path, length > 0 ? (size_t)length : 0);
#elif defined(_WIN32)
		char path[MAX_PATH];
		auto length = GetModuleFileNameA(nullptr, path, MAX_PATH);
		return std::string(path, length);
#else
		return std::string();
#endif
	}

	/// <summary>
	/// Write the texts to stdout and stderr
	/// </summary>
	export int Print(const char *output, const char *error) {
		std::cout << output << std::flush;
		std::cerr << error << std::flush;
		return 0;
	}

	/// <summary>
	/// Write lines of 1024 bytes to both streams, more than a pipe holds
	/// </summary>
	export int Flood(int count) {
#if defined(_WIN32)
		// Write the bytes as they are, text mode would turn every \n into \r\n
		_setmode(_fileno(stdout), _O_BINARY);
		_setmode(_fileno(stderr), _O_BINARY);
#endif
		auto line = std::string(1023, 'x') + "\n";
		for (int i = 0; i < count; i++) {
			std::cout << line;
			std::cerr << line;
		}

		return 0;
	}

	export int ReadFile(const char *path) {
		auto file = std::ifstream(path);
		return file.is_open() ? 0 : 1;
	}

	// Ask whether a path exists without opening it
	export int Exists(const char *path) {
		auto error = std::error_code();
		return std::filesystem::exists(path, error) ? 0 : 1;
	}

#if defined(__linux__)
	// Give a file a second name and ask about that name
	export int LinkThenExists(const char *path, const char *linkPath) {
		return link(path, linkPath) == 0 ? Exists(linkPath) : 1;
	}

	// Ask about a path after making the memory of this process unreadable to the
	// monitor
	export int NonDumpableExists(const char *path) {
		prctl(PR_SET_DUMPABLE, 0);
		return Exists(path);
	}

	// Make a symbolic link and ask about it
	export int SymlinkThenExists(const char *target, const char *linkPath) {
		return symlink(target, linkPath) == 0 ? Exists(linkPath) : 1;
	}

	// Make one system call directly, the C library picks different calls for the
	// same function from one version to the next
	export int SystemCall(std::string_view call, const char *path, const char *secondPath) {
		struct stat status;
		struct statx extendedStatus;
		char buffer[4096];
		long result = -1;
		auto isKnown = true;
		if (call == "stat")
			result = syscall(SYS_stat, path, &status);
		else if (call == "lstat")
			result = syscall(SYS_lstat, path, &status);
		else if (call == "newfstatat")
			result = syscall(SYS_newfstatat, AT_FDCWD, path, &status, AT_SYMLINK_NOFOLLOW);
		else if (call == "statx")
			result = syscall(SYS_statx, AT_FDCWD, path, 0, STATX_BASIC_STATS, &extendedStatus);
		else if (call == "faccessat")
			result = syscall(SYS_faccessat, AT_FDCWD, path, F_OK);
		else if (call == "faccessat2")
			result = syscall(SYS_faccessat2, AT_FDCWD, path, F_OK, 0);
		else if (call == "readlinkat")
			result = syscall(SYS_readlinkat, AT_FDCWD, path, buffer, sizeof(buffer));
		else if (call == "linkat")
			result = syscall(SYS_linkat, AT_FDCWD, path, AT_FDCWD, secondPath, 0);
		else if (call == "symlinkat")
			result = syscall(SYS_symlinkat, path, AT_FDCWD, secondPath);
		else
			isKnown = false;

		return !isKnown ? Fail("unknown system call") : result != -1 ? 0 : 1;
	}

	export int Access(const char *path) {
		return access(path, F_OK) == 0 ? 0 : 1;
	}

	export int ReadLink(const char *path) {
		char target[4096];
		return readlink(path, target, sizeof(target)) != -1 ? 0 : 1;
	}
#elif defined(_WIN32)
	/// <summary>
	/// How to open a file, from words separated by commas. An existing file is
	/// opened unless a word says otherwise.
	/// </summary>
	struct OpenOptions {
		DWORD Access = 0;
		DWORD Disposition = OPEN_EXISTING;
		DWORD Flags = 0;
		bool IsKnown = true;

		explicit OpenOptions(std::string_view words) {
			while (!words.empty()) {
				auto end = words.find(',');
				auto word = words.substr(0, end);
				words = end == std::string_view::npos ? "" : words.substr(end + 1);
				if (word == "read")
					Access |= GENERIC_READ;
				else if (word == "write")
					Access |= GENERIC_WRITE;
				else if (word == "all")
					Access |= GENERIC_ALL;
				else if (word == "write-data")
					Access |= FILE_WRITE_DATA;
				else if (word == "append-data")
					Access |= FILE_APPEND_DATA;
				else if (word == "delete")
					Access |= DELETE;
				else if (word == "create")
					Disposition = CREATE_ALWAYS;
				else if (word == "directory")
					Flags |= FILE_FLAG_BACKUP_SEMANTICS;
				else if (word == "delete-on-close")
					Flags |= FILE_FLAG_DELETE_ON_CLOSE;
				else
					IsKnown = false;
			}
		}
	};

	/// <summary>
	/// A transaction for the calls that need one. The functions are looked up, so
	/// the program does not depend on the library when it starts.
	/// </summary>
	class Transaction {
	public:
		Transaction() {
			auto library = LoadLibraryA("ktmw32.dll");
			if (library == nullptr)
				return;
			auto create = (CreateFunction)GetProcAddress(library, "CreateTransaction");
			m_commit = (CommitFunction)GetProcAddress(library, "CommitTransaction");
			if (create != nullptr && m_commit != nullptr)
				m_handle = create(nullptr, nullptr, 0, 0, 0, 0, nullptr);
		}

		~Transaction() {
			if (IsOpen())
				CloseHandle(m_handle);
		}

		bool IsOpen() const {
			return m_handle != INVALID_HANDLE_VALUE;
		}

		HANDLE Get() const {
			return m_handle;
		}

		bool Commit() {
			return m_commit(m_handle);
		}

	private:
		using CreateFunction =
			HANDLE(WINAPI *)(LPSECURITY_ATTRIBUTES, LPGUID, DWORD, DWORD, DWORD, DWORD, LPWSTR);
		using CommitFunction = BOOL(WINAPI *)(HANDLE);

		HANDLE m_handle = INVALID_HANDLE_VALUE;
		CommitFunction m_commit = nullptr;
	};

	// Close what a call opened. A call that failed keeps its error.
	bool CloseOpened(HANDLE file) {
		return file != INVALID_HANDLE_VALUE && CloseHandle(file);
	}

	// Read all entries of a search. A search that failed keeps its error.
	template <typename TNext, typename TData>
	bool ReadEntries(HANDLE search, TNext next, TData &data) {
		if (search == INVALID_HANDLE_VALUE)
			return false;
		while (next(search, &data)) {
		}

		return FindClose(search);
	}

	// Read the entries of a directory through a handle, without a search
	bool ReadEntriesByHandle(const wchar_t *path) {
		auto directory = CreateFileW(
			path,
			FILE_LIST_DIRECTORY,
			FILE_SHARE_READ,
			nullptr,
			OPEN_EXISTING,
			FILE_FLAG_BACKUP_SEMANTICS,
			nullptr);
		if (directory == INVALID_HANDLE_VALUE)
			return false;
		alignas(FILE_ID_BOTH_DIR_INFO) char buffer[4096];
		auto isRead = GetFileInformationByHandleEx(
			directory, FileIdBothDirectoryInfo, buffer, sizeof(buffer));
		return CloseHandle(directory) && isRead;
	}

	/// <summary>
	/// Make one Windows call directly, the C++ runtime only uses some of them and
	/// picks which. The second argument is another path, or how to open the file.
	/// Prints the error code of a call that failed.
	/// </summary>
	export int WindowsCall(std::string_view call, const char *path, const char *second) {
		auto widePathValue = std::filesystem::path(path).wstring();
		auto wideSecondValue = std::filesystem::path(second).wstring();
		auto widePath = widePathValue.c_str();
		auto wideSecond = wideSecondValue.c_str();
		const DWORD Share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
		const DWORD Normal = FILE_ATTRIBUTE_NORMAL;
		WIN32_FILE_ATTRIBUTE_DATA attributes;
		WIN32_FIND_DATAA find;
		WIN32_FIND_DATAW wideFind;

		auto isOpen = call.starts_with("CreateFile");
		auto options = OpenOptions(isOpen ? second : "");
		if (!options.IsKnown)
			return Fail("unknown way to open a file");

		auto isTransacted = call.find("Transacted") != std::string_view::npos;
		auto transaction = std::optional<Transaction>();
		HANDLE handle = nullptr;
		if (isTransacted) {
			transaction.emplace();
			if (!transaction->IsOpen())
				return Fail("CreateTransaction failed");
			handle = transaction->Get();
		}

		auto result = false;
		if (call == "CreateDirectoryA")
			result = CreateDirectoryA(path, nullptr);
		else if (call == "CreateDirectoryW")
			result = CreateDirectoryW(widePath, nullptr);
		else if (call == "CreateDirectoryExA")
			result = CreateDirectoryExA(second, path, nullptr);
		else if (call == "CreateDirectoryExW")
			result = CreateDirectoryExW(wideSecond, widePath, nullptr);
		else if (call == "CreateDirectoryTransactedA")
			result = CreateDirectoryTransactedA(nullptr, path, nullptr, handle);
		else if (call == "CreateDirectoryTransactedW")
			result = CreateDirectoryTransactedW(nullptr, widePath, nullptr, handle);
		else if (call == "RemoveDirectoryA")
			result = RemoveDirectoryA(path);
		else if (call == "RemoveDirectoryW")
			result = RemoveDirectoryW(widePath);
		else if (call == "RemoveDirectoryTransactedA")
			result = RemoveDirectoryTransactedA(path, handle);
		else if (call == "RemoveDirectoryTransactedW")
			result = RemoveDirectoryTransactedW(widePath, handle);
		else if (call == "DeleteFileA")
			result = DeleteFileA(path);
		else if (call == "DeleteFileW")
			result = DeleteFileW(widePath);
		else if (call == "DeleteFileTransactedA")
			result = DeleteFileTransactedA(path, handle);
		else if (call == "DeleteFileTransactedW")
			result = DeleteFileTransactedW(widePath, handle);
		else if (call == "CopyFileA")
			result = CopyFileA(path, second, FALSE);
		else if (call == "CopyFileW")
			result = CopyFileW(widePath, wideSecond, FALSE);
		else if (call == "CopyFileExA")
			result = CopyFileExA(path, second, nullptr, nullptr, nullptr, 0);
		else if (call == "CopyFileExW")
			result = CopyFileExW(widePath, wideSecond, nullptr, nullptr, nullptr, 0);
		else if (call == "CopyFileTransactedA")
			result = CopyFileTransactedA(path, second, nullptr, nullptr, nullptr, 0, handle);
		else if (call == "CopyFileTransactedW")
			result =
				CopyFileTransactedW(widePath, wideSecond, nullptr, nullptr, nullptr, 0, handle);
		else if (call == "CopyFile2")
			result = SUCCEEDED(CopyFile2(widePath, wideSecond, nullptr));
		else if (call == "GetFileAttributesA")
			result = GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
		else if (call == "GetFileAttributesW")
			result = GetFileAttributesW(widePath) != INVALID_FILE_ATTRIBUTES;
		else if (call == "GetFileAttributesExA")
			result = GetFileAttributesExA(path, GetFileExInfoStandard, &attributes);
		else if (call == "GetFileAttributesExW")
			result = GetFileAttributesExW(widePath, GetFileExInfoStandard, &attributes);
		else if (call == "GetFileAttributesTransactedA")
			result =
				GetFileAttributesTransactedA(path, GetFileExInfoStandard, &attributes, handle);
		else if (call == "GetFileAttributesTransactedW")
			result =
				GetFileAttributesTransactedW(widePath, GetFileExInfoStandard, &attributes, handle);
		else if (call == "SetFileAttributesA")
			result = SetFileAttributesA(path, Normal);
		else if (call == "SetFileAttributesW")
			result = SetFileAttributesW(widePath, Normal);
		else if (call == "SetFileAttributesTransactedA")
			result = SetFileAttributesTransactedA(path, Normal, handle);
		else if (call == "SetFileAttributesTransactedW")
			result = SetFileAttributesTransactedW(widePath, Normal, handle);
		else if (call == "CreateFileA")
			result = CloseOpened(CreateFileA(
				path, options.Access, Share, nullptr, options.Disposition, options.Flags, nullptr));
		else if (call == "CreateFileW")
			result = CloseOpened(CreateFileW(
				widePath,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr));
		else if (call == "CreateFile2") {
			CREATEFILE2_EXTENDED_PARAMETERS parameters = {};
			parameters.dwSize = sizeof(parameters);
			parameters.dwFileAttributes = Normal;
			parameters.dwFileFlags = options.Flags;
			result = CloseOpened(
				CreateFile2(widePath, options.Access, Share, options.Disposition, &parameters));
		} else if (call == "CreateFileTransactedA")
			result = CloseOpened(CreateFileTransactedA(
				path,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr,
				handle,
				nullptr,
				nullptr));
		else if (call == "CreateFileTransactedW")
			result = CloseOpened(CreateFileTransactedW(
				widePath,
				options.Access,
				Share,
				nullptr,
				options.Disposition,
				options.Flags,
				nullptr,
				handle,
				nullptr,
				nullptr));
		else if (call == "MoveFileA")
			result = MoveFileA(path, second);
		else if (call == "MoveFileW")
			result = MoveFileW(widePath, wideSecond);
		else if (call == "MoveFileExA")
			result = MoveFileExA(path, second, 0);
		else if (call == "MoveFileExW")
			result = MoveFileExW(widePath, wideSecond, 0);
		else if (call == "MoveFileWithProgressA")
			result = MoveFileWithProgressA(path, second, nullptr, nullptr, 0);
		else if (call == "MoveFileWithProgressW")
			result = MoveFileWithProgressW(widePath, wideSecond, nullptr, nullptr, 0);
		else if (call == "MoveFileTransactedA")
			result = MoveFileTransactedA(path, second, nullptr, nullptr, 0, handle);
		else if (call == "MoveFileTransactedW")
			result = MoveFileTransactedW(widePath, wideSecond, nullptr, nullptr, 0, handle);
		else if (call == "GetFileSecurityA") {
			// No room for the answer
			DWORD needed = 0;
			result = GetFileSecurityA(path, OWNER_SECURITY_INFORMATION, nullptr, 0, &needed);
		} else if (call == "FindFirstFileA")
			result = ReadEntries(FindFirstFileA(path, &find), FindNextFileA, find);
		else if (call == "FindFirstFileW")
			result = ReadEntries(FindFirstFileW(widePath, &wideFind), FindNextFileW, wideFind);
		else if (call == "FindFirstFileExA")
			result = ReadEntries(
				FindFirstFileExA(
					path, FindExInfoStandard, &find, FindExSearchNameMatch, nullptr, 0),
				FindNextFileA,
				find);
		else if (call == "FindFirstFileExW")
			result = ReadEntries(
				FindFirstFileExW(
					widePath, FindExInfoStandard, &wideFind, FindExSearchNameMatch, nullptr, 0),
				FindNextFileW,
				wideFind);
		else if (call == "FindFirstFileTransactedA")
			result = ReadEntries(
				FindFirstFileTransactedA(
					path, FindExInfoStandard, &find, FindExSearchNameMatch, nullptr, 0, handle),
				FindNextFileA,
				find);
		else if (call == "FindFirstFileTransactedW")
			result = ReadEntries(
				FindFirstFileTransactedW(
					widePath,
					FindExInfoStandard,
					&wideFind,
					FindExSearchNameMatch,
					nullptr,
					0,
					handle),
				FindNextFileW,
				wideFind);
		else if (call == "GetFileInformationByHandleEx")
			result = ReadEntriesByHandle(widePath);
		else
			return Fail("unknown Windows call");

		if (!result) {
			std::cout << GetLastError() << std::flush;
			return 1;
		}

		return !isTransacted || transaction->Commit() ? 0 : Fail("CommitTransaction failed");
	}
#endif

	export int WriteFile(const char *path) {
		auto file = std::ofstream(path);
		file << "content" << std::endl;
		return file.good() ? 0 : 1;
	}

	// Ask about a file and then write it
	export int ExistsThenWrite(const char *path) {
		Exists(path);
		return WriteFile(path);
	}

	// Write a file and then ask about it
	export int WriteThenExists(const char *path) {
		auto result = WriteFile(path);
		return result == 0 ? Exists(path) : result;
	}

	export int DeleteFile(const char *path) {
		return std::remove(path) == 0 ? 0 : 1;
	}

	/// <summary>
	/// Stay around like a process that was left behind. Not for ever: a test that
	/// fails to end this process must not leave it on the machine.
	/// </summary>
	export int WaitForever() {
#if defined(__linux__)
		sleep(WaitForeverSeconds);
#elif defined(_WIN32)
		Sleep(WaitForeverSeconds * 1000);
#endif
		return 0;
	}

	/// <summary>
	/// Run this program again with another mode and wait for it
	/// </summary>
	export int RunSelf(const char *mode, const char *argument) {
#if defined(__linux__)
		auto self = GetSelf();
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			execl(self.c_str(), self.c_str(), mode, argument, (char *)nullptr);
			_exit(126);
		}

		int status = 0;
		if (waitpid(child, &status, 0) != child)
			return Fail("waitpid failed");
		return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#elif defined(_WIN32)
		auto command = "\"" + GetSelf() + "\" " + mode + " \"" + argument + "\"";
		STARTUPINFOA startup = {};
		startup.cb = sizeof(startup);
		PROCESS_INFORMATION process = {};
		if (!CreateProcessA(
				nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process))
			return Fail("CreateProcess failed");
		WaitForSingleObject(process.hProcess, INFINITE);
		DWORD exitCode = 0;
		GetExitCodeProcess(process.hProcess, &exitCode);
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return (int)exitCode;
#else
		return Fail("spawn is not supported on this platform");
#endif
	}

#if defined(__linux__)
	/// <summary>
	/// Let go of the output pipes, a process that keeps them open is waited for
	/// </summary>
	void DetachFromOutput() {
		close(STDIN_FILENO);
		close(STDOUT_FILENO);
		close(STDERR_FILENO);
		setsid();
	}

	/// <summary>
	/// Pass pointers that cannot be read to the calls that the monitor traces. Every
	/// call has to fail with EFAULT, the program itself is correct.
	/// </summary>
	export int BadPointers() {
		auto bad = (const char *)16;
		long results[] = {
			syscall(SYS_open, bad, O_RDONLY),
			syscall(SYS_openat, AT_FDCWD, bad, O_RDONLY),
			syscall(SYS_creat, bad, 0644),
			syscall(SYS_unlink, bad),
			syscall(SYS_unlinkat, AT_FDCWD, bad, 0),
			syscall(SYS_mkdir, bad, 0755),
			syscall(SYS_mkdirat, AT_FDCWD, bad, 0755),
			syscall(SYS_rmdir, bad),
			syscall(SYS_rename, bad, bad),
			syscall(SYS_renameat, AT_FDCWD, bad, AT_FDCWD, bad),
			syscall(SYS_link, bad, bad),
			syscall(SYS_linkat, AT_FDCWD, bad, AT_FDCWD, bad, 0),
			syscall(SYS_symlink, bad, bad),
			syscall(SYS_symlinkat, bad, AT_FDCWD, bad),
		};
		for (auto result : results) {
			if (result != -1)
				return Fail("a call with a bad pointer did not fail");
		}

#ifdef SYS_openat2
		// A valid path with an unreadable open_how
		if (syscall(SYS_openat2, AT_FDCWD, "/", bad, 24) != -1)
			return Fail("openat2 with a bad pointer did not fail");
#endif

		return 0;
	}

	/// <summary>
	/// Start processes that are still running when this one ends, and print their ids
	/// </summary>
	export int LeaveBehind(int count) {
		for (int i = 0; i < count; i++) {
			int ready[2];
			if (pipe(ready) != 0)
				return Fail("pipe failed");
			auto child = fork();
			if (child < 0)
				return Fail("fork failed");
			if (child == 0) {
				DetachFromOutput();
				close(ready[0]);
				close(ready[1]);
				sleep(WaitForeverSeconds);
				_exit(0);
			}

			// The child has detached when its end of the pipe is closed
			close(ready[1]);
			char byte;
			(void)!read(ready[0], &byte, 1);
			close(ready[0]);
			std::cout << child << std::endl;
		}

		return 0;
	}

	void *ExecFromThread(void *self) {
		auto path = (const char *)self;
		execl(path, path, "wait-forever", (char *)nullptr);
		_exit(126);
	}

	/// <summary>
	/// Leave a process behind whose program was started by exec from a thread that
	/// is not the main thread
	/// </summary>
	export int LeaveBehindThreadExec() {
		// Read before the fork, the child should do as little as it can
		auto self = GetSelf();
		int ready[2];
		if (pipe(ready) != 0)
			return Fail("pipe failed");
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			DetachFromOutput();
			close(ready[0]);
			fcntl(ready[1], F_SETFD, FD_CLOEXEC);
			pthread_t thread;
			pthread_create(&thread, nullptr, ExecFromThread, (void *)self.c_str());
			sleep(WaitForeverSeconds);
			_exit(0);
		}

		// The write end closes when the new program has replaced the child
		close(ready[1]);
		char byte;
		(void)!read(ready[0], &byte, 1);
		close(ready[0]);
		std::cout << child << std::endl;
		return 0;
	}

	/// <summary>
	/// Children that have ended by themselves when this process ends. This process
	/// does not collect them, it only waits until the last one has let go of a pipe,
	/// which the kernel does after the exit of a task was announced to the monitor.
	/// </summary>
	export int ChildrenExitEarly() {
		int done[2];
		if (pipe(done) != 0)
			return Fail("pipe failed");
		for (int i = 0; i < 8; i++) {
			auto child = fork();
			if (child < 0)
				return Fail("fork failed");
			if (child == 0)
				_exit(0);
		}

		close(done[1]);
		char byte;
		(void)!read(done[0], &byte, 1);
		return 0;
	}
#elif defined(_WIN32)
	/// <summary>
	/// Start processes that are still running when this one ends, and print their ids
	/// </summary>
	export int LeaveBehind(int count) {
		// Not the working directory of the operation: a directory cannot be removed
		// while it is the working directory of a process
		char systemDirectory[MAX_PATH];
		if (GetSystemDirectoryA(systemDirectory, MAX_PATH) == 0)
			return Fail("GetSystemDirectory failed");

		for (int i = 0; i < count; i++) {
			auto command = "\"" + GetSelf() + "\" wait-forever";
			STARTUPINFOA startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};

			// No handle is inherited: a process that holds the output pipes is waited for
			if (!CreateProcessA(
					nullptr,
					command.data(),
					nullptr,
					nullptr,
					FALSE,
					DETACHED_PROCESS,
					nullptr,
					systemDirectory,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			std::cout << process.dwProcessId << std::endl;
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
		}

		return 0;
	}

	/// <summary>
	/// Children that have ended by themselves when this process ends
	/// </summary>
	export int ChildrenExitEarly() {
		const int Count = 8;
		HANDLE children[Count];
		for (int i = 0; i < Count; i++) {
			auto command = "\"" + GetSelf() + "\" exit 0";
			STARTUPINFOA startup = {};
			startup.cb = sizeof(startup);
			PROCESS_INFORMATION process = {};
			if (!CreateProcessA(
					nullptr,
					command.data(),
					nullptr,
					nullptr,
					FALSE,
					0,
					nullptr,
					nullptr,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			CloseHandle(process.hThread);
			children[i] = process.hProcess;
		}

		auto waitResult = WaitForMultipleObjects(Count, children, TRUE, INFINITE);
		for (auto child : children)
			CloseHandle(child);
		if (waitResult == WAIT_FAILED)
			return Fail("WaitForMultipleObjects failed");
		return 0;
	}
#endif
}
