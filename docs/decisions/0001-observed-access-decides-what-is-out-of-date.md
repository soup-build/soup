# 1. Observed access decides what is out of date

Status: In effect

## Context
An operation has two descriptions of the files it uses. The build extension declares inputs and outputs before the operation runs. The monitor observes what the operation reads and writes while it runs.

A build extension can declare more inputs than the operation uses, it can be conservative in the set of files the tool may or may not use. A tool can also read more than was declared, for example the headers a source file includes that my not be known at build generate time. A tool reading a file that was not declared is only an error if the file was an output from another build operation within the same package, which indicates there may have been an ordering issue.

## Decision
Declared inputs and outputs order the operations. What the monitor observed decides whether an operation is out of date.

A declared input that the operation did not use is over-declaration by the build logic. It is ignored when deciding whether the operation runs again.

## Consequences
* Changing a file only reruns the operations that were seen using it. This is what makes an incremental build minimal.
* The monitor has to see every access. An access it misses is a bug in the monitor and is fixed there. The engine does not check declared inputs as a second guess, that would hide the bug and may rerun operations that do not require it.
* A tool whose file access cannot be observed cannot be part of a build. See [No build servers or daemons](./0002-no-build-servers-or-daemons.md).

## Revisit
A verified case of an input that an operation uses and that no monitor could observe.
