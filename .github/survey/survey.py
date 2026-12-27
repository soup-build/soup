"""Survey only, not for merging. Builds packages with the soup on PATH at diagnostic
verbosity and reports every operation that left a process running (issue 451)."""
import collections, json, os, pathlib, re, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET

WIN = os.name == "nt"
ROOT = pathlib.Path(__file__).resolve().parents[2]
LOGS = pathlib.Path(os.environ["SURVEY_LOGS"])
LOGS.mkdir(parents=True, exist_ok=True)
SOUP = os.environ["SURVEY_SOUP"]
FLAVORS = ["Debug", "Release"]
WARNING = re.compile(r"(\d+)>.*?(\d+) process\(es\) of the operation had not exited(.*)")
SUSPECTS = {"vctip.exe", "mspdbsrv.exe", "vbcscompiler.exe", "conhost.exe", "openconsole.exe"}

C = ["c/build-extension/application", "c/console-application", "c/dynamic-library/application",
     "c/static-library/application"]
CS = ["csharp/build-extension/application", "csharp/console-application",
      "csharp/library/application"]
INTEROP = ["interop/cpp-to-c/application", "interop/csharp-to-c/application",
           "interop/csharp-to-cpp/application"]
CPP = ["cpp/build-extension/application", "cpp/console-application",
       "cpp/dynamic-library/application", "cpp/generate/application",
       "cpp/header-library/application", "cpp/module-dynamic-library/application",
       "cpp/module-interface", "cpp/module-partitions", "cpp/parse-json",
       "cpp/static-library/application"]
if WIN:
    C.append("c/windows-application")
    CPP += ["cpp/directx", "cpp/windows-application"]
SELF = ["code/client/cli", "code/generate-test", "code/client/native", "code/tools/print",
        "code/generate-sharp/migrate"]

builds, hits, failures = [], [], []
operations = collections.Counter()
flags = collections.defaultdict(collections.Counter)


def tool_name(command):
    exe = re.split(r"[\\/]", command[0])[-1]
    if exe.lower() in ("dotnet", "dotnet.exe"):
        for a in command[1:]:
            if a.lower().endswith(".dll") or a.lower().endswith('.dll"'):
                return exe + " " + re.split(r"[\\/]", a.strip('"'))[-1]
    return exe


FLAG = re.compile(r"^[-/](Z7|Zi|ZI|FS|Fd.*|Gm.*|debug.*|pdb.*|incremental.*|shared.*|keepalive.*"
                  r"|g|g\d|MTd?|MDd?)$", re.I)


def parse(log, label, flavor):
    current = {}
    count = collections.Counter()
    text = log.read_text(errors="replace")
    pattern = re.compile(r"(\d+)>Execute: \[(.*?)\] (.*)")
    title = {}
    previous = {}
    found = 0
    for line in text.splitlines():
        m = pattern.match(line)
        if m:
            thread, rest = m.group(1), m.group(3)
            # An executable path may contain spaces
            e = re.match((r"(.*?\.exe|\S+)" if WIN else r"(\S+)") + r"(?: (.*))?$", rest)
            command = [e.group(1)] + (e.group(2) or "").split()
            tool = tool_name(command)
            current[thread] = tool
            title[thread] = previous.get(thread, "")
            count[tool] += 1
            for a in command[1:]:
                if FLAG.match(a):
                    where = tool
                    if tool == "writefile.exe":
                        where = "response file " + re.split(r"[\\/]", command[1])[-1]
                    flags[(where, flavor)][re.sub(r"(?i)^([-/](?:Fd|pdb:)).*", r"\1...", a)] += 1
        w = WARNING.match(line)
        if w:
            found += 1
            t = w.group(1)
            hits.append(dict(build=label, flavor=flavor, tool=current.get(t, "?"),
                             operation=title.get(t, "?"), count=int(w.group(2)),
                             text=line))
        p = re.match(r"(\d+)>(.*)", line)
        if p:
            previous[p.group(1)] = p.group(2)
    operations.update({(flavor, k): v for k, v in count.items()})
    return count, found


def build(path, flavor, label=None, extra=(), run=None, restore=True, required=True):
    path = pathlib.Path(path)
    label = label or path.relative_to(ROOT).as_posix()
    log = LOGS / (re.sub(r"[^A-Za-z0-9.]+", "_", f"{label}_{flavor}") + ".log")
    if restore:
        subprocess.run([SOUP, "restore", str(path)], stdout=subprocess.DEVNULL)
    command = [SOUP, "build", str(path), "-flavor", flavor, "-v:d", *extra]
    if (WIN or "leftover" in str(path)) and "-p" not in extra:
        command += ["-p", "1"]
    start = time.time()
    with open(log, "wb") as out:
        code = (run or (lambda c, o: subprocess.run(c, stdout=o, stderr=o).returncode))(
            command, out)
    count, found = parse(log, label, flavor)
    real = {k: v for k, v in count.items() if k != "writefile.exe"}
    builds.append(dict(build=label, flavor=flavor, code=code, ops=real, leftovers=found))
    print(f"[{'ok' if code == 0 else 'FAILED ' + str(code)}] {label} {flavor} "
          f"{time.time() - start:.0f}s leftovers={found} ops={real}", flush=True)
    if code != 0 and required:
        failures.append(f"{label} {flavor}")
        print("\n".join(log.read_text(errors="replace").splitlines()[-40:]), flush=True)
    return code


def detached(creationflags):
    def run(command, out):
        p = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=out, stderr=out,
                             creationflags=creationflags)
        return p.wait(timeout=900)
    return run


def make_leftover():
    """A copy of the C++ build extension sample whose tool leaves a process running"""
    target = ROOT / "samples/cpp/leftover"
    if not target.exists():
        shutil.copytree(ROOT / "samples/cpp/build-extension", target)
        shutil.copy(ROOT / ".github/survey/leftover-tool.cpp", target / "tool/main.cpp")
        for f in target.rglob("*"):
            if f.is_file() and f.suffix in (".sml", ".wren"):
                f.write_text(f.read_text(encoding="utf-8-sig").replace(
                    "samples-cpp-build-extension", "samples-cpp-leftover"), encoding="utf-8")
    return target / "application"


def audit_events():
    if not WIN:
        return
    raw = subprocess.run(
        ["wevtutil", "qe", "Security", "/f:xml",
         "/q:*[System[(EventID=4688 or EventID=4689)]]"], capture_output=True).stdout
    text = raw.decode("utf-8", "replace")
    ns = "{http://schemas.microsoft.com/win/2004/08/events/event}"
    started, alive, ended = collections.Counter(), {}, []
    for chunk in re.findall(r"<Event .*?</Event>", text, re.S):
        try:
            e = ET.fromstring(chunk)
        except ET.ParseError:
            continue
        when = e.find(f"{ns}System/{ns}TimeCreated").get("SystemTime")
        data = {d.get("Name"): d.text or "" for d in e.iter(ns + "Data")}
        if "NewProcessId" in data:
            base = lambda p: re.split(r"[\\/]", p)[-1].lower()
            name, parent = base(data["NewProcessName"]), base(data.get("ParentProcessName", ""))
            started[(name, parent)] += 1
            alive[data["NewProcessId"]] = dict(
                name=name, parent=parent, start=when, ppid=data["ProcessId"],
                command=data.get("CommandLine", ""))
        else:
            p = alive.pop(data["ProcessId"], None)
            if p:
                p.update(end=when, pid=data["ProcessId"], status=data.get("Status"))
                ended.append(p)
    (LOGS / "processes.json").write_text(json.dumps(ended, indent=1))
    lines = ["", "### Suspects started, from the Windows process audit log", "",
             f"{sum(started.values())} process starts recorded.", "",
             "| process | started by | count |", "|---|---|---|"]
    for (name, parent), n in sorted(started.items()):
        if name in SUSPECTS:
            lines.append(f"| {name} | {parent} | {n} |")
    lines += ["", "Compilers and linkers started:", "", "| process | started by | count |",
              "|---|---|---|"]
    for (name, parent), n in sorted(started.items()):
        if name in ("cl.exe", "link.exe", "lib.exe", "ml64.exe", "rc.exe", "dotnet.exe",
                    "csc.exe", "soup-generate.exe") or parent in ("cl.exe", "link.exe", "csc.exe"):
            lines.append(f"| {name} | {parent} | {n} |")
    return "\n".join(lines)


def report(title):
    lines = [f"## {title}", "", f"{len(builds)} builds, {len(hits)} operations left a process "
             f"running, failed builds: {failures or 'none'}", "",
             "### Operations that ran", "", "| flavor | tool | operations |", "|---|---|---|"]
    lines += [f"| {f} | {t} | {n} |" for (f, t), n in sorted(operations.items())]
    lines += ["", "### Leftovers", "", "| build | flavor | tool | operation | text |",
              "|---|---|---|---|---|"]
    lines += [f"| {h['build']} | {h['flavor']} | {h['tool']} | {h['operation']} | {h['text']} |"
              for h in hits[:200]]
    lines += ["", "### Debug, runtime and server flags seen", "",
              "| where | flavor | flags |", "|---|---|---|"]
    lines += [f"| {w} | {f} | {dict(c)} |" for (w, f), c in sorted(flags.items())]
    text = "\n".join(lines) + (audit_events() or "")
    print(text)
    (LOGS / "report.md").write_text(text)
    (LOGS / "report.json").write_text(json.dumps(dict(builds=builds, hits=hits), indent=1))
    with open(os.environ.get("GITHUB_STEP_SUMMARY", os.devnull), "a", encoding="utf-8") as f:
        f.write(text)


def samples(group):
    for flavor in FLAVORS:
        for s in group:
            build(ROOT / "samples" / s, flavor)


def set_opt_in(value):
    for view in ("/reg:32", "/reg:64"):
        for v in ("14.0", "15.0", "16.0", "17.0", "18.0"):
            subprocess.run(["reg", "add", rf"HKLM\SOFTWARE\Microsoft\VSCommon\{v}\SQM", "/v",
                            "OptIn", "/t", "REG_DWORD", "/d", str(value), "/f", view],
                           stdout=subprocess.DEVNULL, check=True)


def show_opt_in():
    for key in (r"HKLM\SOFTWARE\Microsoft\VSCommon", r"HKLM\SOFTWARE\Policies\Microsoft\VisualStudio"):
        for view in ("/reg:32", "/reg:64"):
            subprocess.run(["reg", "query", key, "/s", "/v", "OptIn", view])
    sys.stdout.flush()


def repeat():
    c, cpp = ROOT / "samples/c/console-application", ROOT / "samples/cpp/console-application"
    if WIN:
        import ctypes
        print("console window", ctypes.windll.kernel32.GetConsoleWindow(),
              "code page", ctypes.windll.kernel32.GetConsoleCP(), flush=True)
        show_opt_in()
    rounds = 20
    for flavor in FLAVORS:
        for i in range(rounds):
            build(c, flavor, f"repeat/{i}/c", ["-force"], restore=i == 0)
            build(cpp, flavor, f"repeat/{i}/cpp", ["-force"], restore=i == 0)
    if WIN:
        # The runner image may have the Visual Studio telemetry off, a developer machine
        # has it on by default, and vctip belongs to it
        set_opt_in(1)
        show_opt_in()
        for flavor in FLAVORS:
            for i in range(rounds):
                build(c, flavor, f"repeat-optin/{i}/c", ["-force"], restore=False)
                build(cpp, flavor, f"repeat-optin/{i}/cpp", ["-force"], restore=False)
        modes = {"detached-no-console": 0x8, "create-no-window": 0x08000000,
                 "new-console": 0x10}
        for name, value in modes.items():
            for flavor in FLAVORS:
                for i in range(3):
                    for s in ("c/console-application", "cpp/console-application",
                              "cpp/build-extension/application", "csharp/console-application"):
                        build(ROOT / "samples" / s, flavor, f"{name}/{i}/{s}", ["-force"],
                              detached(value), restore=i == 0)
    detector()


def detector():
    # Last, the detector itself, in every way soup was started above
    leftover = make_leftover()
    before = len(hits)
    for flavor in FLAVORS:
        build(leftover, flavor, "detector", ["-force"])
        if WIN:
            build(leftover, flavor, "detector-detached", ["-force"], detached(0x8))
            build(leftover, flavor, "detector-no-window", ["-force"], detached(0x08000000))
    expected = len(FLAVORS) * (3 if WIN else 1)
    seen = sum('samples-cpp-lef' in h['text'] for h in hits[before:])
    print(f"DETECTOR: expected {expected} warnings, saw {seen}", flush=True)
    if seen < expected:
        failures.append("detector")



def opt_out():
    """Does vctip still start with the Visual Studio telemetry turned off?"""
    set_opt_in(0)
    show_opt_in()
    for flavor in FLAVORS:
        for i in range(5):
            build(ROOT / "samples/c/console-application", flavor, f"optout/{i}/c", ["-force"],
                  restore=i == 0)
            build(ROOT / "samples/cpp/console-application", flavor, f"optout/{i}/cpp",
                  ["-force"], restore=i == 0)


area = sys.argv[1]
if area == "c-csharp-interop":
    samples(C + CS + INTEROP)
elif area == "cpp":
    samples(CPP)
elif area == "self":
    for flavor in FLAVORS:
        for s in SELF:
            build(ROOT / s, flavor)
elif area == "repeat":
    repeat()
elif area == "detector":
    detector()
elif area == "opt-out":
    opt_out()
else:
    sys.exit("unknown area " + area)
if area not in ("repeat", "detector"):
    # The same proof next to the samples: a job without it could not claim zero
    n = len(hits)
    build(make_leftover(), "Debug", "detector", ["-force"])
    seen = sum("samples-cpp-lef" in h["text"] for h in hits[n:])
    print(f"DETECTOR: expected 1 warning, saw {seen}", flush=True)
    if not seen:
        failures.append("detector")
report(f"{area} on {'Windows' if WIN else 'Linux'}")
sys.exit(1 if failures else 0)
