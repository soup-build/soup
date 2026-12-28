# 5. The entries of a directory are an input when they are listed

Status: Decided, not yet implemented

## Context
An operation can learn three things about a directory.

| What the program does | What it learns | Linux | Windows |
|---|---|---|---|
| Asks about it | That it is there | `stat`, `access` | `GetFileAttributes` |
| Opens it | That it is there. The handle is used to reach files under it, which are observed on their own | `open` | `CreateFile` with `FILE_FLAG_BACKUP_SEMANTICS` |
| Lists it | The names of its entries | `getdents`, `getdents64` | `FindFirstFile` with a wildcard, `FindNextFile`, `GetFileInformationByHandleEx` with a directory class |

Only the last one makes the operation depend on which files are in the directory. A tool that globs for sources has to be run again when a file is added, a tool that opens a directory to reach one known file does not.

The monitor used to tell asking from opening and could not tell opening from listing. An opened directory was checked by its write time, so every operation that opened a directory was run again when any entry was added or removed, listed or not.

## Decision
A directory is observed in two ways, and they are recorded apart.

* That it exists. Asking about a directory and opening it are both recorded as a read of the directory, and the operation is run again when the directory is gone.
* That its entries were read. This is recorded only when the program lists the directory, as a listed directory in the result of the operation. The operation is run again when the write time of that directory is after the end of its last run, which is when an entry was added or removed.

A listed directory is recorded as existing as well, so it is declared and checked like any other input and nothing is repeated for the list. It is not an input when the operation made it itself.

The monitor reports a listing at the call that returns the entries, and names the directory behind the handle that call was given. An open does not say whether the entries will be read, so it is not reported as a listing.

A search for one name, such as `FindFirstFile` without a wildcard, asks about that name and is not a listing.

## Consequences
* This narrows what is checked. An operation that opens a directory and never lists it is no longer run again when the entries change. An entry the program never read is not an input, which follows [observed access](./0001-observed-access-decides-what-is-out-of-date.md).
* A program that opens a directory and tries names under it, one that is missing among them, was run again when that name was added, because the directory was checked. It is not any more. A read of a missing path has to be an input for this to be covered, which it is not today.
* A program can read the write time or the link count of a directory without listing it and act on that. This is not tracked, as the attributes of a file are not.
* A listed directory runs the operation again for every added or removed entry, also one the program would have filtered out. On Linux the pattern is applied inside the tool and the monitor never sees it. On Windows it is an argument of `FindFirstFile`, and is not used yet.
* An operation that lists a directory which later operations of the same build add to is run again in the next build, once.
* Listing a directory another operation fills is not ordered after that operation by this. The rule for a directory with a declared file under it only says the directory exists.
* The write time of a directory does not change when the content of a file in it does. That is covered by the read of the file.
* A listing that goes through a call the monitor does not report is missed without an error. On Linux `getdents` and `getdents64` are reported, which covers `readdir` of the C library. Calls made through `io_uring` are not seen at all. On Windows `NtQueryDirectoryFile` is not detoured, so a tool that calls it directly is seen only by its open. Each call that is reported has a monitor test.
* The Linux monitor stops the program at every read of the entries of a directory.

## Revisit
* A tool that depends on the entries of a directory without a call the monitor reports as a listing, shown with a trace.
* Use of the pattern where the monitor can see it, so that an entry that cannot match is ignored.
