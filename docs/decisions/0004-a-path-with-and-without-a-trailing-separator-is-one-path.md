# 4. A path with and without a trailing separator is one path

Status: In effect

## Context
A path that ends in a separator is a directory. This is how a recipe declares a directory, and how Opal tells a directory from a file.

What an operation is observed to do does not come with that information. A program passes `out/obj` to `mkdir`, `stat` and `open` alike, and the path alone does not say what is there. The monitor knows it is a directory only when the call says so, as `mkdir` or an enumeration does. For a call such as `rename` it would have to look at the path itself after the call, when another thread or process may already have changed what is there.

A file system cannot hold a file and a directory under one name, so `out/obj` and `out/obj/` are never two different things.

## Decision
A path with a trailing separator and the same path without it are the same path.

* They have one file id, so a declared path matches an observed one in either form.
* A trailing separator says the path was a directory to whoever wrote it. No trailing separator says nothing, the path can be a file or a directory.
* The form of a path does not decide how it is checked. An input that is a file is compared by its write time and one that is a directory only has to be there, and which it is comes from the file system with the write time.
* The monitor adds the separator when the call shows the path is a directory. It is not required to find out for a call that does not.

## Consequences
* A check that needs to know a path is a directory cannot rely on the separator being there. It uses what shows it instead, such as a declared file under the path or an enumeration of it.
* A path is recorded in the form it was first seen in, so a message can show a directory without a separator.
* A name that is a file in one build and a directory in another keeps its id, and is checked as what it is now.
* An operation that makes a directory and opens it is observed to read its own output. An operation that opens a directory another operation declares as an output has to declare it or a file under it. Neither was matched while the two forms were different paths.
* The readers in C# compare the exact path.

## Revisit
* A check that has to know what a path was at the time of a call, and not what it is when it is checked.
