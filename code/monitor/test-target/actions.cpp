// <copyright file="actions.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// What the test program can do. Each function is one small behaviour that a test
// of the process monitor runs and checks.

module;

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#if defined(__linux__)
#include <fcntl.h>
#include <linux/openat2.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/un.h>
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

	/// <summary>
	/// Tell the test that what the monitor saw up to here was this program being
	/// started, by asking about a name the test knows
	/// </summary>
	export void Started() {
		Exists("soup-monitor-test-started");
	}

	// Tell the test that what the monitor sees from here is a program being started
	void Starting() {
		Exists("soup-monitor-test-starting");
	}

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
	/// Run a build of this program with another mode and wait for it
	/// </summary>
	export int RunProgram(
		const std::string &program, const char *mode, const char *argument) {
		Starting();
#if defined(__linux__)
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			execl(program.c_str(), program.c_str(), mode, argument, (char *)nullptr);
			_exit(126);
		}

		int status = 0;
		if (waitpid(child, &status, 0) != child)
			return Fail("waitpid failed");
		return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
#elif defined(_WIN32)
		auto command = "\"" + program + "\" " + mode + " \"" + argument + "\"";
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

	/// <summary>
	/// Run this program again with another mode and wait for it
	/// </summary>
	export int RunSelf(const char *mode, const char *argument) {
		return RunProgram(GetSelf(), mode, argument);
	}
}

#if defined(__linux__)
#include "linux/linux-actions.h"
#elif defined(_WIN32)
#include "windows/windows-actions.h"
#endif
