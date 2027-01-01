# 7. No system calls of our own in a monitored program

Status: Decided, partly implemented

## Context
On Windows the monitor runs inside the program it watches. It is a library that is loaded into each process, replaces the file functions and sends a message about each call to the host.

A call does not always say all there is to know. An open that fails with access denied can be about a file or a directory, and a copy that fails has one error for two names. The library could ask with a call of its own, such as `GetFileAttributes`, and it is the easy place to do so.

Such a call is work the program did not ask for. It costs time at every use, it can change the last error that the program reads, and opening or asking about a pipe can connect to it. What it finds is also from after the call, and can be something the program never saw.

## Decision
The library makes the call the program made and reports what that call was given and what it returned, which is the arguments, the result, the error and the data. It does not ask the system for more.

* What has to be known beyond that is worked out by the host or the engine, outside of the program.
* When an error does not settle whether a path is there, the path is reported as there. At worst that runs the operation again. A path that is reported as missing is not an input today, so a wrong one loses an input.
* The calls the monitor cannot work without are not covered: loading the library into a process, and sending the messages to the host.

This is about the Windows library. The Linux monitor is a separate process and asks from there, see [The kernel is asked what a file descriptor is](./0006-the-kernel-is-asked-what-a-file-descriptor-is.md).

## Consequences
* A failed call is reported with its error, and the kind of the path is unknown. The engine [settles it](./0004-an-observed-path-is-settled-as-a-file-or-a-directory.md) when the operation ends.
* A failed copy can record a file that is not there, and the operation then runs again on every build. See [Known Limitations](../known-limitations.md#copies-that-fail).
* One case is left that goes against this. After an open that succeeds, `GetOpenedAttributes` asks the new handle if it is a file or a directory. It is to be removed, and no others are to be added.

## Revisit
* A verified case of an input or output that is lost, where neither the call itself nor the host or the engine can tell what was used.
