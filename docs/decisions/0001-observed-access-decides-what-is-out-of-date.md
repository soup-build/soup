# 1. Observed access decides what is out of date

Status: In effect

## Context
An operation has two descriptions of the files it uses. The build extension declares inputs and outputs before the operation runs. The monitor observes what the operation reads and writes while it runs.

The two differ. An extension often declares more than a tool uses, it does not know which of the files it offers a tool will open. A tool often reads more than was declared, for example the headers a source file includes.

## Decision
Declared inputs and outputs order the operations. What the monitor observed decides whether an operation is out of date.

A declared input that the operation did not use is over-declaration by the build logic. It is ignored when deciding whether the operation runs again.

## Consequences
* Changing a file only reruns the operations that were seen using it. This is what makes an incremental build minimal.
* The monitor has to see every access. An access it misses is a bug in the monitor and is fixed there. The engine does not check declared inputs as a second guess, that would hide the bug and rerun operations that do not need it.
* A tool whose file access cannot be observed cannot be part of a build. See [No build servers or daemons](./0002-no-build-servers-or-daemons.md).

## Revisit
A verified case of an input that an operation uses and that no monitor could observe.
