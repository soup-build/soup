// <copyright file="actions.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// What the test program can do. Each function is one small behaviour that a test
// of the process monitor runs and checks.

module;

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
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
	/// Start a program that does not end with this one and print its id. The arguments
	/// are the ones after the name of the program.
	/// </summary>
	int StartDetached(
		const std::string &program, std::vector<std::string> arguments, bool isReadyAtStart) {
		// Built before the fork, the child should do as little as it can
		auto values = std::vector<char *>();
		values.push_back(const_cast<char *>(program.c_str()));
		for (auto &argument : arguments)
			values.push_back(argument.data());
		values.push_back(nullptr);

		int ready[2];
		if (pipe(ready) != 0)
			return Fail("pipe failed");
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			DetachFromOutput();
			close(ready[0]);

			// The program gets the write end as its stdin when it says itself that it
			// is ready
			if (isReadyAtStart)
				fcntl(ready[1], F_SETFD, FD_CLOEXEC);
			else if (dup2(ready[1], STDIN_FILENO) != STDIN_FILENO || close(ready[1]) != 0)
				_exit(126);
			execv(program.c_str(), values.data());
			_exit(126);
		}

		// The write end closes when the program has started, or when it closes it
		close(ready[1]);
		char byte;
		(void)!read(ready[0], &byte, 1);
		close(ready[0]);
		std::cout << child << std::endl;
		return 0;
	}

	/// <summary>
	/// Start another program that is still running when this one ends, and print its id
	/// </summary>
	export int LeaveBehindProgram(
		const std::string &program, const std::vector<std::string> &arguments) {
		return StartDetached(program, arguments, true);
	}

	/// <summary>
	/// Start processes that are still running when this one ends, and print their ids
	/// </summary>
	export int LeaveBehind(int count) {
		auto self = GetSelf();
		auto result = 0;
		for (int i = 0; i < count && result == 0; i++)
			result = LeaveBehindProgram(self, {"wait-forever"});
		return result;
	}

	/// <summary>
	/// Run this program again with a mode that closes its stdin when it is ready, and
	/// leave it behind
	/// </summary>
	export int LeaveBehindWhenReady(const std::string &mode) {
		return StartDetached(GetSelf(), {mode}, false);
	}

	/// <summary>
	/// Leave a copy of this process behind, it never starts a program of its own
	/// </summary>
	export int LeaveBehindFork() {
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			DetachFromOutput();
			sleep(WaitForeverSeconds);
			_exit(0);
		}

		std::cout << child << std::endl;
		return 0;
	}

	/// <summary>
	/// End while a child has not started its program yet
	/// </summary>
	export int LeaveBehindStarting(const char *program, int delayMilliseconds) {
		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			DetachFromOutput();
			if (delayMilliseconds > 0)
				usleep(delayMilliseconds * 1000);
			execl(program, program, "wait-forever", (char *)nullptr);
			_exit(126);
		}

		std::cout << child << std::endl;
		return 0;
	}

	void HandleSignal(int) {
	}

	/// <summary>
	/// Let SIGTERM end the process, but not before the child is gone: a thread takes no
	/// signal while it waits for the child of a vfork
	/// </summary>
	void *TakeSigtermLate(void *signals) {
		pthread_sigmask(SIG_UNBLOCK, (sigset_t *)signals, nullptr);
		if (vfork() == 0) {
			(void)!write(STDIN_FILENO, "x", 1);
			usleep(200 * 1000);
			_exit(0);
		}

		sleep(WaitForeverSeconds);
		return nullptr;
	}

	/// <summary>
	/// Stay around whatever SIGTERM does. "blocked-ends" ends by itself after a moment, and
	/// "blocked-one-thread" has another thread that takes the signal, which ends the process.
	/// </summary>
	export int WaitWithSignal(std::string_view disposition) {
		if (disposition == "ignored") {
			signal(SIGTERM, SIG_IGN);
		} else if (disposition == "caught") {
			signal(SIGTERM, HandleSignal);
		} else {
			static sigset_t signals;
			sigemptyset(&signals);
			sigaddset(&signals, SIGTERM);
			sigprocmask(SIG_BLOCK, &signals, nullptr);

			if (disposition == "blocked-one-thread") {
				pthread_t thread;
				if (pthread_create(&thread, nullptr, TakeSigtermLate, &signals) != 0)
					return Fail("pthread_create failed");
				sleep(WaitForeverSeconds);
				return 0;
			}
		}

		close(STDIN_FILENO);

		if (disposition == "blocked-ends") {
			usleep(500 * 1000);
			return 0;
		}

		// A handled signal ends the sleep early
		for (int i = 0; i < 2; i++)
			WaitForever();
		return 0;
	}

	void *WaitInThread(void *) {
		WaitForever();
		return nullptr;
	}

	/// <summary>
	/// Stay around with threads that may not have run yet when the signal comes
	/// </summary>
	export int WaitWithStartingThreads() {
		close(STDIN_FILENO);
		for (int i = 0; i < 7; i++) {
			pthread_t thread;
			if (pthread_create(&thread, nullptr, WaitInThread, nullptr) != 0)
				return Fail("pthread_create failed");
		}
		return WaitForever();
	}

	/// <summary>
	/// Block every signal the way the C library does while it starts a thread, which the
	/// function of the library does not allow. For the time in milliseconds, or for good.
	/// </summary>
	export int WaitWithAllSignalsBlocked(int milliseconds) {
		auto all = ~0ull;
		auto former = 0ull;
		if (syscall(SYS_rt_sigprocmask, SIG_BLOCK, &all, &former, sizeof(all)) != 0)
			return Fail("rt_sigprocmask failed");
		close(STDIN_FILENO);
		if (milliseconds > 0) {
			usleep(milliseconds * 1000);
			syscall(SYS_rt_sigprocmask, SIG_SETMASK, &former, nullptr, sizeof(former));
		}
		return WaitForever();
	}

	void *StayBusy(void *started) {
		pthread_barrier_wait((pthread_barrier_t *)started);
		auto end = std::chrono::steady_clock::now() + std::chrono::seconds(WaitForeverSeconds);
		while (std::chrono::steady_clock::now() < end) {
		}
		return nullptr;
	}

	/// <summary>
	/// Stay around with a second thread that is busy, both on one processor. The main thread
	/// takes a signal, but it then has to wait for the other one before it can act on it.
	/// </summary>
	export int WaitWithBusyThread() {
		cpu_set_t processors;
		if (sched_getaffinity(0, sizeof(processors), &processors) != 0)
			return Fail("sched_getaffinity failed");

		// Another one each time, the monitor can be on any of them and that hides the race
		auto skip = getpid() % CPU_COUNT(&processors);
		auto processor = 0;
		while (!CPU_ISSET(processor, &processors) || skip-- > 0)
			processor++;
		CPU_ZERO(&processors);
		CPU_SET(processor, &processors);
		if (sched_setaffinity(0, sizeof(processors), &processors) != 0)
			return Fail("sched_setaffinity failed");

		static pthread_barrier_t started;
		pthread_barrier_init(&started, nullptr, 2);
		pthread_t thread;
		if (pthread_create(&thread, nullptr, StayBusy, &started) != 0)
			return Fail("pthread_create failed");

		// The signal has to find the main thread asleep
		pthread_barrier_wait(&started);
		close(STDIN_FILENO);
		return WaitForever();
	}

	/// <summary>
	/// Start this program again with a mode, send it a signal and end without waiting
	/// for it
	/// </summary>
	export int KillChild(const std::string &mode, int signal) {
		auto isReadyAtStart = mode == "wait-forever";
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
			if (isReadyAtStart)
				fcntl(ready[1], F_SETFD, FD_CLOEXEC);
			else if (dup2(ready[1], STDIN_FILENO) != STDIN_FILENO || close(ready[1]) != 0)
				_exit(126);
			execl(self.c_str(), self.c_str(), mode.c_str(), (char *)nullptr);
			_exit(126);
		}

		close(ready[1]);
		char byte;
		(void)!read(ready[0], &byte, 1);

		// The id first, nothing may come between the signal and the end
		std::cout << child << std::endl;
		kill(child, signal);
		_exit(0);
	}

	/// <summary>
	/// Send a signal to a child that has not started its program yet, and end without
	/// waiting for it. The child has a handler for the signal from this process and holds
	/// the signal back for a moment, the way a shell does, unless the handler is "none".
	/// The handler ends the child or returns.
	/// </summary>
	export int KillStartingChild(int signal, std::string_view handler) {
		auto self = GetSelf();
		sigset_t signals;
		sigemptyset(&signals);
		sigaddset(&signals, signal);
		if (handler != "none") {
			::signal(signal, handler == "ends" ? [](int) { _exit(0); } : HandleSignal);
			sigprocmask(SIG_BLOCK, &signals, nullptr);
		}

		auto child = fork();
		if (child < 0)
			return Fail("fork failed");
		if (child == 0) {
			DetachFromOutput();
			if (handler != "none") {
				usleep(20 * 1000);
				sigprocmask(SIG_UNBLOCK, &signals, nullptr);
			}
			execl(self.c_str(), self.c_str(), "wait-forever", (char *)nullptr);
			_exit(126);
		}

		std::cout << child << std::endl;
		kill(child, signal);
		_exit(0);
	}

	/// <summary>
	/// Stay around without letting the monitor see the executable
	/// </summary>
	export int WaitNonDumpable() {
		prctl(PR_SET_DUMPABLE, 0);
		close(STDIN_FILENO);
		return WaitForever();
	}

	/// <summary>
	/// Leave a program behind whose file is deleted while it runs
	/// </summary>
	export int LeaveBehindDeletedProgram(const char *program) {
		auto result = LeaveBehindProgram(program, {"wait-forever"});
		return result == 0 && unlink(program) != 0 ? Fail("unlink failed") : result;
	}

	void *WaitForMainThread(void *mainThread) {
		pthread_join(*(pthread_t *)mainThread, nullptr);
		close(STDIN_FILENO);
		sleep(WaitForeverSeconds);
		_exit(0);
	}

	/// <summary>
	/// Stay around in another thread after the main thread has ended
	/// </summary>
	export int WaitWithoutMainThread() {
		static auto mainThread = pthread_self();
		pthread_t thread;
		if (pthread_create(&thread, nullptr, WaitForMainThread, &mainThread) != 0)
			return Fail("pthread_create failed");
		pthread_exit(nullptr);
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
	/// Start a program that does not end with this one
	/// </summary>
	int StartDetached(
		const std::string &program, const std::vector<std::string> &arguments, DWORD &processId) {
		// Not the working directory of the operation: a directory cannot be removed
		// while it is the working directory of a process
		char systemDirectory[MAX_PATH];
		if (GetSystemDirectoryA(systemDirectory, MAX_PATH) == 0)
			return Fail("GetSystemDirectory failed");

		auto command = "\"" + program + "\"";
		for (auto &argument : arguments)
			command += " \"" + argument + "\"";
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
		processId = process.dwProcessId;
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
		return 0;
	}

	/// <summary>
	/// Start another program that is still running when this one ends, and print its id
	/// </summary>
	export int LeaveBehindProgram(
		const std::string &program, const std::vector<std::string> &arguments) {
		DWORD processId = 0;
		auto result = StartDetached(program, arguments, processId);
		if (result == 0)
			std::cout << processId << std::endl;
		return result;
	}

	/// <summary>
	/// Start processes that are still running when this one ends, and print their ids
	/// </summary>
	export int LeaveBehind(int count) {
		auto result = 0;
		for (int i = 0; i < count && result == 0; i++)
			result = LeaveBehindProgram(GetSelf(), {"wait-forever"});
		return result;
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

#if defined(__linux__) || defined(_WIN32)
	/// <summary>
	/// Start processes one after the other and add the id of each to the file
	/// </summary>
	export int KeepStartingProcesses(int count, const char *path) {
		auto self = GetSelf();
		auto file = std::ofstream(path, std::ios::app);
		auto isStarted = true;
		for (int i = 0; i < count && isStarted; i++) {
#if defined(__linux__)
			auto processId = fork();
			if (processId == 0) {
				execl(self.c_str(), self.c_str(), "wait-forever", (char *)nullptr);
				_exit(126);
			}
			isStarted = processId > 0;
#elif defined(_WIN32)
			DWORD processId = 0;
			isStarted = StartDetached(self, {"wait-forever"}, processId) == 0;
#endif
			// One write for each line, so the last one is complete or not there
			if (isStarted)
				file << std::to_string(processId) + "\n" << std::flush;
		}

		return WaitForever();
	}

	/// <summary>
	/// Leave a process behind that is still starting others when this one ends
	/// </summary>
	export int LeaveBehindStarter(int count, const char *path) {
		auto result = LeaveBehindProgram(GetSelf(), {"keep-starting", std::to_string(count), path});

		// On a busy machine it can take a while before the first one is there
		auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		auto firstId = std::string();
		while (result == 0 && !std::getline(std::ifstream(path), firstId)) {
			if (std::chrono::steady_clock::now() > giveUp)
				return Fail("The starter has not started a process");
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(100));
		return result;
	}
#endif
}
