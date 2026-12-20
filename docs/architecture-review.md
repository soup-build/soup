# Architecture Review: Security and Performance

Date: 2026-12-20

This review was done by reading the code. Nothing was built, run, or profiled, so the performance ordering is an estimate from the code, not a measurement. Opal (the path and process library) is not in this repo, so anything that depends on how `Path` normalises `..` is unconfirmed.

## Security concerns (most serious first)

### 1. Downloaded packages and artifacts are never verified

`code/generate-sharp/package-manager/closure-manager.cs` (`EnsurePackageDownloadedAsync`, `EnsureArtifactDownloadedAsync`) downloads, extracts and installs without hashing anything. The lock file digest is only used as a URL parameter and folder name. Prebuilt artifacts are executables and build extensions that then run on the user's machine, so integrity rests entirely on TLS and the server. Anything already in `~/.soup/packages` is also trusted as-is.

### 2. Linux has no sandbox

`LinuxMonitorProcessManager` (`code/monitor/host/linux/linux-monitor-process-manager.h`) discards `allowedReadAccess`, `allowedWriteAccess` and the environment map; the ptrace monitor only observes. It also misses much of what it should observe:

- `execve` is not traced, and neither are `stat`/`access`/`readlink`, `unlinkat`, `symlink` or `truncate`.
- `dirfd` and child `chdir` are ignored, so relative paths resolve against the wrong directory.
- Paths over 1024 bytes are silently truncated (`ReadNullTerminatedStringValue`).
- Failed write-only opens are recorded as outputs.

### 3. The Windows sandbox is bypassable

It is in-process Detours, so it only guides cooperative tools. Specific holes in `code/monitor/client/file-system-access-sandbox.h`:

- `IsPipe` allows any path starting with `\\.\`, so `\\.\C:\anything` passes both read and write checks.
- `IsAllowed` treats an open as a write only if `GENERIC_WRITE` is set; `FILE_WRITE_DATA`, `FILE_APPEND_DATA`, `DELETE` and `GENERIC_ALL` are checked as reads.
- No `Nt*` functions are hooked, so direct ntdll calls skip it entirely.
- Allowed-path matching is a raw string prefix.

### 4. Evaluate trusts on-disk state in the output folder

The `.soup/` graph and result files carry the commands and each operation's own read/write access lists. The access check runs only at generate time (`code/generate/operation-graph-generator.h`). A repo that ships a crafted `out/` can therefore run arbitrary commands with self-granted access.

### 5. Build extensions can run any executable

The Wren surface is well contained (state loading, `createOperation`, logging only). But `createOperation` accepts any executable path, there is no network isolation, and a transitive `Build` dependency gets this power.

### 6. `publish` zips the whole working directory

`AddPackageFiles` in `package-manager.cs` excludes only `out`, `.git` and `package-lock.sml`, so `.env` files, keys and editor state get uploaded. There is no ignore file.

### 7. Smaller hardening items

- The binary readers allocate from an untrusted 32-bit length before bounds-checking (for example `ReadString` in `operation-graph-reader.cpp`).
- `ReadStringValue` in `windows-detour-event-listener.h` runs an unbounded `strlen` on child-supplied message content.
- `MessageBuilder` bumps `ContentSize` before its overflow check, and the `MessageSender` destructor still sends the oversized message.
- The monitor named pipe has a predictable name and no `FILE_FLAG_FIRST_PIPE_INSTANCE`.
- Language keys from `package-lock.sml` go into store paths unvalidated.
- `~/.soup/.staging/` is shared and deleted by every run, so concurrent restores clobber each other.
- CI uses unpinned actions (`checkout@v2`, third-party `setup-soup@v1`) with no `permissions` block.

### Sound as written

HTTPS endpoints, loopback OIDC sign-in, strict package-name regexes, and .NET's zip extraction, which blocks path traversal.

## Performance bottlenecks (largest expected impact first)

### 1. Packages build strictly one at a time

`BuildRunner::BuildPackageAndDependencies` walks the dependency graph recursively and serially; parallelism exists only inside one package's operation graph. Each `Evaluate` call also spawns and joins a fresh thread pool, even for the single-operation generate graph. Scheduling independent packages concurrently on one shared pool is the biggest wall-clock win for multi-package builds.

### 2. Per-syscall monitoring overhead

- **Linux:** every traced syscall stops the child twice, and paths are read 8 bytes at a time with `PTRACE_PEEKDATA` (about 13 extra syscalls for a 100-character path). `process_vm_readv` is the cheap fix; seccomp user-notify or an `LD_PRELOAD` shim is the structural one.
- **Windows:** 388 detours each send a synchronous pipe message under a global mutex, including calls that carry no dependency information (`AreFileApisANSI`, `CompareFileTime`). Dropping those and batching messages would cut this.

### 3. Child output draining stalls builds

- **Windows:** stdout/stderr are read only when the worker's 1-second wait times out, so a tool that fills the 64 KB pipe without file activity blocks for up to a second each time.
- **Linux:** output is drained only every 100 trace events, and the pipes are created `O_NONBLOCK` on both ends, so a chatty child gets `EAGAIN` on its own stdout.

### 4. Generate cost per package

- Each package spawns a monitored generate process with a fresh Wren VM per extension script.
- `FinalizeState` copies a whole `std::set` per child-pair comparison (`auto childRecursiveSet = recursiveChildren[secondChildId]`).
- A full child-closure cycle check runs on every added operation.
- Every operation stores and serialises the complete read/write access lists.

### 5. No top-level up-to-date check

A no-op build still reloads several state files per package and rebuilds and deep-compares the generate input table. It also recursively enumerates each package root; nothing in this repo excludes `out/` or `.git`, which is worth confirming because it would also feed output files into the generate input.

### 6. `FileSystemState` lock contention

`CheckFileWriteTime` does the `stat` while holding the exclusive lock, and `ToFileId` takes the exclusive lock even on a cache hit. Up-to-date checks across worker threads are effectively serialised.

### 7. Restore is serial

Downloads and extractions run one after another, behind a .NET process start.

### 8. Minor allocations

`SystemAccessTracker` returns its sets by value, and the evaluate engine builds diagnostic log strings for every operation regardless of log level.

## Bug found along the way

`GetDefaultParallelization` (`code/client/core/source/build/build-constants.cpp:108`) computes `floor(cores * 0.75)`, which is 0 on a single-core machine. No worker threads start, and the build reports "Nothing to do" without running anything.
