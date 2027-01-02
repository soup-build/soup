# Process Monitor Tests

The process monitor runs every build operation and records the files it reads and writes. On Linux it traces the process with ptrace and seccomp (`code/monitor/host/linux/`), on Windows it injects a Detours dll (`code/monitor/host/windows/`, `code/monitor/client/`). The monitor tests run a small program under the monitor and check what the monitor reports.

They are integration tests: a real process is started and traced, nothing is mocked.

## Running

```
./scripts/linux/test-monitor Debug
```

```
scripts\windows\test-monitor.cmd Debug
```

The script builds the two packages below and runs the tests. On Windows it also builds the x64 and x86 client dlls and copies them next to the test executable, the monitor loads them from the folder of the running executable. There it runs all tests twice, with a 64 bit and with a 32 bit test program. The pull request build runs the script on both platforms. It prints the name of each test as it starts, the tests that fail and the number that passed and failed, and exits with a non-zero code when one fails. A failed check prints the whole result of the program: exit code, output, the reported accesses and the log. On Linux a run takes less than a second after the build.

## Layout

| Path | What it is |
|---|---|
| `code/monitor/test-target/` | `monitor-test-target`, the program that is run under the monitor. Its first argument selects one small behaviour. `main.cpp` only picks the behaviour, the behaviours are in the module in `actions.cpp`, which includes those of one system from `linux/linux-actions.h` or `windows/windows-actions.h`. |
| `code/monitor/host-tests/` | `monitor-host-tests`, the test executable. It takes the path of the test program as its argument, and on Windows also the path of the one for the other architecture. |
| `code/monitor/host-tests/test-context.h` | Runs the test program under the monitor and returns the exit code, the output, the reported accesses and the log. |
| `code/monitor/host-tests/recording-monitor.h` | An `ISystemAccessMonitor` that keeps every reported access as a line of text, for example `read: /path exists` or `write: /path`. |
| `code/monitor/host-tests/process-tests.h` | Tests that only use `IMonitorProcessManager` and `ISystemAccessMonitor`, the interfaces every platform implements. |
| `code/monitor/host-tests/platform.h` | The questions the tests ask the operating system: is a process running, is anything still attached to the monitor. |
| `code/monitor/host-tests/linux/linux-process-tests.h` | Tests that are specific to the ptrace monitor. |
| `code/monitor/host-tests/windows/windows-process-tests.h` | Tests that are specific to the Detours monitor. |

## Modes of the test program

| Mode | What the program does |
|---|---|
| `exit <code>` | Ends with the exit code |
| `print <out> <error>` | Writes the first text to stdout and the second to stderr |
| `flood <count>` | Writes `count` lines of 1024 bytes to stdout and to stderr, more than a pipe holds |
| `read <file>` | Opens the file for reading, exit code 1 when it does not exist |
| `exists <path>` | Asks whether the path exists without opening it, exit code 1 when it does not |
| `write-exists <file>` | Writes the file and then asks whether it exists |
| `exists-write <file>` | Asks whether the file exists and then writes it |
| `non-dumpable-exists <path>` | Linux. Makes its memory unreadable to the monitor and asks whether the path exists |
| `symlink-exists <target> <name>` | Linux. Makes a symbolic link and asks whether it exists |
| `syscall <call> <path> [path]` | Linux. Makes one system call directly: `stat`, `lstat`, `newfstatat`, `statx`, `faccessat`, `faccessat2`, `readlinkat`, `linkat`, `symlinkat`, `open`, `openat`, `openat2`, `openat-read-write`, `openat-write`, `openat-directory`, `openat-create-exclusive`, `openat-unnamed`, `openat-unnamed-link`, `getdents`, `getdents64`, `getdents64-any`, `mkdir-getdents64`, `truncate`, `utime`, `utimes`, `utimensat`, `utimensat-descriptor`, `futimesat`, `mknod`, `mknod-unlink`, `mknodat`, `bind`, `bind-unlink`, `bind-abstract`, `bind-internet`, `rename`, `renameat`, `renameat2` or `mkdir-rename-stat` |
| `windows-call <call> <path> [path or options]` | Windows. Makes one Windows call directly, for example `CreateDirectoryW`, and prints the error code it left. The calls are listed in `WindowsCall` in `windows/windows-actions.h`. `CreateFile*` takes how to open the file instead of a second path: words such as `read`, `write`, `create` or `backup`, separated by commas |
| `link-exists <file> <name>` | Linux. Gives the file a second name with `link` and asks whether that name exists |
| `access <path>` | Linux. Calls `access`, exit code 1 when it fails |
| `readlink <path>` | Linux. Calls `readlink`, exit code 1 when it fails |
| `write <file>` | Writes the file |
| `delete <file>` | Deletes the file |
| `wait-forever` | Stays around for a minute, the way a process that was left behind does |
| `spawn <mode> <argument>` | Runs itself with the mode in a child process and returns its exit code |
| `spawn-program <program> <mode> <argument>` | Runs another build of itself the same way |
| `bad-pointers` | Linux. Calls every traced file system call with a pointer that cannot be read |
| `leave-behind <count>` | Starts processes that are still running when it ends, and prints their ids. They end by themselves after a minute |
| `leave-behind-thread-exec` | Linux. Leaves a process behind that was started by exec from a secondary thread |
| `leave-behind-stopped` | Linux. Leaves a process behind that is stopped when it ends, and prints its id |
| `stop-child <signal>` | Linux. Stops a child with `SIGSTOP`, `SIGTSTP`, `SIGTTIN` or `SIGTTOU`, checks that it stopped, continues it and checks that it ran on |
| `children-exit-early` | Starts children that have ended by themselves when it ends |
| `children-together <count> <path>` | Windows. Starts children that wait until all of them run and then each write a file, the path with its number added. Exit code 2 when a child ends before that |
| `child-together <name> <path>` | Windows. One child of `children-together` |
| `children-in-turn <count>` | Windows. Starts children one after the other |
| `write-terminate <file>` | Windows. Writes the file and ends with `TerminateProcess`, so the monitor is not told |
| `output-while-busy <path>` | Windows. Asks for the path until a child has written more than the pipe of the output holds. Exit code 2 when the child cannot finish |
| `write-output <size>` | Windows. Writes this many bytes to the output |
| `send-part <process id> <exit code>` | Windows. Sends the monitor in that process the first part of a message and never the rest |
| `send-failure <process id> <exit code>` | Windows. Tells the monitor in that process that a message could not be sent |
| `child-not-monitored <exit code>` | Windows. Starts a child that runs without the dll of the monitor |

The test program asks whether `soup-monitor-test-started` exists before it does anything else, and whether `soup-monitor-test-starting` exists before `spawn` and `spawn-program` start a program. `VerifyNoRemainingEvents()` uses these to leave out what the system does to start a program.

## What is covered

The comment on each test method says what it covers and why. That is the source of truth:

- `code/monitor/host-tests/process-tests.h`: behaviour every platform's monitor must have.
- `code/monitor/host-tests/linux/linux-process-tests.h`: cases that only exist on Linux.
- `code/monitor/host-tests/windows/windows-process-tests.h`: cases that only exist on Windows.

Tests the Windows monitor does not pass yet are compiled out where they are registered, at the end of `process-tests.h` and `windows-process-tests.h`. The comment on each says what the monitor gets wrong.

A process that is left behind ends by itself after a minute, so a failing test cannot keep a build machine busy.

## Adding a test

1. If no mode of the test program does what the test needs, add a function to `code/monitor/test-target/actions.cpp`, or to the file of the system when it only exists there, and a line for it in `main.cpp`. Keep it to one behaviour.
2. Add a method to `ProcessTests` when the behaviour is the same on every platform, otherwise to the tests of the platform. Put a comment on it that says what it covers and why. Run the program with `m_context.Run({...})` and check the result. End each run with `VerifyNoRemainingEvents()`, which fails on an access that no `VerifyEvent` asked for. Do not add a `VerifyEvent` for an access that is wrong, that is a bug of the monitor.
3. Add the method to the `Run...Tests` function at the end of the same file. Tests are registered by hand. A test that runs the same check for several cases is a theory, so each case has a name and fails on its own: list the cases with `[[InlineData(...)]]`, or name a list of the test class with `[[MemberData(...)]]` and register it with `RunMonitorTheory`.
4. Run the script of your platform. The pull request build runs the other one.

A test for a fix should fail without the fix. Check that by reverting the fix locally and running the tests once.

## Not covered

- The limit of 1024 connected processes with that many processes. The tests of the limit set a lower one.
- A failure between the start of the child process and the start of tracing, and a process that cannot be ended within the time limit. Both need a way to make the monitor fail on purpose.
- The race in which a process that had ended by itself is described before its exit was seen. It cannot be forced from outside the monitor.
- What only the Windows monitor does: `CopyFile` and `MoveFile`, delete on close, `SearchPath` and access checks.
