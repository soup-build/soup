# Build Operation

The smallest unit of work that makes up the build graph produced during the generate phase. The operation contains the working folder, executable, command line arguments and declared input and output files. The input/output set are used to combine individual operations into a Directed Acyclic Graph (DAG) that is required for a well structured build.

## Known Limitations

### Linux: programs that hide their memory
On Linux the build watches each operation with `ptrace` and reads the path of every file system call from the memory of the program that made it. A program can tell the kernel to refuse those reads by making itself non-dumpable with `prctl(PR_SET_DUMPABLE, 0)`. Programs that hold secrets do this, for example `ssh-agent` and `gpg-agent`.

An operation that runs such a program fails with:

```
Failed to read the path of a system call that succeeded
```

The build cannot tell which files the program used, and it fails rather than record an incomplete set of inputs and outputs. There is no setting to allow it. Run such a program outside of the build, or before it.
