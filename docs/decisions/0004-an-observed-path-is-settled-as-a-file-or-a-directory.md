# 4. An observed path is settled as a file or a directory

Status: In effect

## Context
A path names a directory when it has a trailing separator, and `out/obj` and `out/obj/` are different paths to the engine. What a recipe declares and what an operation is observed to do only meet when both are written the same way.

A monitor does not always know what a path is. `mkdir` can only make a directory and a path that is opened to write can only be a file, but an open to read and a rename say nothing about what is at the path. The Windows monitor knows less than the Linux one.

A path that is left in the form it was reported in is sometimes wrong. A directory that is recorded without its separator does not match the one a recipe declared, and no error says so.

## Decision
Every observed path is settled as a file or a directory before it is checked or recorded.

* A monitor reports each access with a kind, which is file, directory or unknown. It only says file or directory when the call proves it.
* The tracker keeps one name for a path with and without a trailing separator, with the kind that is known for it.
* When an operation ends the engine asks the file system about each path that is still unknown, and gives a directory its trailing separator.

## Consequences
* Past that point a path with a trailing separator is a directory and one without is a file. The checks and the results on disk do not deal with an unknown kind.
* Only the monitors, the tracker and one function of the engine deal with one.
* A monitor that knows less costs lookups and not correctness.
* A path the monitor did not know is settled by what is there when the operation ends, not at the access. They differ only when something else changed the path while the operation ran.
* A path that is gone when the operation ends is recorded as a file.

## Revisit
* A build where the lookups for unknown paths are a measurable part of the time, which is a reason to have a monitor prove more kinds.
