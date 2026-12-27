#!/usr/bin/env python3
"""Build a package whose build extension leaves a process running, with the soup of this repo.

Usage: test-left-behind.py [Debug|Release]

Needs a build of code/client/cli, on Windows also of code/monitor/client for x64 and x86 (the
test-monitor script builds those). The soup on the PATH restores the packages and finds the
builds, everything that is tested runs in the soup of this repo.
"""

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

IS_WINDOWS = os.name == "nt"

# The installed one, a script on Windows that is only found by its full name
INSTALLED_SOUP = shutil.which("soup") or "soup"
ROOT = pathlib.Path(__file__).resolve().parent.parent
FLAG = "-warnLeftBehind"
NOT_APPROVED = "left a process running that is not approved and was ended: "
APPROVED = "left an approved process running that was ended: "
REASON = "Reason: The test leaves it running"
HELP = "build with -warnLeftBehind"
RAN = "Leave Process"


def target_bin(package, *arguments):
    output = subprocess.run(
        [INSTALLED_SOUP, "target", str(ROOT / package), *arguments],
        check=True, capture_output=True, text=True).stdout
    return pathlib.Path(output.strip()) / "bin"


def install_soup(directory, flavor):
    """Put the build outputs in the folders where soup looks for them.

    There is no package manager on purpose. Release needs it to upload, so here it fails after
    the build and nothing can be published.
    """
    cli = target_bin("code/client/cli/", "-flavor", flavor)
    if IS_WINDOWS:
        directory.mkdir()
        for file in cli.glob("*.exe"):
            if file.name != "package-manager.exe":
                shutil.copy(file, directory)
        for architecture, bits in (("x64", "64"), ("x86", "32")):
            client = target_bin(
                "code/monitor/client/", "-architecture", architecture, "-flavor", flavor)
            shutil.copy(client / "monitor-client.dll", directory / f"monitor-client.{bits}.dll")
        return directory / "soup.exe"

    (directory / "bin").mkdir(parents=True)
    (directory / "lib/soup").mkdir(parents=True)
    shutil.copy(cli / "soup", directory / "bin/soup")
    shutil.copy(cli / "soup-generate", directory / "lib/soup/generate")
    return directory / "bin/soup"


class Test:
    def __init__(self, soup, packages, flavor, creation_flags):
        self.soup = soup
        self.application = packages / "application"
        self.flavor = flavor
        self.creation_flags = creation_flags

    def approve(self, is_approved):
        file = self.application / "recipe.sml"
        values = ("IsApproved: false", "IsApproved: true")
        content = file.read_text()
        file.write_text(content.replace(values[not is_approved], values[is_approved]))

    def check(self, name, command, *arguments, succeeds, has=(), has_not=(), path=None):
        # A file and not a pipe: a process that is still running would keep the pipe open
        with tempfile.TemporaryFile() as file:
            try:
                exit_code = subprocess.run(
                    [str(self.soup), command, str(path or self.application), *arguments],
                    stdin=subprocess.DEVNULL, stdout=file, stderr=subprocess.STDOUT,
                    timeout=120, creationflags=self.creation_flags).returncode
            except subprocess.TimeoutExpired:
                exit_code = None
            file.seek(0)
            output = file.read().decode(errors="replace")

        problems = [f"no <{text}>" for text in has if text not in output]
        problems += [f"unexpected <{text}>" for text in has_not if text in output]
        if exit_code is None:
            problems.append("does not end")
        elif succeeds is not None and (exit_code == 0) != succeeds:
            problems.append(f"exit code {exit_code}")
        print("FAIL" if problems else "PASS", name, *problems, flush=True)
        if problems:
            print(output, flush=True)
        return not problems

    def run(self):
        def build(name, *arguments, **expected):
            return self.check(name, "build", "-flavor", self.flavor, *arguments, **expected)

        self.approve(False)
        shutil.rmtree(self.application.parent / "out", ignore_errors=True)
        results = [
            build("strict", succeeds=False, has=[NOT_APPROVED, HELP], has_not=["conhost"]),
            build("flag", FLAG, succeeds=True, has=[NOT_APPROVED], has_not=[HELP, "conhost"]),
            build("flag, up to date", FLAG, succeeds=True, has_not=[RAN]),
            build("flag removed", succeeds=False, has=[NOT_APPROVED, HELP]),
        ]

        self.approve(True)
        results += [
            build("approved", succeeds=True, has=[APPROVED, REASON], has_not=[NOT_APPROVED]),
            build("approved, up to date", succeeds=True, has_not=[RAN]),
        ]

        self.approve(False)
        results.append(build("approval removed", succeeds=False, has=[NOT_APPROVED, HELP]))

        # A result without the monitor does not count, with the flag either
        self.approve(True)
        results += [
            build("not monitored", "-disableMonitor", succeeds=True),
            build("not monitored, then flag", FLAG, succeeds=True, has=[RAN, APPROVED]),
        ]
        self.approve(False)

        # The package has no program to run, only the build before it matters
        flavor = ("-flavor", self.flavor)
        missing = self.application / "missing"

        # The owner is part of the name in the lock
        lock = self.application / "package-lock.sml"
        content = lock.read_text()
        results += [
            self.check("run", "run", *flavor, succeeds=False, has=[NOT_APPROVED, HELP]),
            self.check("run, flag for the program", "run", *flavor, "--", FLAG,
                       succeeds=False, has=[NOT_APPROVED, HELP]),
            self.check("run, flag", "run", *flavor, FLAG,
                       succeeds=True, has=[NOT_APPROVED], has_not=[HELP]),
            self.check("restore, flag is not known", "restore", FLAG, path=missing,
                       succeeds=False, has=["Unrecognized argument"]),
        ]

        # The build ends with its duration when it succeeds. The upload after it cannot start,
        # soup does not report that with the same exit code on both platforms.
        lock.write_text(content.replace(
            "'left-behind-tests-application'", "'test|left-behind-tests-application'"))
        release = ("release", "-owner", "test", *flavor)
        results += [
            self.check("release", *release,
                       succeeds=False, has=[NOT_APPROVED, HELP], has_not=[" seconds"]),
            self.check("release, flag", *release, FLAG,
                       succeeds=None, has=[NOT_APPROVED, " seconds"], has_not=[HELP]),
        ]
        lock.write_text(content)
        return all(results)


def main():
    sys.stdout.reconfigure(errors="replace")
    flavor = sys.argv[1] if len(sys.argv) > 1 else "Debug"
    with tempfile.TemporaryDirectory(prefix="soup-left-behind-") as directory:
        directory = pathlib.Path(directory).resolve()
        soup = install_soup(directory / "soup", flavor)
        packages = directory / "packages"
        shutil.copytree(ROOT / "code/client/left-behind-tests", packages)

        # Build outside of the packages, or the next build finds the scripts there as source
        shutil.copy(ROOT / "root-recipe.sml", packages)
        subprocess.run([INSTALLED_SOUP, "restore", str(packages / "application")], check=True)

        print("Console of this process", flush=True)
        is_success = Test(soup, packages, flavor, 0).run()
        if IS_WINDOWS:
            # The way an IDE or a service can start soup. Every operation would leave a
            # conhost.exe without the hidden console that soup creates.
            print("No console", flush=True)
            flags = subprocess.DETACHED_PROCESS
            is_success = Test(soup, packages, flavor, flags).run() and is_success

    return 0 if is_success else 1


if __name__ == "__main__":
    sys.exit(main())
