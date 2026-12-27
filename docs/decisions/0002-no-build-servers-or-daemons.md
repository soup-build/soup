# 2. No build servers or daemons

Status: Decided, partly implemented

## Context
Some tools hand their work to a process that outlives them: a compiler server, a shared debug information writer, a build daemon. The files that process reads and writes are not seen as the work of the operation that asked for them, and with operations running in parallel one such process serves several of them.

[Observed access decides what is out of date](./0001-observed-access-decides-what-is-out-of-date.md), so work the monitor cannot attribute to an operation makes its incremental build wrong.

## Decision
Everything an operation does happens in processes it starts, and those processes end with it.

* An operation that has left a process running when its main process exits fails the build. The process is ended.
* Soup does not control every tool. A tool that is known to leave a helper behind can have that executable approved. An approved process that is left running is ended and reported as a warning, and the operation succeeds.
* A tool that connects to a server that was already running cannot be detected. Build extensions must not run tools that way, and must turn it off where a tool does it by default.

## Consequences
* Tools that use a server have to be run without it, for example the C# compiler without its compiler server and MSVC with debug information written to the object file.
* A helper that is ended with its operation does its start up work again in the next one. That cost is accepted.
* The approved list is a list of known defects in tools. Each entry names the tool and why it cannot be run another way.

## Not implemented yet
Today a process that is left running is ended and reported as a warning on Linux and Windows, for every executable, and the operation succeeds. The failure and the approved list are still to be built, including where the approved list is declared.

## Revisit
A tool that has no way to run without its server and that a build cannot do without.
