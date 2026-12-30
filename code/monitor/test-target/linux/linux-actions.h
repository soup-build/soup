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
		} else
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
}
