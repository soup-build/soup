# 5. Only listing a directory depends on its entries

Status: In effect

## Context
An operation can learn three things about a directory.

| What the program does | What it learns | Linux | Windows |
|---|---|---|---|
| Asks about it | That it is there | `stat`, `access` | `GetFileAttributes` |
| Opens it | That it is there. The handle is used to reach files under it, which are observed on their own | `open` | `CreateFile` with `FILE_FLAG_BACKUP_SEMANTICS` |
| Lists it | The names of its entries | `getdents`, `getdents64` | `FindFirstFile` with a wildcard, `FindNextFile`, `GetFileInformationByHandleEx` with a directory class |

Only the last one makes the operation depend on which files are in the directory. A tool that globs for sources has to be run again when a file is added, a tool that opens a directory to reach one known file does not.

## Decision
A directory is observed in two ways, and they are recorded apart.

* That it exists. Asking about a directory and opening it are both recorded as a read of the directory, and the operation is run again when the directory is gone.
* That its entries were read. This is recorded only when the program lists the directory, as a listed directory in the result of the operation. The operation is run again when the write time of that directory is after the end of its last run, which is when an entry was added or removed.

A listed directory is recorded as existing as well, so it is declared and checked like any other input and nothing is repeated for the list. It is not an input when the operation made it itself.

The monitor reports a listing at the call that returns the entries, and names the directory behind the handle that call was given. An open does not say whether the entries will be read, so it is not reported as a listing.

A search for one name, such as `FindFirstFile` without a wildcard, asks about that name and is not a listing.

An operation that lists a directory depends on every entry another operation adds to it or removes from it, so it has to run after that operation. Otherwise what it lists depends on the order the two happen to run in.

## Consequences
* This narrows what is checked. An operation that opens a directory and never lists it is no longer run again when the entries change. An entry the program never read is not an input, which follows [observed access](./0001-observed-access-decides-what-is-out-of-date.md).
* A program that opens a directory and tries names under it, one that is missing among them, was run again when that name was added, because the directory was checked. It is not any more. A read of a missing path has to be an input for this to be covered, which it is not today.
* A program can read the write time or the link count of a directory without listing it and act on that. This is not tracked, as the attributes of a file are not.
* A listed directory runs the operation again for every added or removed entry, also one the program would have filtered out. On Linux the pattern is applied inside the tool and the monitor never sees it. On Windows it is an argument of `FindFirstFile`, and is not used yet.
* A build in which an operation lists a directory that an operation it does not run after changes fails, and the error names both. Before, it passed and the listing operation was run again in the next build. The entry has to be declared as an output of the one and an input of the other.
* This holds for a file that is made and removed again, such as a temporary file, where no declaration helps. The first build that shows it is the case to look at.
* What counts as a change is what an operation says it writes, what it was seen to write and what it was seen to delete, whether it wrote that itself first or it was there before the operation ran. Deleting what was there before is also warned about, unless the operation writes it again. A declared output counts when it is never written, and the result an up to date operation keeps from an earlier build counts as well, so the first build with this check can fail with nothing changed.
* The order is only checked between the operations of one graph. A directory that is listed in one package and changed by another is not covered.
* The write time of a directory does not change when the content of a file in it does. That is covered by the read of the file.

## Revisit
* A tool that depends on the entries of a directory without a call the monitor reports as a listing, shown with a trace.
* Use of the pattern where the monitor can see it, so that an entry that cannot match is ignored.
