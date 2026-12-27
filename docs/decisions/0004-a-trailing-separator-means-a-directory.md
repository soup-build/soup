# 4. A trailing separator means a directory

Status: In effect on Linux, not yet on Windows

## Context
A path that ends in a separator and the same path without one are two different paths to everything above the monitor; they get different file ids. The monitor used to report the same directory in both forms, and the separator did not say what the path was. It said that only the existence of the directory mattered: asking about a directory reported it with the separator, opening it reported it without, and the engine checked the write time of whatever had no separator.

## Decision
The monitor decides the form of every path it reports, and nothing above it compares the two forms.

* A path that exists is reported with a trailing separator when it is a directory and without one when it is a file. What it is comes from the call that touched it or from the opened file itself, never from how the program spelled it. A symbolic link is reported as what it leads to when it is read through, and as a file when it is the link itself that is created, moved or removed.
* That the entries of a directory matter is reported separately. An opened directory is recorded as an opened directory, and the engine runs the operation again when an entry was added or removed.
* A path that does not exist is neither. It is reported as the program asked for it.
* A delete removes what was recorded under the name in either form, since a link to a directory is recorded as a directory and removed as a file.

## Consequences
* The access tracker and the engine keep exact paths. A declared directory matches an observed one because both end in a separator.
* An open that succeeds costs the monitor one extra look at the opened file.
* An open that fails for another reason than a missing path says nothing about the path and is not recorded.
* The Windows monitor still reports a path as the program spelled it and never reports an opened directory. It has to be brought in line before anything relies on the form of a path there.

## Revisit
A tool that is run again and again because it opens a directory without reading its entries, shown with a trace.
