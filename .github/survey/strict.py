"""Survey only, not for merging. Does strict Soup (pull request 454) work with real MSVC and
the extensions that approve vctip.exe? The checkouts soup, soup-cpp, soup-c and soup-test are
next to each other. Nothing is published, the package locks are changed in the checkout."""
import json, os, pathlib, re, shutil, subprocess, sys, time

HERE = pathlib.Path(__file__).resolve().parent
WORK = pathlib.Path(os.environ["SURVEY_ROOT"]).resolve()
ROOT = WORK / "soup"
LOGS = pathlib.Path(os.environ["SURVEY_LOGS"])
LOGS.mkdir(parents=True, exist_ok=True)
SOUP = os.environ["SURVEY_SOUP"]
FLAG = "-warnLeftBehind"
FLAVORS = ["Debug", "Release"]
NOT_APPROVED = "left a process running that is not approved and was ended: "
APPROVED = "left an approved process running that was ended: "
TOOLS = ("cl.exe", "link.exe", "parse-modules.exe")
DETACHED = 0x8

C = ["c/build-extension/application", "c/console-application", "c/dynamic-library/application",
     "c/static-library/application", "c/windows-application"]
INTEROP = ["interop/cpp-to-c/application", "interop/csharp-to-c/application",
           "interop/csharp-to-cpp/application"]
CSHARP = ["csharp/build-extension/application", "csharp/console-application",
          "csharp/library/application"]
CPP = ["cpp/build-extension/application", "cpp/console-application",
       "cpp/dynamic-library/application", "cpp/generate/application",
       "cpp/header-library/application", "cpp/module-dynamic-library/application",
       "cpp/module-interface", "cpp/module-partitions", "cpp/parse-json",
       "cpp/static-library/application", "cpp/directx", "cpp/windows-application"]
rows = []


def entry_end(text, start):
    """The end of the table that starts at the first brace after start"""
    depth = 0
    for i in range(text.index("{", start), len(text)):
        depth += (text[i] == "{") - (text[i] == "}")
        if depth == 0:
            return i + 1
    raise ValueError("unbalanced")


def use_local(lock, packages):
    """Point entries of a package lock at a local folder instead of a published version"""
    text = lock.read_text(encoding="utf-8")
    changed = 0
    for name, folder in packages.items():
        path = os.path.relpath(folder, lock.parent).replace("\\", "/") + "/"
        at = text.find(f"'{name}': {{")
        while at >= 0:
            end = entry_end(text, at)
            entry = text[at:end]
            closure = re.search(r"Build: '\w+', Tool: '\w+'", entry)
            new = f"'{name}': {{ Version: '{path}'" + (f", {closure[0]}" if closure else "") + " }"
            text = text[:at] + new + text[end:]
            changed += 1
            at = text.find(f"'{name}': {{", at + len(new))
    if changed:
        lock.write_text(text, encoding="utf-8")
    return changed


def use_branch_extensions():
    extensions = {
        "soup|cpp": WORK / "soup-cpp/code/extension",
        "soup|c": WORK / "soup-c/code/extension",
        "mwasplund|soup-test-cpp": WORK / "soup-test/cpp/test-build",
    }
    locks = [p for p in ROOT.rglob("package-lock.sml") if use_local(p, extensions)]
    # The lock of soup-test still has the published compiler, which it cannot work with
    count = use_local(WORK / "soup-test/cpp/test-build/package-lock.sml", {
        "soup|cpp-compiler": WORK / "soup-cpp/code/compiler/core",
        "soup|cpp-compiler-clang": WORK / "soup-cpp/code/compiler/clang",
        "soup|cpp-compiler-gcc": WORK / "soup-cpp/code/compiler/gcc",
        "soup|cpp-compiler-msvc": WORK / "soup-cpp/code/compiler/msvc",
    })
    print(f"{len(locks)} locks of soup and {count} entries of soup-test use the branches", flush=True)
    assert locks and count == 4


def make_tested():
    """A C++ package with tests. The lock is the one of a sample plus soup-test-cpp"""
    target = ROOT / "samples/cpp/survey-tested"
    if not target.exists():
        shutil.copytree(HERE / "tested", target)
        lock = (ROOT / "samples/cpp/console-application/package-lock.sml").read_text("utf-8")
        lock = lock.replace("samples-cpp-console-application", "survey-tested")
        cli = (ROOT / "code/client/cli/package-lock.sml").read_text("utf-8")
        at = cli.index("'mwasplund|soup-test-cpp': {")
        entry = cli[at:entry_end(cli, at)]
        path = os.path.relpath(WORK / "soup-test/cpp/test-build", target).replace("\\", "/")
        entry = re.sub(r"Version: '\.[^']*'", f"Version: '{path}/'", entry)
        lock = lock.replace("'soup|cpp': {", entry + "\n\t\t\t'soup|cpp': {", 1)
        (target / "package-lock.sml").write_text(lock, encoding="utf-8")
    return target


def tool_of(line):
    m = re.match(r"\d+>Execute: \[.*?\] (.*?\.exe|\S+)", line)
    return re.split(r"[\\/]", m[1])[-1] if m else None


def build(name, path, flavor, *extra, passes=True, approved=True, runs=None, has=(), has_not=(),
          published=False, detached=False, parallel=False, restore=True):
    label = f"{name} {flavor}"
    log = LOGS / (re.sub(r"[^A-Za-z0-9]+", "_", label) + ".log")
    if restore:
        r = subprocess.run([SOUP, "restore", str(path)], capture_output=True, text=True,
                           errors="replace")
        if r.returncode:
            print(r.stdout[-3000:], r.stderr[-1000:], flush=True)
    command = [SOUP, "build", str(path), "-flavor", flavor, "-v:d", *extra]
    if not parallel:
        command += ["-p", "1"]
    start = time.time()
    with open(log, "wb") as out:
        try:
            code = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                                  timeout=3000, creationflags=DETACHED if detached else 0).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
    text = log.read_text(errors="replace")
    lines = text.splitlines()
    ops = {t: 0 for t in TOOLS}
    for line in lines:
        if tool_of(line) in ops:
            ops[tool_of(line)] += 1
    total = sum(ops.values())
    good = [l for l in lines if APPROVED in l]
    bad = [l for l in lines if NOT_APPROVED in l]
    problems = []
    if (code == 0) != passes:
        problems.append(f"exit code {code}")
    if runs is not None and (total > 0) != runs:
        problems.append(f"{total} MSVC operations ran")
    if approved is True:
        if bad:
            problems.append(f"{len(bad)} not approved")
        # Tools that run at the same time share one vctip.exe, so count the ones that started
        started = sum("OnCreateProcess" in l and "vctip.exe" in l.lower() for l in lines)
        expected = started if parallel else total
        if len(good) != expected or any("vctip.exe" not in l.lower() for l in good):
            problems.append(f"{len(good)} approvals, expected {expected}")
        if parallel:
            print(f"    {started} vctip.exe started for {total} MSVC operations", flush=True)
    elif approved is False:
        if good:
            problems.append(f"{len(good)} approved")
        if any("vctip.exe" not in l.lower() for l in bad) or (runs and not bad):
            problems.append("does not name vctip.exe")
    problems += [f"no <{t}>" for t in has if t not in text]
    problems += [f"unexpected <{t}>" for t in has_not if t in text]
    old = re.search(r"[\\/]Wren[\\/]soup[\\/](c|cpp)[\\/][\d.]+|soup-test-cpp[\\/]0\.19", text)
    if not published and old:
        problems.append(f"uses the published {old[0]}")
    result = "FAIL" if problems else "PASS"
    observed = f"exit {code}, {ops}, approved {len(good)}, not approved {len(bad)}"
    rows.append(dict(result=result, case=label, expected="passes" if passes else "fails",
                     observed=observed, problems=problems))
    print(f"{result} {label}: {observed} {time.time() - start:.0f}s {problems or ''}", flush=True)
    for line in (bad + good)[:2]:
        print("   ", line[:400], flush=True)
    if problems:
        shown = [l for l in lines if "TouchFile" not in l and not re.match(r"\d+>([A-Z]:)?/", l)]
        print("\n".join(l[:500] for l in shown[-60:]), flush=True)
    return code


def baseline():
    for name, sample in (("C", "c/console-application"), ("C++", "cpp/console-application")):
        path = ROOT / "samples" / sample
        same = dict(approved=False, published=True)
        for flavor in FLAVORS:
            build(f"baseline {name} strict", path, flavor, passes=False, runs=True,
                  has=[NOT_APPROVED, "-warnLeftBehind"], **same)
            build(f"baseline {name} flag", path, flavor, FLAG, runs=True, has=[NOT_APPROVED], **same)
            build(f"baseline {name} flag again", path, flavor, FLAG, runs=False, **same)
            build(f"baseline {name} flag removed", path, flavor, passes=False, runs=True,
                  has=[NOT_APPROVED], **same)


def tested(**expected):
    for flavor in FLAVORS:
        build("package with tests", make_tested(), flavor, runs=True,
              has=["Run Tests", "Survey test ran"], **expected)


def csharp():
    for flavor in FLAVORS:
        for s in CSHARP:
            build(s, ROOT / "samples" / s, flavor, published=True, approved=None,
                  has=["csc.dll"], has_not=[APPROVED, NOT_APPROVED])


def samples(group):
    for flavor in FLAVORS:
        for s in group:
            build(s, ROOT / "samples" / s, flavor, runs=True)
            build(f"{s} again", ROOT / "samples" / s, flavor, runs=False, restore=False)


def git(*arguments):
    subprocess.run(["git", "-C", str(WORK / "soup-c"), *arguments], check=True)


def merge_dynamic_headers():
    """In this checkout only. The published soup|c 0.9.3 has this branch, main does not. The
    pull request and the branch only both change the version, so taking the other files of the
    branch is the merge."""
    git("checkout", os.environ["DYNAMIC_HEADERS_COMMIT"], "--",
        "code/extension/tasks/expand-source-task.wren",
        "code/extension/tasks/recipe-build-task.wren",
        "code/extension-tests/tasks/recipe-build-task-unit-tests.wren")
    git("status", "--short")


def self_build(flavor):
    build("monitor client", ROOT / "code/monitor/client", flavor, runs=True)
    if build("cli", ROOT / "code/client/cli", flavor, runs=True, has=["Run Tests"]) == 0:
        target = subprocess.run([SOUP, "target", str(ROOT / "code/client/cli"), "-flavor", flavor],
                                capture_output=True, text=True, check=True).stdout.strip()
        r = subprocess.run([str(pathlib.Path(target) / "bin/soup.exe"), "version"],
                           capture_output=True, text=True)
        print("built soup:", r.returncode, r.stdout.strip(), flush=True)
        rows.append(dict(result="FAIL" if r.returncode else "PASS", case=f"built soup runs {flavor}",
                         expected="passes", observed=r.stdout.strip(), problems=[]))


area = sys.argv[1]
if area == "baseline-csharp":
    baseline()
    csharp()
elif area == "c-interop":
    use_branch_extensions()
    samples(C + INTEROP)
elif area == "cpp":
    use_branch_extensions()
    samples(CPP)
    tested()
    path = ROOT / "samples/cpp/build-extension/application"
    build("no console", path, "Debug", "-force", detached=True, runs=True, has_not=["conhost"])
    build("parallel", ROOT / "samples/cpp/module-partitions", "Debug", "-force", parallel=True, runs=True)
elif area == "released":
    # An older Soup knows neither the approvals nor the error
    use_branch_extensions()
    old = dict(approved=None, has_not=[APPROVED, NOT_APPROVED])
    for s in ("c/console-application", "cpp/module-partitions", "cpp/dynamic-library/application",
              "interop/cpp-to-c/application"):
        for flavor in FLAVORS:
            build(f"released soup {s}", ROOT / "samples" / s, flavor, runs=True, **old)
    tested(**old)
elif area == "released-c-cause":
    # Is the crash of the C libraries older than the pull request?
    use_branch_extensions()
    libraries = ("c/static-library/application", "c/dynamic-library/application")
    crash = "Null does not implement 'iterate(_)'"
    pull_request = os.environ["SOUP_C_COMMIT"]
    git("checkout", "--quiet", os.environ["SOUP_C_BASE_COMMIT"])
    for s in libraries:
        build(f"soup-c main, released soup {s}", ROOT / "samples" / s, "Debug", passes=False,
              approved=None, has=[crash])
    git("checkout", "--quiet", pull_request)
    merge_dynamic_headers()
    for s in libraries:
        build(f"soup-c merged, released soup {s}", ROOT / "samples" / s, "Debug", runs=True,
              approved=None, has=["Expand Public Header Sets"], has_not=[crash, APPROVED, NOT_APPROVED])
elif area == "c-merged":
    use_branch_extensions()
    merge_dynamic_headers()
    samples(C + INTEROP)
elif area == "parallel":
    use_branch_extensions()
    for i in range(3):
        for s in ("cpp/module-partitions", "cpp/directx"):
            build(f"parallel {i} {s}", ROOT / "samples" / s, "Debug", "-force", parallel=True,
                  runs=True, restore=i == 0)
    build("parallel cli", ROOT / "code/client/cli", "Release", parallel=True, runs=True,
          has=["Run Tests"])
elif area.startswith("self-"):
    use_branch_extensions()
    self_build(area[5:])
else:
    sys.exit("unknown area " + area)

text = "\n".join([f"## {area}", "", "| result | case | expected | observed | problems |",
                  "|---|---|---|---|---|"] + [
    f"| {r['result']} | {r['case']} | {r['expected']} | {r['observed']} | {'; '.join(r['problems'])} |"
    for r in rows]) + "\n"
print(text)
(LOGS / "report.md").write_text(text, encoding="utf-8")
(LOGS / "report.json").write_text(json.dumps(rows, indent=1), encoding="utf-8")
with open(os.environ.get("GITHUB_STEP_SUMMARY", os.devnull), "a", encoding="utf-8") as f:
    f.write(text)
sys.exit(any(r["result"] == "FAIL" for r in rows))
