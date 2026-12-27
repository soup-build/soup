# 2. No build servers or daemons

Status: In effect. The `-warnLeftBehind` flag turns the failure into a warning until the build extensions have their approvals, and is removed then.

## Context
Some tools hand their work to a process that outlives them; a compiler server, a shared debug information writer, a build daemon, etc. The files that process reads and writes are not tracked and therefor not attributed to the operation. Even if the processes could be monitored, the parallel nature of the build server also prevents the access from being traced back to the single operation that orginated it.

## Decision
Everything an operation does happens in processes it starts, and those processes end with it.

* An operation that has left a process running when its main process exits fails the build. The process is ended.
* Soup does not control every tool. A tool that is known to leave a helper behind can have that executable approved. An approved process that is left running is ended and reported as a warning, and the operation succeeds.
* A tool that connects to a server that was already running cannot be detected. Build extensions must not run tools that way, and must turn it off where a tool does it by default.

## Consequences
* Tools that use a server have to be run without it, for example the C# compiler without its compiler server and MSVC with debug information written to the object file.
* A helper that may prewarm a shared code path will have to pay the load cost each run. That cost is accepted.
* The approved list comes from the build logic and does not provide a guaranteed lock down of approved executables globally, and is instead used as a forcing function to review all misbehaving tools.

## Revisit
A tool that has no way to run without its server and that a build cannot do without.
