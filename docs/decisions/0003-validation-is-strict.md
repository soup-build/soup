# 3. Validation is strict

Status: In effect

## Context
The monitor and the evaluate engine exist to make incremental builds correct. When one of them cannot tell what an operation did, it can fail the build or carry on without that knowledge. Carrying on gives a build that passes today and silently does not run an operation it should on another day.

## Decision
A check that cannot be satisfied fails the build.

* When the code cannot tell what an operation did, it throws. This covers an argument it cannot read, a path it cannot resolve and an access it cannot attribute to a declared input or output. It does not skip, log and continue, or guess.
* A check is relaxed only for a verified repro, which is a real case that needs it, reproduced and covered by a test. That programs might do something is not a repro.
* It is relaxed for that case only, and the pull request says what is now allowed that was an error before.
* A new check starts strict. If it breaks an existing build, that build is the repro to look at.

## Consequences
* Some builds fail that would have worked. [Known Limitations](../known-limitations.md) lists the cases users can run into.
* A failure names what could not be determined, so the cause can be fixed or a repro filed.

## Revisit
This is a default, not a rule about one feature. It changes only if the cost of failed builds outweighs the cost of wrong incremental builds, which would be a change to the [requirements](../design-requirements-goals.md).
