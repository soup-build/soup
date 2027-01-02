// <copyright file="linux-actions.h" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

#pragma once

// What the test program can do on Linux only, or does in its own way there
namespace Monitor::TestTarget {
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

	// Open the directory a path is in, for a call that takes the name relative to it
	int OpenParent(const char *path) {
		auto parent = std::filesystem::path(path).parent_path();
		return open(parent.c_str(), O_RDONLY | O_DIRECTORY);
	}

	// Bind a unix socket to a path, or to the same name outside the file system
	long BindUnixSocket(const char *path, bool isAbstract) {
		struct sockaddr_un address = {};
		address.sun_family = AF_UNIX;
		auto name = address.sun_path + (isAbstract ? 1 : 0);
		auto size = std::string_view(path).size();
		long result = -1;
		if (size < sizeof(address.sun_path) - 1) {
			std::copy_n(path, size, name);
			auto length = offsetof(struct sockaddr_un, sun_path) + (isAbstract ? 1 : 0) + size;
			result = bind(
				socket(AF_UNIX, SOCK_STREAM, 0), (struct sockaddr *)&address, (socklen_t)length);
		}

		return result;
	}

	// Bind a socket that is not a unix socket
	long BindInternetSocket() {
		struct sockaddr_in address = {};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		return bind(socket(AF_INET, SOCK_STREAM, 0), (struct sockaddr *)&address, sizeof(address));
	}

	// Make one system call directly, the C library picks different calls for the
	// same function from one version to the next
	export int SystemCall(std::string_view call, const char *path, const char *secondPath) {
		struct stat status;
		struct statx extendedStatus;
		char buffer[4096];
		long result = -1;
		auto isKnown = true;
		auto name = std::filesystem::path(path).filename().string();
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
		else if (call == "getdents" || call == "getdents64" || call == "getdents64-any" ||
				 call == "mkdir-getdents64") {
			// Read the entries of a directory, that is made first when asked for
			result = call == "mkdir-getdents64" ? syscall(SYS_mkdir, path, 0700) : 0;
			if (result != -1) {
				auto flags = call == "getdents64-any" ? O_RDONLY : O_RDONLY | O_DIRECTORY;
				result = syscall(SYS_openat, AT_FDCWD, path, flags);
			}

			if (result != -1) {
				char entries[4096];
				auto listCall = call == "getdents" ? SYS_getdents : SYS_getdents64;
				result = syscall(listCall, result, entries, sizeof(entries));
			}
		} else if (call == "open")
			result = syscall(SYS_open, path, O_RDONLY);
		else if (call == "openat")
			result = syscall(SYS_openat, AT_FDCWD, path, O_RDONLY);
		else if (call == "openat2") {
			struct open_how how = {};
			how.flags = O_RDONLY;
			result = syscall(SYS_openat2, AT_FDCWD, path, &how, sizeof(how));
		} else if (call == "openat-read-write")
			result = syscall(SYS_openat, AT_FDCWD, path, O_RDWR);
		else if (call == "openat-write")
			result = syscall(SYS_openat, AT_FDCWD, path, O_WRONLY);
		else if (call == "openat-directory")
			result = syscall(SYS_openat, AT_FDCWD, path, O_RDONLY | O_DIRECTORY);
		else if (call == "openat-create-exclusive")
			result = syscall(SYS_openat, AT_FDCWD, path, O_RDWR | O_CREAT | O_EXCL, 0600);
		else if (call == "openat-unnamed")
			result = syscall(SYS_openat, AT_FDCWD, path, O_TMPFILE | O_RDWR, 0600);
		else if (call == "openat-unnamed-link") {
			// Make a file without a name and then give it one
			result = syscall(SYS_openat, AT_FDCWD, path, O_TMPFILE | O_RDWR, 0600);
			if (result != -1) {
				auto descriptorPath = std::string("/proc/self/fd/") + std::to_string(result);
				result = syscall(
					SYS_linkat,
					AT_FDCWD,
					descriptorPath.c_str(),
					AT_FDCWD,
					secondPath,
					AT_SYMLINK_FOLLOW);
			}
		} else if (call == "truncate")
			result = syscall(SYS_truncate, path, 0);
		else if (call == "utime")
			result = syscall(SYS_utime, path, nullptr);
		else if (call == "utimes")
			result = syscall(SYS_utimes, path, nullptr);
		else if (call == "utimensat")
			result = syscall(SYS_utimensat, OpenParent(path), name.c_str(), nullptr, 0);
		else if (call == "utimensat-descriptor") {
			// No path, the times of the open file are set
			result = syscall(SYS_openat, AT_FDCWD, path, O_RDONLY);
			if (result != -1)
				result = syscall(SYS_utimensat, result, nullptr, nullptr, 0);
		} else if (call == "futimesat")
			result = syscall(SYS_futimesat, OpenParent(path), name.c_str(), nullptr);
		else if (call == "mknod" || call == "mknod-unlink")
			result = syscall(SYS_mknod, path, S_IFIFO | 0600, 0);
		else if (call == "mknodat")
			result = syscall(SYS_mknodat, OpenParent(path), name.c_str(), S_IFIFO | 0600, 0);
		else if (call == "bind" || call == "bind-unlink")
			result = BindUnixSocket(path, false);
		else if (call == "bind-abstract")
			result = BindUnixSocket(path, true);
		else if (call == "bind-internet")
			result = BindInternetSocket();
		else if (call == "rename")
			result = syscall(SYS_rename, path, secondPath);
		else if (call == "renameat")
			result = syscall(SYS_renameat, AT_FDCWD, path, AT_FDCWD, secondPath);
		else if (call == "renameat2")
			result = syscall(SYS_renameat2, AT_FDCWD, path, AT_FDCWD, secondPath, 0);
		else if (call == "mkdir-rename-stat") {
			// Make a directory with a file in it, rename it and ask about the file
			auto file = std::string(path) + "/file.txt";
			auto renamedFile = std::string(secondPath) + "/file.txt";
			result = syscall(SYS_mkdir, path, 0700);
			if (result != -1)
				result = syscall(SYS_creat, file.c_str(), 0600);

			if (result != -1)
				result = syscall(SYS_rename, path, secondPath);

			if (result != -1)
				result = syscall(SYS_stat, renamedFile.c_str(), &status);
		} else
			isKnown = false;

		if (result != -1 && call.ends_with("-unlink"))
			result = syscall(SYS_unlink, path);

		return !isKnown ? Fail("unknown system call") : result != -1 ? 0 : 1;
	}

	export int Access(const char *path) {
		return access(path, F_OK) == 0 ? 0 : 1;
	}

	export int ReadLink(const char *path) {
		char target[4096];
		return readlink(path, target, sizeof(target)) != -1 ? 0 : 1;
	}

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
			syscall(SYS_truncate, bad, 0),
			syscall(SYS_utime, bad, nullptr),
			syscall(SYS_utimes, bad, nullptr),
			syscall(SYS_utimensat, AT_FDCWD, bad, nullptr, 0),
			syscall(SYS_futimesat, AT_FDCWD, bad, nullptr),
			syscall(SYS_mknod, bad, S_IFIFO | 0600, 0),
			syscall(SYS_mknodat, AT_FDCWD, bad, S_IFIFO | 0600, 0),
			syscall(SYS_bind, socket(AF_UNIX, SOCK_STREAM, 0), bad, sizeof(struct sockaddr_un)),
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
			Starting();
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

	/// <summary>
	/// Leave a process behind that is stopped when this one ends, and print its id
	/// </summary>
	export int LeaveBehindStopped() {
		auto error = std::string();
		auto child = fork();
		if (child < 0) {
			error = "fork failed";
		} else if (child == 0) {
			sleep(WaitForeverSeconds);
			_exit(0);
		} else {
			int status = 0;
			if (kill(child, SIGSTOP) != 0 || waitpid(child, &status, WUNTRACED) != child ||
				!WIFSTOPPED(status))
				error = "the child did not stop";
			std::cout << child << std::endl;
		}

		return error.empty() ? 0 : Fail(error);
	}

	// The state of a process the way /proc/<pid>/stat has it: pid (name) state ...
	char GetProcessState(pid_t processId) {
		auto file = std::ifstream(std::format("/proc/{}/stat", processId));
		auto content = std::string();
		std::getline(file, content);
		auto end = content.rfind(')');
		return end != std::string::npos && end + 2 < content.size() ? content[end + 2] : '?';
	}

	// Wait for a byte of the other process, but not for ever
	bool WaitForByte(int handle, int milliseconds) {
		struct pollfd descriptor = {handle, POLLIN, 0};
		char byte;
		return poll(&descriptor, 1, milliseconds) == 1 && read(handle, &byte, 1) == 1;
	}

	// The child that is stopped. It answers every byte with a byte, which shows
	// whether it runs.
	[[noreturn]] void AnswerBytes(int request[2], int answer[2]) {
		// A group of its own, with its parent outside of it. In a group with no parent
		// outside, which the group of a build may be, the kernel drops every stop
		// signal but SIGSTOP.
		setpgid(0, 0);
		close(request[1]);
		close(answer[0]);
		char byte;
		while (read(request[0], &byte, 1) == 1)
			(void)!write(answer[1], &byte, 1);
		_exit(0);
	}

	/// <summary>
	/// Stop a child with the signal and continue it. Checks that it stopped and ran
	/// on and that this process, its parent, was told of both.
	/// </summary>
	export int StopChild(std::string_view signalName) {
		int stopSignal = signalName == "SIGSTOP"   ? SIGSTOP
						 : signalName == "SIGTSTP" ? SIGTSTP
						 : signalName == "SIGTTIN" ? SIGTTIN
						 : signalName == "SIGTTOU" ? SIGTTOU
												   : 0;
		const int StartLimit = WaitForeverSeconds * 1000;

		// Long enough for a child that still runs to answer, and for its state to settle
		const int StoppedWait = 200;

		// A wait below that is never answered must not keep this program around
		alarm(WaitForeverSeconds);

		auto error = std::string();
		int request[2];
		int answer[2];
		pid_t child = -1;
		if (stopSignal == 0) {
			error = "unknown signal";
		} else if (pipe(request) != 0 || pipe(answer) != 0) {
			error = "pipe failed";
		} else if ((child = fork()) < 0) {
			error = "fork failed";
		} else if (child == 0) {
			AnswerBytes(request, answer);
		} else {
			close(request[0]);
			close(answer[1]);

			int status = 0;
			char byte = 0;
			char state = '?';
			if (write(request[1], &byte, 1) != 1 || !WaitForByte(answer[0], StartLimit)) {
				error = "the child did not start";
			} else if (kill(child, stopSignal) != 0 ||
					   waitpid(child, &status, WUNTRACED) != child || !WIFSTOPPED(status) ||
					   WSTOPSIG(status) != stopSignal) {
				error = "the parent was not told that the child stopped";
			} else if (write(request[1], &byte, 1) != 1 || WaitForByte(answer[0], StoppedWait)) {
				error = "the child ran after it was stopped";
			} else if ((state = GetProcessState(child)) != 'T' && state != 't') {
				error = std::format("the state of the stopped child is {}", state);
			} else if (kill(child, SIGCONT) != 0 || waitpid(child, &status, WCONTINUED) != child ||
					   !WIFCONTINUED(status)) {
				error = "the parent was not told that the child was continued";
			} else if (!WaitForByte(answer[0], StartLimit)) {
				error = "the child did not run on";
			}

			kill(child, SIGKILL);
			waitpid(child, &status, 0);
		}

		return error.empty() ? 0 : Fail(error);
	}
}
