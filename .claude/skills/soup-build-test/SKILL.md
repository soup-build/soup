---
name: soup-build-test
description: Build and test an area of the Soup repo (cli, core C++ tests, generate-test, native, tools, dotnet, migrate, samples) exactly the way CI does. Use when asked to build, test, verify a change, or reproduce a CI failure.
---

# Build and test Soup

Run the helper instead of hand-typing `soup` commands, so flavor, restore order and test discovery match `.github/workflows/main.yml`:

```bash
.claude/skills/soup-build-test/scripts/run.sh <area> [Debug|Release]
```

| Area | Runs | Use when you changed |
|---|---|---|
| `cli` | restore + build `code/client/cli`, then `soup version` (~4 min cold; builds core, generate, monitor too) | anything under `code/client`, `code/generate`, `code/monitor`, `code/sml` |
| `core-tests` | the 211-test C++ `TestHarness` produced by the `cli` build | `code/client/core` (run after `cli`) |
| `generate-test` | `code/generate-test` | `code/generate` |
| `native` | `code/client/native` | native interop |
| `tools` | `code/tools/print` | `code/tools` |
| `dotnet` | restore, build, test `generate-sharp.sln` (128 xUnit tests) | `code/generate-sharp` |
| `migrate` | `code/generate-sharp/migrate` | migrate tool |
| `samples` | the samples for this platform, through `scripts/linux/build-samples` or `scripts\windows\build-samples.cmd` | build extensions, Wren scripts, recipe semantics |
| `all` | everything above | before a large PR |

## Rules

- Pick the narrowest area that covers the change; `cli` then `core-tests` is the default for C++ changes. Report the actual pass/fail counts.
- Stale module errors (`module file ... built from a different branch than the compiler`) are an environment problem. Re-run with `FORCE=1 ...run.sh cli Debug` (about 8 min). Do not edit code to fix them.
- `Missing SDK Nuget` means `swhere` ran before any `dotnet restore`. Run `dotnet restore code/generate-sharp/generate-sharp.sln && swhere` once, then build again.
- Windows-only samples (`windows-application`, `directx`) are skipped on Linux.
- Builds are slow. Run long ones in the background and read the log tail rather than streaming everything.
- Build artifacts go to `out/` (gitignored). Never commit them.
