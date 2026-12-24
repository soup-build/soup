// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// The program that the monitor tests run under the monitor. The first argument
// selects what it does. Every mode is small on purpose: a test runs one mode and
// checks what the monitor reported for it.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#if defined(__linux__)
#include <fcntl.h>
#include <pthread.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#elif defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

namespace {
	int Fail(const std::string &message) {
		std::cerr << "monitor-test-target: " << message << std::endl;
		return 2;
	}

	// The longest a process that is left behind stays around when nothing ends it
	const int WaitForeverSeconds = 60;

#if defined(_WIN32)
	std::string GetSelf() {
		char path[MAX_PATH];
		auto length = GetModuleFileNameA(nullptr, path, MAX_PATH);
		return std::string(path, length);
	}
#endif

	/// <summary>
	/// Run this program again with another mode and wait for it
	/// </summary>
	int RunSelf(const char *self, const char *mode, const char *argument) {
#if defined(__linux__)
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			execl(self, self, mode, argument, (char *)nullptr);
			_exit(126);
		}

		int status = 0;
		if (waitpid(child, &status, 0) != child)
			return Fail("waitpid failed");
		return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#elif defined(_WIN32)
		(void)self;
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
	int BadPointers() {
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
	int LeaveBehind(int count) {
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

	const char *g_self = nullptr;

	void *ExecFromThread(void *) {
		execl(g_self, g_self, "wait-forever", (char *)nullptr);
		_exit(126);
	}

	/// <summary>
	/// Leave a process behind whose program was started by exec from a thread that
	/// is not the main thread
	/// </summary>
	int LeaveBehindThreadExec(const char *self) {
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
			g_self = self;
			pthread_t thread;
			pthread_create(&thread, nullptr, ExecFromThread, nullptr);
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
	int ChildrenExitEarly() {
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
	int LeaveBehind(int count) {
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
					nullptr,
					&startup,
					&process))
				return Fail("CreateProcess failed");
			std::cout << process.dwProcessId << std::endl;
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
		}

		return 0;
	}
#endif
}

int main(int argc, char **argv) {
	auto mode = std::string(argc > 1 ? argv[1] : "");
	auto argument = argc > 2 ? argv[2] : "";

	if (mode == "exit") {
		return std::atoi(argument);
	} else if (mode == "print") {
		std::cout << argument << std::flush;
		std::cerr << (argc > 3 ? argv[3] : "") << std::flush;
		return 0;
	} else if (mode == "flood") {
		// More than a pipe holds, on both streams
		auto line = std::string(1023, 'x') + "\n";
		auto count = std::atoi(argument);
		for (int i = 0; i < count; i++) {
			std::cout << line;
			std::cerr << line;
		}

		return 0;
	} else if (mode == "read") {
		auto file = std::ifstream(argument);
		return file.is_open() ? 0 : 1;
	} else if (mode == "write") {
		auto file = std::ofstream(argument);
		file << "content" << std::endl;
		return file.good() ? 0 : 1;
	} else if (mode == "delete") {
		return std::remove(argument) == 0 ? 0 : 1;
	} else if (mode == "spawn") {
		// spawn <mode> <argument>: do it in a child process
		if (argc < 4)
			return Fail("spawn needs a mode and an argument");
		return RunSelf(argv[0], argv[2], argv[3]);
	}

#if defined(__linux__) || defined(_WIN32)
	if (mode == "leave-behind") {
		return LeaveBehind(std::atoi(argument));
	} else if (mode == "wait-forever") {
		// Not for ever: a test that fails to end this process must not leave it around
#if defined(__linux__)
		sleep(WaitForeverSeconds);
#else
		Sleep(WaitForeverSeconds * 1000);
#endif
		return 0;
	}
#endif

#if defined(__linux__)
	if (mode == "bad-pointers") {
		return BadPointers();
	} else if (mode == "leave-behind-thread-exec") {
		return LeaveBehindThreadExec(argv[0]);
	} else if (mode == "children-exit-early") {
		return ChildrenExitEarly();
	}
#endif

	return Fail("unknown mode '" + mode + "'");
}
