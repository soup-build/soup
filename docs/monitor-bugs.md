# Monitor Bugs to Fix

Known bugs of the Windows monitor, in the order to fix them. The first three are found by tests that are skipped on Windows until they are fixed. Remove an entry, and its skip, with the pull request that fixes it, and remove this file with the last one.

The rule for a fix is in [`decisions/0003-validation-is-strict.md`](decisions/0003-validation-is-strict.md): report what happened, do not guess. How to run the tests is in [`monitor-tests.md`](monitor-tests.md). The host code is in `code/monitor/host/windows/windows-system-access-monitor.h`, the client code in `code/monitor/client/windows/functions/overrides/`.

| Order | Bug | Skipped cases | Effect |
|---|---|---|---|
| 1 | [Failed opens, copies and moves](#1-failed-opens-copies-and-moves) | 7 | An input can be lost |
| 2 | [Results compared with the wrong value](#2-results-compared-with-the-wrong-value) | 2 | A missing file is reported as there |
| 3 | [Process without a name](#3-process-without-a-name) | 5 | The log is wrong, and `VCTIP.EXE` is not recognized |
| 4 | [Relative paths](#4-relative-paths) | None, needs a test | The wrong file can be tracked |
| 5 | [Moves that succeed](#5-moves-that-succeed) | None | The old name is an input |
| 6 | [Failed deletes](#6-failed-deletes) | None, needs a test | Nothing is reported |
| 7 | [Template directory](#7-template-directory) | None, needs a test | An input is not reported |

The first three come first because their tests are skipped, which also skips what those tests checked before. By effect alone 4 is the most serious, and it does not depend on the others.

## 1. Failed opens, copies and moves

- **Seen:** opening a directory without `FILE_FLAG_BACKUP_SEMANTICS` fails with access denied and is reported as `read: <directory> missing`, but the directory is there. `CopyFileW` of a directory reports the source as `missing` and `write: <target>`, but nothing was written. The code for a failed move does the same.
- **Cause:** the host only knows whether the call succeeded, not why it failed.
- **Effect:** the engine does not use a `missing` read, so an input that is there is lost. The target is recorded as an output that does not exist.
- **Fix:** send the error code from the client and use it in the host, as `TouchCreateDirectory` does since #525. Decide what a failed open for writing reports too, it is a write today.
- **Skipped:** `CreateFile_DirectoryWithoutBackup_IsReportedAsUnknown` (5 cases), `FileCalls_Directory_FailAndAreNotReportedAsFile`, `FileCalls_Junction_FailAndAreNotReportedAsFile`. Each needs a `VerifyEvent` for the right event.

## 2. Results compared with the wrong value

- **Seen:** `GetFileAttributesTransactedA` and `GetFileAttributesTransactedW` report a missing file as `exists`.
- **Cause:** they return a `BOOL`, and the host compares it with `INVALID_FILE_ATTRIBUTES`.
- **Fix:** use the result as true or false.
- **Also:** `OnCopyFile2` compares an `HRESULT` with `INVALID_HANDLE_VALUE`, so a failed copy looks like one that worked. This was found by reading the code. Add a test for it.
- **Skipped:** the two transacted cases of `GetFileAttributes_Missing_IsReportedAsUnknown`.

## 3. Process without a name

- **Seen:** `process: ` with nothing after it, when a program is started with only a command line.
- **Cause:** the client sends `lpApplicationName`, which is null for such a call. `process-threads-api.h` has a `TODO` for it.
- **Effect:** the engine only logs the name. The client also uses this name to leave `VCTIP.EXE` unmonitored, so that is not recognized when it is started this way.
- **Fix:** take the name from the command line, for `CreateProcessA` and `CreateProcessW`.
- **Skipped:** the five `LeftBehind_*` tests of `process-tests.h`, on Windows only. Until then nothing tests there that processes left behind are ended. Each needs a `VerifyEvent` for the process, in `Platform::GetLeaveBehindEvents`.

## 4. Relative paths

- **Seen:** a relative path is reported as the program wrote it, such as `read: ./soup-monitor-test-started missing`, also by a child with another working directory.
- **Effect:** the engine resolves it against the working directory of the operation. For a child that runs in another directory that can be the wrong file, and a change to the right one does not run the operation again. This follows from the code, it was not reproduced in a build.
- **Fix:** make the path absolute in the client, which knows the working directory at the time of the call.
- **Test:** add one that starts a child in another directory and reads a relative path.

## 5. Moves that succeed

- **Seen:** the old name is reported as a read and never as gone.
- **Fix:** #537 reports a rename. Nothing is left to do when it is merged, apart from the failed move in 1. Its change to `VerifyCallsOnEitherKind` conflicts with the check for unexpected accesses: expect the `rename:` event and keep `VerifyNoRemainingEvents()`.

## 6. Failed deletes

- **Seen:** `DeleteFile*` that fails reports nothing. Before #507 it was reported as a delete.
- **Fix:** report a read that says whether the path is there, from the error code, as #525 does for directories.

## 7. Template directory

- **Seen:** `CreateDirectoryEx*` does not report the template directory that it reads.
- **Fix:** report it as a read.
