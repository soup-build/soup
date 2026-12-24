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

The script builds the two packages below and runs the tests. On Windows it also builds the x64 and x86 client dlls and copies them next to the test executable, the monitor loads them from the folder of the running executable. The pull request build runs the script on both platforms. It prints the name of each test as it starts, the tests that fail and the number that passed and failed, and exits with a non-zero code when one fails. A failed check prints the whole result of the program: exit code, output, the reported accesses and the log. On Linux a run takes less than a second after the build.

## Layout

| Path | What it is |
|---|---|
| `code/monitor/test-target/` | `monitor-test-target`, the program that is run under the monitor. Its first argument selects one small behaviour. `main.cpp` only picks the behaviour, the behaviours are in the module in `actions.cpp`. |
| `code/monitor/host-tests/` | `monitor-host-tests`, the test executable. It takes the path of the test program as its argument. |
| `code/monitor/host-tests/test-context.h` | Runs the test program under the monitor and returns the exit code, the output, the reported accesses and the log. |
| `code/monitor/host-tests/recording-monitor.h` | An `ISystemAccessMonitor` that keeps every reported access as a line of text, for example `read: /path exists` or `write: /path`. |
| `code/monitor/host-tests/process-tests.h` | Tests that only use `IMonitorProcessManager` and `ISystemAccessMonitor`, the interfaces every platform implements. |
| `code/monitor/host-tests/platform.h` | The questions the tests ask the operating system: is a process running, is anything still attached to the monitor. |
| `code/monitor/host-tests/linux/linux-process-tests.h` | Tests that are specific to the ptrace monitor. |

## Modes of the test program

| Mode | What the program does |
|---|---|
| `exit <code>` | Ends with the exit code |
| `print <out> <error>` | Writes the first text to stdout and the second to stderr |
| `flood <count>` | Writes `count` lines of 1024 bytes to stdout and to stderr, more than a pipe holds |
| `read <file>` | Opens the file for reading, exit code 1 when it does not exist |
| `write <file>` | Writes the file |
| `delete <file>` | Deletes the file |
| `wait-forever` | Stays around for a minute, the way a process that was left behind does |
| `spawn <mode> <argument>` | Runs itself with the mode in a child process and returns its exit code |
| `bad-pointers` | Linux. Calls every traced file system call with a pointer that cannot be read |
| `leave-behind <count>` | Starts processes that are still running when it ends, and prints their ids. They end by themselves after a minute |
| `leave-behind-thread-exec` | Linux. Leaves a process behind that was started by exec from a secondary thread |
| `children-exit-early` | Starts children that have ended by themselves when it ends |

## What is covered

Shared. These state the behaviour of the Linux monitor, and the Windows monitor is meant to match it. The tests it does not pass yet are skipped on Windows, with the reason, in `GetDisabledReason` of `platform.h`: the left-behind tests, the children that end by themselves (it would only check the exit code there), the callback that throws and the path that is too long. A run prints `SKIP:` for each and the number of skipped tests at the end. The change that fixes the monitor takes the test out of that list.

The shared tests cover:

- The exit code of the program, also when it starts a child
- stdout and stderr, also when the program writes more than a pipe holds
- A read of an existing file, a read of a missing file, a write and a delete are reported
- A read that fails because the path is too long is not an error of the monitor
- A write of a child process is reported
- A second operation is not told about the files of the first
- A missing executable or working directory is a failed operation with exit code 127 and the reason in stderr
- Processes that are left behind, one and a hundred, are ended and named in a warning
- Children that had ended by themselves are not reported as left behind. This only checks something on a platform that reports processes that are left behind
- When the monitor callback throws, the next operation is clean

Linux only, because the behaviour does not exist on Windows:

- System calls with a pointer that cannot be read fail with an error and are not an error of the build. On Windows the same mistake ends the program before the system call is made.
- A process that is left behind after its program was started by exec from a secondary thread. Only exec replaces the program of a running process.

Paths are compared in one form, `RecordingMonitor::NormalizePath`: lower case and forward slashes on Windows.

A process that is left behind ends by itself after a minute, so a test that fails cannot keep a build machine busy.

## Adding a test

1. If no mode of the test program does what the test needs, add a function to `code/monitor/test-target/actions.cpp` and a line for it in `main.cpp`. Keep it to one behaviour.
2. Add a method to `ProcessTests` when the behaviour is the same on every platform, otherwise to the tests of the platform. Run the program with `m_context.Run({...})` and check the result.
3. Add the method to the `Run...Tests` function at the end of the same file. Tests are registered by hand.
4. Run the script of your platform. The pull request build runs the other one.

A test for a fix should fail without the fix. Check that by reverting the fix locally and running the tests once.

## Not covered

- A failure between the start of the child process and the start of tracing, and a process that cannot be ended within the time limit. Both need a way to make the monitor fail on purpose.
- The race in which a process that had ended by itself is described before its exit was seen. It cannot be forced from outside the monitor.
- What only the Windows monitor does: a 32 bit child of a 64 bit process, `CopyFile` and `MoveFile`, delete on close, `SearchPath` and access checks.
