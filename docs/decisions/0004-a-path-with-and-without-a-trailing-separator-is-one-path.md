# 4. A path with and without a trailing separator is one path

Status: In effect

## Context
A path that ends in a separator is a directory. This is how a recipe declares a directory, and how Opal tells a directory from a file.

What an operation is observed to do does not come with that information. A program passes `out/obj` to `mkdir`, `stat` and `open` alike, and the path alone does not say what is there. The monitor knows it is a directory only when the call says so, as `mkdir` or an enumeration does. For a call such as `rename` it would have to look at the path itself after the call, when another thread or process may already have changed what is there.

A file system cannot hold a file and a directory under one name, so `out/obj` and `out/obj/` are never two different things.

## Decision
A path with a trailing separator and the same path without it are the same path.

* They have one file id, so a declared path matches an observed one in either form.
* A trailing separator says the path is a directory. No trailing separator says nothing, the path can be a file or a directory.
* A path that is seen in both forms is kept as a directory.
* The monitor adds the separator when the call shows it is a directory, and otherwise reports the path as the program passed it. It does not look at the file system to find out.

## Consequences
* A check that needs to know a path is a directory cannot rely on the separator being there. It uses what shows it instead, such as a declared file under the path or an enumeration of it.
* A directory that is only ever seen without a separator is treated as a file. Its write time is compared when it is an input, so the operation is run again when an entry is added or removed.
* A name that is a file in one build and a directory in a later one keeps its id.

## Revisit
* A build that is wrong or runs more than it should because a directory was treated as a file, shown with a trace.
