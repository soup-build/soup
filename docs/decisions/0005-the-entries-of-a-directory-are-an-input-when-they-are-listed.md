# 5. The entries of a directory are an input when they are listed

Status: Decided, implemented on Linux by #456 and #460, not yet on Windows (#469)

## Context
An operation can learn three things about a directory.

| What the program does | What it learns |
|---|---|
| Asks about it (`stat`, `access`, `GetFileAttributes`) | That it is there |
| Opens it | That it is there. The handle is used to reach files under it, which are observed on their own |
| Lists it (`getdents`, `FindFirstFile` with a wildcard) | The names of its entries |

Only the last one makes the operation depend on which files are in the directory. A tool that globs for sources has to be run again when a file is added, a tool that opens a directory to reach one known file does not.

The monitor used to tell asking from opening and could not tell opening from listing. An opened directory was checked by its write time, so every operation that opened a directory was run again when any entry was added or removed, listed or not.

## Decision
A directory is observed in two ways, and they are recorded apart.

* That it exists. Asking about a directory and opening it are both recorded as a read of the directory, and the operation is run again when the directory appears or goes away.
* That its entries were read. This is recorded only when the program lists the directory, as a listed directory in the result of the operation. The operation is run again when the write time of that directory is after its last run, which is when an entry was added, removed or renamed.

A listed directory is also recorded as existing, so the rules for inputs apply to it once: it has to be declared when another operation makes it, and it is not an input when the operation made it itself.

The monitor reports a listing at the call that returns the entries, not at the open. It does not guess from how a directory was opened.

## Consequences
* An operation that opens a directory and never lists it is no longer run again when the entries change. This follows [observed access](./0001-observed-access-decides-what-is-out-of-date.md): an entry the program never read is not an input. It is not a check that was relaxed under [strict validation](./0003-validation-is-strict.md), no build that failed before passes now.
* A program can read the write time or the link count of a directory without listing it and act on that. This is not tracked, as the attributes of a file are not, and such an operation is not run again when they change.
* A listed directory runs the operation again for every added or removed entry, also one the program would have filtered out. The pattern a tool matches entries against is applied in the tool and is not visible to the monitor. The source patterns of a recipe are expanded by generate, which is where their scope is handled.
* The write time of a directory does not change when the content of a file in it does. That is covered by the read of the file.
* Every monitor has to report a listing from the call that makes it. A call the monitor does not trace is a listing that is missed, so the calls that list a directory on a platform have to be known and covered by a monitor test.
* The Linux monitor stops the program once more for every read of the entries of a directory.

## Revisit
A tool that depends on the entries of a directory without a call the monitor reports as a listing, shown with a trace. Or a way to learn the pattern a tool lists with, which would let an entry that cannot match be ignored.
