# Known Limitations

## All platforms

### Build servers and daemons
A build cannot use a tool that hands its work to a process that outlives it, such as a compiler server or a build daemon. The build only knows the files an operation used when the processes of that operation used them.

A process that an operation leaves running is ended when the operation finishes and reported in a warning. This is planned to become an error, see [No build servers or daemons](./decisions/0002-no-build-servers-or-daemons.md). Run such a tool with its server turned off.

## Linux

### Programs that hide their memory
On Linux the build watches each operation with `ptrace` and reads the path of every file system call from the memory of the program that made it. A program can tell the kernel to refuse those reads by making itself non-dumpable with `prctl(PR_SET_DUMPABLE, 0)`. Programs that hold secrets do this, for example `ssh-agent` and `gpg-agent`.

An operation that runs such a program fails with:

```
Failed to read the path of a system call that succeeded
```

The build cannot tell which files the program used, and it fails rather than record an incomplete set of inputs and outputs. There is no setting to allow it. Run such a program outside of the build, or before it.

### Changes to the mode, owner or attributes of a file
A change to the mode, the owner or the extended attributes of a file (`chmod`, `chown`, `setxattr` and their variants) is not tracked. A file is not an output of an operation that only does this to it, and the build does not compare any of the three.

## Windows

### Processes at the same time
On Windows the build follows at most 1024 processes of one operation at the same time. An operation that goes past that fails with:

```
The operation has more than 1024 processes running at the same time, the monitor cannot follow more
```

There is no setting to raise it. Run fewer processes at once.

### Programs that cannot be monitored
The build loads a library into each process that an operation starts, and the library connects back to the build. When an operation succeeds and one of its processes never connected, or could not send all it had to report, the operation fails with an error that says the files it used are unknown. This also happens when an operation ignores that a program it started is missing a dll. An operation that fails keeps its own error.

### Copies that fail
When a copy fails, Windows gives one error for both names and does not say which of them it is about. Unless the error is that the source file was not found, the build records the source as a file that is there. It does the same for the target when access to it was denied, it was in use or it already existed. When a path was not found, or a move to another volume was not allowed to copy, the target is not recorded. With any other error a part of the target may have been written, so it is recorded as written. All of this also goes for a move that fails.

If the recorded file is not there, an operation that carries on after the failed call and succeeds runs again on every build. Check that the source and the folder of the target exist before the copy or the move.
