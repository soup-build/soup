---
name: soup-pr-check
description: Pre-PR checklist for the Soup repo. Verifies formatting, runs the CI-equivalent builds and tests for the touched areas, and prepares the commit and pull request. Use before committing or opening a PR.
---

# Soup PR check

1. **Scope**: `git status` and `git diff main --stat`. Map each touched path to an area from the `soup-build-test` skill. Docs-only changes need no build.
2. **Format** touched files only (never reformat whole files; the diff must stay reviewable):
   - C++: `clang-format-23 --dry-run --Werror <files>` (config: `.clang-format`, tabs, 100 cols). Fix with `-i`.
   - C#: `dotnet format --verify-no-changes --include <files>` from `code/generate-sharp` (config: `.editorconfig`).
3. **Build and test** each touched area with `.claude/skills/soup-build-test/scripts/run.sh <area> Debug`. If a change affects shared build logic (`code/client/core`, `code/generate`, Wren extensions), also run `samples`. Add or update tests in the package's `tests/` dir for behavior changes.
4. **Docs**: if CLI flags, recipe keys or architecture changed, update `docs/cli/*.md`, `docs/architecture/*.md` or `docs/sml.md` in the same PR.
5. **Hygiene**: no files from `out/`, `compile_commands.json`, or `.vscode/settings.json`; no version bumps (releases do that, see `docs/create-release.md`); no changes to `package-lock.sml` unless dependencies changed on purpose.
6. **Commit and PR** (only when asked): short imperative title, body with Summary and a Test plan listing exactly which areas ran and their results, including any known environment failures. Open with `gh pr create --base main`. Link issues with `Closes #N`. Follow `docs/agents/issue-tracker.md` for labels.
