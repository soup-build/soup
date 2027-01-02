# Design Decisions

Each file records one decision about how Soup works: what was decided, why, and what it would take to change it. Read the ones that touch your change before you change the monitor or the evaluate engine, and add one when a review settles a design question.

| # | Decision | Status |
|---|---|---|
| 1 | [Observed access decides what is out of date](./0001-observed-access-decides-what-is-out-of-date.md) | In effect |
| 2 | [No build servers or daemons](./0002-no-build-servers-or-daemons.md) | Decided, partly implemented |
| 3 | [Validation is strict](./0003-validation-is-strict.md) | In effect |
| 4 | [An observed path is settled as a file or a directory](./0004-an-observed-path-is-settled-as-a-file-or-a-directory.md) | In effect |
| 5 | [Only enumerating a directory depends on its entries](./0005-only-enumerating-a-directory-depends-on-its-entries.md) | In effect |
| 6 | [The kernel is asked what a file descriptor is](./0006-the-kernel-is-asked-what-a-file-descriptor-is.md) | In effect |
| 7 | [No system calls of our own in a monitored program](./0007-no-system-calls-of-our-own-in-a-monitored-program.md) | Decided, partly implemented |
| 8 | [The monitor attaches to the program it starts](./0008-the-monitor-attaches-to-the-program-it-starts.md) | In effect |

A record has four parts: Context, Decision, Consequences and Revisit. Number them in order and do not reuse a number. A decision that is replaced stays, with a link to the one that replaced it.
