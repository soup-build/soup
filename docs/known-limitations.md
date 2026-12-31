# Known Limitations

## All platforms

### Build servers and daemons
A build cannot use a tool that hands its work to a process that outlives it, such as a compiler server or a build daemon. The build only knows the files an operation used when the processes of that operation used them.

A process that an operation leaves running is ended when the operation finishes and reported in a warning. This is planned to become an error, see [No build servers or daemons](./decisions/0002-no-build-servers-or-daemons.md). Run such a tool with its server turned off.

## Windows

### 32 bit programs
On Windows the build loads a library into each program to see the files it uses. This does not work for a 32 bit program yet. An operation that runs one and succeeds fails with:

```
The program could not be monitored, the files it used are unknown
```

The build cannot tell when to run the operation again. Use the 64 bit version of the tool. A 32 bit program that is started by a monitored 64 bit program is not caught by this check.

### Processes at the same time
On Windows the build follows at most 1024 processes of one operation at the same time. An operation that goes past that fails with:

```
The operation has more than 1024 processes running at the same time, the monitor cannot follow more
```

There is no setting to raise it. Run fewer processes at once.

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
