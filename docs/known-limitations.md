# Known Limitations

## All platforms

### Build servers and daemons
A build cannot use a tool that hands its work to a process that outlives it, such as a compiler server or a build daemon. The build only knows the files an operation used when the processes of that operation used them.

A process that an operation leaves running is ended when the operation finishes and reported in a warning. A build extension can [approve](./architecture/build-operation.md#approved-processes) a process that a tool is known to leave behind. This is planned to become an error, see [No build servers or daemons](./decisions/0002-no-build-servers-or-daemons.md). Run such a tool with its server turned off.

## Linux

### Programs that hide their memory
On Linux the build watches each operation with `ptrace` and reads the path of every file system call from the memory of the program that made it. A program can tell the kernel to refuse those reads by making itself non-dumpable with `prctl(PR_SET_DUMPABLE, 0)`. Programs that hold secrets do this, for example `ssh-agent` and `gpg-agent`.

An operation that runs such a program fails with:

```
Failed to read the path of a system call that succeeded
```

The build cannot tell which files the program used, and it fails rather than record an incomplete set of inputs and outputs. There is no setting to allow it. Run such a program outside of the build, or before it.
