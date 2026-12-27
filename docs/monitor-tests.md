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

The script builds the two packages below and runs the tests. On Windows it also builds the x64 and x86 client dlls and copies them next to the test executable, the monitor loads them from the folder of the running executable. The pull request build runs the script on both platforms. It prints the name of each test as it starts, the tests that fail and the number that passed and failed, and exits with a non-zero code when one fails. A failed check prints the whole result of the program: exit code, output, the reported accesses, the processes that were left behind and the log. On Linux a run takes a few seconds after the build.

## Layout

| Path | What it is |
|---|---|
| `code/monitor/test-target/` | `monitor-test-target`, the program that is run under the monitor. Its first argument selects one small behaviour. `main.cpp` only picks the behaviour, the behaviours are in the module in `actions.cpp`. |
| `code/monitor/host-tests/` | `monitor-host-tests`, the test executable. It takes the path of the test program as its argument. |
| `code/monitor/host-tests/test-context.h` | Runs the test program under the monitor and returns the exit code, the output, the reported accesses, the log and the processes that were left behind. |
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
| `syscall <call> <path> [path]` | Linux. Makes one system call directly: `stat`, `lstat`, `newfstatat`, `statx`, `faccessat`, `faccessat2`, `readlinkat`, `linkat` or `symlinkat` |
| `link-exists <file> <name>` | Linux. Gives the file a second name with `link` and asks whether that name exists |
| `access <path>` | Linux. Calls `access`, exit code 1 when it fails |
| `readlink <path>` | Linux. Calls `readlink`, exit code 1 when it fails |
| `write <file>` | Writes the file |
| `delete <file>` | Deletes the file |
| `wait-forever` | Stays around for a minute, the way a process that was left behind does |
| `spawn <mode> <argument>` | Runs itself with the mode in a child process and returns its exit code |
| `bad-pointers` | Linux. Calls every traced file system call with a pointer that cannot be read |
| `leave-behind <count>` | Starts processes that are still running when it ends, and prints their ids. They end by themselves after a minute |
| `leave-behind-program <file>` | Leaves another program behind, a copy of the test program with its own name |
| `leave-behind-starter <count> <file>` | Leaves a process behind that is still starting up to `count` others, and writes the id of each to the file |
| `leave-behind-fork` | Linux. Leaves a copy of itself behind that never calls exec |
| `leave-behind-starting <file> <delay>` | Linux. Ends while its child has not started the program yet. The child waits for the delay in milliseconds first |
| `kill-child <mode> <signal>` | Linux. Runs itself with the mode in a child process, sends it the signal and ends without waiting for it |
| `kill-starting-child <signal> <handler>` | Linux. The same with a child that has not started its program yet. The handler for the signal is `none`, `ends` or `returns` |
| `wait-sigterm-<how>` | Linux. Stays around when it is sent SIGTERM: `ignored`, `caught` or `blocked`. With `blocked-ends` it ends by itself after half a second, with `blocked-one-thread` a second thread takes the signal a moment later and the process ends |
| `wait-starting-threads` | Linux. Stays around with threads that may not have run yet |
| `wait-all-blocked`, `wait-all-blocked-briefly` | Linux. Stays around with every signal blocked the way the C library does it while it starts a thread, for good or for 50 milliseconds |
| `wait-busy-thread` | Linux. Stays around with a second thread that is busy, both on one processor |
| `wait-non-dumpable`, `wait-without-main-thread` | Linux. What `leave-behind-non-dumpable` and `leave-behind-without-main-thread` leave behind |
| `leave-behind-deleted-program <file>` | Linux. Leaves another program behind and deletes its file |
| `leave-behind-non-dumpable` | Linux. Leaves a process behind whose executable the monitor cannot see |
| `leave-behind-without-main-thread` | Linux. Leaves a process behind whose main thread has ended |
| `leave-behind-thread-exec` | Linux. Leaves a process behind that was started by exec from a secondary thread |
| `children-exit-early` | Starts children that have ended by themselves when it ends |

## What is covered

The comment on each test method says what it covers and why. That is the source of truth:

- `code/monitor/host-tests/process-tests.h`: behaviour every platform's monitor must have.
- `code/monitor/host-tests/linux/linux-process-tests.h`: cases that only exist on Linux.
- `code/monitor/host-tests/windows/windows-process-tests.h`: cases that only exist on Windows.

Tests the Windows monitor does not pass yet are compiled out with `#if !defined(_WIN32)` where they are registered, at the end of `process-tests.h`.

A process that is left behind ends by itself after a minute, so a failing test cannot keep a build machine busy.

`scripts/test-left-behind.py` tests what a build does with a process that is left behind: that it fails, only warns with `-warnLeftBehind` or an approval, and does not count an earlier result that this build would not accept. It runs the `soup` of this repo on the packages in `code/client/left-behind-tests/`. On Windows it does so a second time without a console.

## Adding a test

1. If no mode of the test program does what the test needs, add a function to `code/monitor/test-target/actions.cpp` and a line for it in `main.cpp`. Keep it to one behaviour.
2. Add a method to `ProcessTests` when the behaviour is the same on every platform, otherwise to the tests of the platform. Put a comment on it that says what it covers and why. Run the program with `m_context.Run({...})` and check the result.
3. Add the method to the `Run...Tests` function at the end of the same file. Tests are registered by hand.
4. Run the script of your platform. The pull request build runs the other one.

A test for a fix should fail without the fix. Check that by reverting the fix locally and running the tests once.

## Not covered

- A failure between the start of the child process and the start of tracing, and a process that cannot be ended within the time limit. Both need a way to make the monitor fail on purpose.
- A Linux process that is stuck in the kernel when the main process exits.
- On Windows, a process that ends by itself while the remaining ones are ended, and a process id that is used again in that moment. Neither can be forced from outside the monitor.
- A left behind process that cannot be identified on Windows. It needs a process that the monitor is not allowed to open.
- What only the Windows monitor does: a 32 bit child of a 64 bit process, `CopyFile` and `MoveFile`, delete on close, `SearchPath` and access checks.
