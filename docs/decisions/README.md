# Design Decisions

Each file records one decision about how Soup works: what was decided, why, and what it would take to change it. Read the ones that touch your change before you change the monitor or the evaluate engine, and add one when a review settles a design question.

| # | Decision | Status |
|---|---|---|
| 1 | [Observed access decides what is out of date](./0001-observed-access-decides-what-is-out-of-date.md) | In effect |
| 2 | [No build servers or daemons](./0002-no-build-servers-or-daemons.md) | Decided, partly implemented |
| 3 | [Validation is strict](./0003-validation-is-strict.md) | In effect |
| 5 | [The entries of a directory are an input when they are listed](./0005-the-entries-of-a-directory-are-an-input-when-they-are-listed.md) | Decided, implemented on Linux by #456 and #460 |

A record has four parts: Context, Decision, Consequences and Revisit. Number them in order and do not reuse a number. A decision that is replaced stays, with a link to the one that replaced it.
