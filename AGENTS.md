# Agent Instructions

This file provides guidance for AI agents and coding assistants working in this repo.

## What this repo is

Soup is a cross-platform build system. A build runs in three phases: **declare** (SML `recipe.sml`, root recipe, local user config), **generate** (Wren build extensions emit an operation graph), **evaluate** (operations run under file-access monitoring for guaranteed incremental builds). Read `docs/architecture.md` before changing anything in `code/client/core`, `code/generate`, or `code/monitor`.

Soup builds itself: every package under `code/`, `samples/` has a `recipe.sml`, and the `soup` CLI on `PATH` is the build tool. There is no CMake or Makefile.

## Layout

| Path | What | Language |
|---|---|---|
| `code/client/cli` | the `soup` CLI (commands in `source/commands`, flags in `source/options`) | C++ modules |
| `code/client/core` | recipe, build graph, package, SML value-table logic; unit tests in `tests/` | C++ modules |
| `code/client/native`, `code/client/view` | native interop lib, GUI viewer | C++, C# |
| `code/generate` | `soup-generate` executable that runs build extensions | C++ |
| `code/monitor` | file-system access monitor (client/host/shared, per-OS dirs) | C++ |
| `code/sml`, `code/grammar` | SML parser (flex lexer, `sml.g4`) | C++ |
| `code/generate-sharp` | `swhere`, `package-manager`, `migrate`, `opal`, `utilities` + xUnit tests, one `.sln` | C# (net10.0) |
| `code/tools` | `bootstrap`, `copy`, `mkdir`, `print`, `build-database`, `bsp` helper executables | C++ |
| `samples/` | `c`, `cpp`, `csharp`, `interop` example packages; CI builds them all | mixed |
| `scripts/{linux,windows}` | release/bootstrap scripts (`build`, `bootstrap`, `install`, ...) | bash / cmd |
| `docs/` | user and architecture docs; `docs/decisions/` holds the design decisions; `docs/agents/` holds agent-skill config | md |

## Build and test

Requires `soup`, `swhere`, .NET SDK 10, and clang 22+ (or GCC) on `PATH`; run `swhere` once to register toolchains. The devcontainer has all of this. Always pass `-flavor Debug` (or `Release`) the way CI does.

```bash
soup restore code/client/cli/ && soup build code/client/cli/ -flavor Debug   # ~4 min cold
soup run code/client/cli/ -flavor Debug -- version
dotnet test -c Debug code/generate-sharp/generate-sharp.sln                   # C# tests
```

- **C++ unit tests** are built by `soup build` as a `TestHarness` binary next to the package output. After building `code/client/cli/`, run `out/cpp/local/soup-core/*/*/bin/tests/TestHarness` (211 tests). `soup` has no `test` command.
- **Process monitor tests** run a test program under the monitor: `./scripts/linux/test-monitor Debug`, or `scripts\windows\test-monitor.cmd Debug` on Windows (see `docs/monitor-tests.md`). Run them after a change under `code/monitor/host/`.
- **Left behind tests** build a package whose extension leaves a process running with the `soup` of this repo: `python3 scripts/test-left-behind.py Debug`, after building `code/client/cli/` (on Windows also after `test-monitor`).
- **Generate host tests** run small Wren scripts in the hosts of `soup-generate` and `soup-generate-test`: `./scripts/linux/test-generate-host Debug`, or `scripts\windows\test-generate-host.cmd Debug` on Windows. Run them after a change to the `soup` module in either host.
- `.github/workflows/main.yml` is the source of truth for what must pass: CLI, `generate-test`, `client/native`, `tools/print`, `generate-sharp/migrate`, the dotnet solution, and every sample except Windows-only ones.
- Use the `soup-build-test` skill to run any of these by area.
- Build output goes to `/out/` (gitignored); package cache is `~/.soup/`.

### Known environment gotchas

- **`module file ... built from a different branch than the compiler`**: the devcontainer installs clang from the nightly apt.llvm.org snapshot, so a package upgrade replaces the compiler in place and clang then rejects every `.pcm` an older build wrote. Soup does not rebuild them: the upgraded compiler has the timestamp of its package, which is older than the last build, and Soup only rebuilds for an input that is newer (issue #430). Rebuild with `-force` (`soup build <path> -flavor Debug -force`, ~8 min for the CLI). This also rebuilds cached packages in `~/.soup/out`.
- **`Missing SDK Nuget`**: `swhere` only registers the Nuget SDK when `~/.nuget/packages` exists. Run `dotnet restore code/generate-sharp/generate-sharp.sln && swhere` once in a new container.
- An operation that leaves a process running that its build extension did not approve fails the build. `-warnLeftBehind` on `soup build`, `run` and `release` only warns, until the extensions have their approvals.
- `File ... observed as both input and output` warnings during builds are pre-existing noise.
- Windows-only samples (`windows-application`, `directx`) cannot build on Linux.

## GitHub access

The devcontainer installs `gh`. `GH_TOKEN` is expected to be set directly in the container's environment (the devcontainer does not define or forward it). On every start, `gh auth setup-git` runs if the variable is present, registering `gh` as git's credential helper, so `git push` and all `gh` commands (`gh pr create`, `gh issue ...`) use the token with no login step.

- Token scopes: fine-grained needs Contents, Pull requests and Issues (read/write); classic needs `repo`.
- If `GH_TOKEN` is not set, the container prints a warning on start, `gh` reports "not logged in" and `git push` fails to authenticate. Do not work around it by writing credentials to disk. Ask the user to set `GH_TOKEN` in the container, then run `gh auth setup-git` (or restart the container).
- Git identity is not configured by the container beyond what VS Code copies from the host. If `git commit` says "Author identity unknown", ask the user rather than inventing one.
- Never print or commit the token.

## Browser VS Code

The devcontainer installs a pinned, digest-checked [openvscode-server](https://github.com/gitpod-io/openvscode-server) at `/opt/openvscode-server`. On every start `.devcontainer/openvscode-server.sh` launches it detached on `127.0.0.1:3000` with the repo open, no connection token, and workspace trust disabled; the log is `~/.openvscode-server/server.log`.

- Reach it only through a Cambium preview of port 3000. The preview label is the access control: the port is never published and `portsAttributes` disables auto-forwarding, because anyone who reaches it gets a shell as `vscode`. Do not publish or forward the port, and do not add `--host 0.0.0.0`.
- Settings and extensions come from `customizations.vscode` in `devcontainer.json` and are rewritten on each start. Change them there, not in the browser's Remote settings. Extensions install from Open VSX (currently clangd and the C# extension).
- Upgrading: Renovate opens a PR that bumps `OPENVSCODE_SERVER_RELEASE` (the full release tag) and `OPENVSCODE_SERVER_SHA256` together in the `Containerfile`. To bump by hand, change both (the digest is the release asset's SHA-256).

## Dependency updates

- **Renovate** (`renovate.json`, run daily by `.github/workflows/renovate.yml`) updates only the pins it is configured for: the `version` options of the `claude-agent-acp`, `opencode` and `neovim` features in `devcontainer.json`, and openvscode-server in the `Containerfile`. Add a `customManagers` entry for any new pin. `llvm_version` and the base image stay manual, because a clang bump needs a `-force` rebuild.
- **Dependabot** (`.github/dependabot.yml`) updates the feature references in `devcontainer.json` and `devcontainer-lock.json`.
- A start leaves an already-running server alone. To pick up changes, stop the `node ... server-main.js` process and rerun `sh .devcontainer/openvscode-server.sh`.

## Conventions

- C++: tabs, 100 col, `.clang-format` at the root (`clang-format-23`). C#: tabs, 100 col, `.editorconfig`. Files are `kebab-case`.
- C++ uses modules (`import Opal;`, `import Soup.Core;`); tests use `soup-test-assert`.
- Tests live beside the package (`tests/` dir) and mirror the source layout.
- Releasing bumps the version in `recipe.sml`, `version-command.h` and `Script.cs` (`docs/create-release.md`). Do not bump versions in ordinary PRs.
- Commit titles are short imperative sentences; the PR number is appended on merge, e.g. `(#426)`.
- Run `/soup-pr-check` before opening a PR.

## Design decisions

`docs/decisions/` records why the monitor and the evaluate engine work the way they do. Read the records before changing either, do not propose a change that goes against one without saying so, and add a record when a review settles a design question.

## Validation is strict

The monitor and the evaluate engine exist to make incremental builds correct, so a check that cannot be satisfied fails the build. The reasoning is in `docs/decisions/0003-validation-is-strict.md`.

- When the code cannot tell what an operation did (an argument it cannot read, a path it cannot resolve, an access it cannot attribute to a declared input or output), throw. Do not skip, log and continue, or guess. A skipped access is an operation that silently does not run again.
- Relax a check only for a verified repro: a real case that needs it, reproduced and covered by a test. "Programs might do this" is not a repro.
- Relax it for that case only, and say in the pull request what is now allowed that was an error before.
- A new check starts strict. If it breaks an existing build, that is the repro to look at, not a reason to drop the check.

## Agent skills

Project skills live in `.claude/skills/`:

- `soup-build-test`: build and test an area the way CI does (`scripts/run.sh <area>`).
- `soup-pr-check`: formatting, tests, and PR hygiene checklist.


### Issue tracker

Issues live in GitHub Issues at github.com/soup-build/soup. See `docs/agents/issue-tracker.md`.

### Triage labels

Default five-role vocabulary: needs-triage, needs-info, ready-for-agent, ready-for-human, wontfix. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context layout: one `CONTEXT.md` + `docs/adr/` at the repo root. See `docs/agents/domain.md`.
