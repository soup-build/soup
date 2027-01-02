# 7. The monitor attaches to the program it starts

Status: In effect

## Context
On Linux the monitor traces a program with `ptrace`. There are two ways to start tracing the program of an operation.

* The child calls `PTRACE_TRACEME` before it runs the program. The call takes effect in the child at once, so the parent and the child have nothing to agree on.
* The parent calls `PTRACE_SEIZE` on the child. Only a tracer can make this call, on another process.

The two are not the same kind of attach. A process that is sent `SIGSTOP`, `SIGTSTP`, `SIGTTIN` or `SIGTTOU` stops, and the kernel reports the stop to its tracer. A tracer that attached with `PTRACE_TRACEME` can only continue the process or hold it where it is, and a held process does not report that something continued it. `PTRACE_LISTEN` leaves the process stopped and reports when it is continued, and it only works on a process that was seized. One kind of attach cannot be turned into the other without detaching, and a detached program runs without being traced.

A program that is not left stopped behaves differently under the monitor than without it. A test that stops a process and checks that it waits fails in a build and passes outside one.

## Decision
The parent attaches to the child with `PTRACE_SEIZE`, and the child waits for that before it runs the program.

* The parent and the child share a socket. The child reads one byte from it as the first thing it does, and the parent writes the byte after it has attached.
* A child that reads no byte exits. The socket closes without one when the attach fails or the parent is gone.
* It is a socket so that writing to a child that has died is an error and not a signal to the build client.
* A process that a stop signal has stopped is left stopped with `PTRACE_LISTEN` until something continues it.

## Consequences
* A program is traced from its first instruction. Nothing it does runs before the attach.
* A stopped process stays stopped, its parent is told by `waitpid`, and `SIGCONT` continues it.
* A program that stops and is never continued waits for ever, and so does the build. The monitor warns once for an operation when a process of it stops.
* A stopped process that is traced shows in `/proc/<pid>/stat` as held by a tracer, `t`. Without a tracer it shows as stopped, `T`.
* The kernel checks that the build client may trace the child. When it may not, the operation fails to start. That is the case when tracing is restricted on the machine or the build client is not dumpable.
* Starting a program takes one socket pair, and the child waits for the parent between `fork` and `exec`.
* The first `execve` of the program is reported to the monitor. It is not recorded as a read by the operation.

## Revisit
* A way for the kernel to leave a process that was attached with `PTRACE_TRACEME` stopped.
* Builds that hang on a stopped process in practice. The usual cause is a tool that reads or writes the terminal from the background, which giving operations no terminal as standard input would prevent.
