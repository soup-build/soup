# 6. The kernel is asked what a file descriptor is

Status: In effect

## Context
Some system calls name a file by a file descriptor and not by a path. `getdents` reads the entries of the directory behind a descriptor, and `openat` resolves a relative path from one. The monitor has to turn the descriptor into a path to report what was used.

The monitor sees the `open` that made the descriptor, so it could remember the path and look it up in its own memory. The number alone is not enough to do that. A descriptor is closed and its number used again, copied to a second number by `dup`, `dup2`, `dup3` and `fcntl`, copied or shared with a child by `fork` and `clone`, dropped by `execve` when it is marked close on exec, and can be inherited or received over a socket without an `open` the monitor saw.

Keeping that in step means tracing every one of those calls. The monitor only stops a process for the calls in its filter, and each one it adds costs two stops. `close` is among the most frequent calls a program makes.

## Decision
The monitor does not track file descriptors. When it needs the path of one it reads `/proc/<pid>/fd/<fd>`, which is the entry the kernel has for it.

* This is done at the call that uses the descriptor, while the process is stopped.
* The path is the one the kernel has, so a link on the way to it is resolved.
* It is read only where a call needs it. An `open` does not read it to remember the path for later.

## Consequences
* The answer cannot be out of date, as it is not a copy.
* Each call that uses a descriptor costs the monitor one `readlink`. A program that reads a directory makes at least two `getdents` calls, and each is looked up.
* A directory that is opened through a link is reported by the path of the link when it is opened and by where the link leads when it is enumerated.
* Calls that only change the descriptor table are not traced and run at full speed.

## Revisit
* A performance profile that compares the `readlink` at each use with tracing every change to the descriptor table, to see if tracking them would be faster for real builds.
