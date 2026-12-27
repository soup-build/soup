// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// The program that the monitor tests run under the monitor. The first argument
// selects what it does, see actions.cpp. Every mode is small on purpose: a test
// runs one mode and checks what the monitor reported for it.

#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

import Monitor.TestTarget;

using namespace Monitor::TestTarget;

int main(int argc, char **argv) {
	DisableErrorDialogs();

	auto mode = std::string(argc > 1 ? argv[1] : "");
	auto argument = argc > 2 ? argv[2] : "";
	auto secondArgument = argc > 3 ? argv[3] : "";

	if (mode == "exit")
		return std::atoi(argument);
	if (mode == "print")
		return Print(argument, secondArgument);
	if (mode == "flood")
		return Flood(std::atoi(argument));
	if (mode == "read")
		return ReadFile(argument);
	if (mode == "exists")
		return Exists(argument);
	if (mode == "write")
		return WriteFile(argument);
	if (mode == "write-exists")
		return WriteThenExists(argument);
	if (mode == "exists-write")
		return ExistsThenWrite(argument);
	if (mode == "delete")
		return DeleteFile(argument);
	if (mode == "spawn")
		return RunSelf(argument, secondArgument);
	if (mode == "wait-forever")
		return WaitForever();

#if defined(__linux__) || defined(_WIN32)
	if (mode == "leave-behind")
		return LeaveBehind(std::atoi(argument));
	if (mode == "leave-behind-program")
		return LeaveBehindProgram(argument, {"wait-forever"});
	if (mode == "leave-behind-starter")
		return LeaveBehindStarter(std::atoi(argument), secondArgument);
	if (mode == "keep-starting")
		return KeepStartingProcesses(std::atoi(argument), secondArgument);
	if (mode == "children-exit-early")
		return ChildrenExitEarly();
#endif

#if defined(__linux__)
	if (mode == "link-exists")
		return LinkThenExists(argument, secondArgument);
	if (mode == "non-dumpable-exists")
		return NonDumpableExists(argument);
	if (mode == "symlink-exists")
		return SymlinkThenExists(argument, secondArgument);
	if (mode == "syscall")
		return SystemCall(argument, secondArgument, argc > 4 ? argv[4] : "");
	if (mode == "access")
		return Access(argument);
	if (mode == "readlink")
		return ReadLink(argument);
	if (mode == "bad-pointers")
		return BadPointers();
	if (mode == "leave-behind-deleted-program")
		return LeaveBehindDeletedProgram(argument);
	if (mode == "leave-behind-non-dumpable")
		return LeaveBehindWhenReady("wait-non-dumpable");
	if (mode == "wait-non-dumpable")
		return WaitNonDumpable();
	if (mode == "leave-behind-without-main-thread")
		return LeaveBehindWhenReady("wait-without-main-thread");
	if (mode == "wait-starting-threads")
		return WaitWithStartingThreads();
	if (mode == "wait-all-blocked")
		return WaitWithAllSignalsBlocked(0);
	if (mode == "wait-all-blocked-briefly")
		return WaitWithAllSignalsBlocked(50);
	if (mode == "wait-busy-thread")
		return WaitWithBusyThread();
	if (mode == "wait-without-main-thread")
		return WaitWithoutMainThread();
	if (mode == "leave-behind-fork")
		return LeaveBehindFork();
	if (mode == "leave-behind-starting")
		return LeaveBehindStarting(argument, std::atoi(secondArgument));
	if (mode.starts_with("wait-sigterm-"))
		return WaitWithSignal(std::string_view(mode).substr(13));
	if (mode == "kill-child")
		return KillChild(argument, std::atoi(secondArgument));
	if (mode == "kill-starting-child")
		return KillStartingChild(std::atoi(argument), secondArgument);
	if (mode == "leave-behind-thread-exec")
		return LeaveBehindThreadExec();
#endif

	return Fail("unknown mode '" + mode + "'");
}
