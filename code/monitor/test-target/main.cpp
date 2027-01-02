// <copyright file="main.cpp" company="Soup">
// Copyright (c) Soup. All rights reserved.
// </copyright>

// The program that the monitor tests run under the monitor. The first argument
// selects what it does, see actions.cpp. Every mode is small on purpose: a test
// runs one mode and checks what the monitor reported for it.

#include <cstdlib>
#include <string>

import Monitor.TestTarget;

using namespace Monitor::TestTarget;

int main(int argc, char **argv) {
	DisableErrorDialogs();
	Started();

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
	if (mode == "spawn-program")
		return RunProgram(argument, secondArgument, argc > 4 ? argv[4] : "");
	if (mode == "wait-forever")
		return WaitForever();

#if defined(__linux__) || defined(_WIN32)
	if (mode == "leave-behind")
		return LeaveBehind(std::atoi(argument));
	if (mode == "children-exit-early")
		return ChildrenExitEarly();
#endif

#if defined(_WIN32)
	if (mode == "windows-call")
		return WindowsCall(argument, secondArgument, argc > 4 ? argv[4] : "");
	if (mode == "write-terminate")
		return WriteThenTerminate(argument);
	if (mode == "output-while-busy")
		return OutputWhileBusy(argument);
	if (mode == "write-output")
		return WriteOutput(std::atoi(argument));
	if (mode == "send-part")
		return SendPart(argument, std::atoi(secondArgument));
	if (mode == "send-failure")
		return SendFailure(argument, std::atoi(secondArgument));
	if (mode == "child-not-monitored")
		return ChildNotMonitored(std::atoi(argument));
	if (mode == "children-together")
		return ChildrenTogether(std::atoi(argument), secondArgument);
	if (mode == "child-together")
		return ChildTogether(argument, secondArgument);
	if (mode == "children-in-turn")
		return ChildrenInTurn(std::atoi(argument));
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
	if (mode == "leave-behind-thread-exec")
		return LeaveBehindThreadExec();
	if (mode == "leave-behind-stopped")
		return LeaveBehindStopped();
	if (mode == "stop-child")
		return StopChild(argument);
#endif

	return Fail("unknown mode '" + mode + "'");
}
