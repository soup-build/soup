# Build Operation

The smallest unit of work that makes up the build graph produced during the generate phase. The operation contains the working folder, executable, command line arguments and declared input and output files. The input/output set are used to combine individual operations into a Directed Acyclic Graph (DAG) that is required for a well structured build.

## Creating an operation
A [Build Extension](build-extension.md) creates operations through the `Soup` class of the `soup` module:

```wren
Soup.createOperation(title, executable, arguments, workingDirectory, declaredInput, declaredOutput)
Soup.createOperation(title, executable, arguments, workingDirectory, declaredInput, declaredOutput, approvedProcesses)

Soup.createPreprocessorOperation(title, executable, arguments, workingDirectory, declaredInput)
Soup.createPreprocessorOperation(title, executable, arguments, workingDirectory, declaredInput, approvedProcesses)
```

The versions with `approvedProcesses` need a version of Soup that has them, see [Supporting older versions of Soup](#supporting-older-versions-of-soup).

## Approved processes
Every process an operation starts has to end with it, see [No build servers or daemons](../decisions/0002-no-build-servers-or-daemons.md). A process that is still running when the main process of the operation exits is ended and the operation fails. The approved processes of an operation are the ones a tool is known to leave behind and that cannot be turned off. When every process that is left is approved the operation succeeds, with a warning that has the reason for each. When one is not, the error names it.

```wren
Soup.createOperation(
  title,
  program.toString,
  arguments,
  workingDirectory.toString,
  inputFiles,
  outputFiles,
  [
    {
      "Name": "helper.exe",
      "Reason": "The tool starts it to report usage and has no option to turn it off.",
    },
  ])
```

* **Name** is the file name of the executable, without a directory. The whole name has to match, there are no wildcards. Windows ignores the case of the letters A to Z.
* **Reason** says why the process has to exist. It cannot be empty.

The generate phase fails when a name is empty or has a directory, when a reason is empty, or when a name is listed twice.

The name is the one of the file that runs. On Linux that is the file a symbolic link leads to, and for a script it is the interpreter. A process that cannot be identified is reported as `<unidentified>` and is never approved, for example a Linux program that makes itself non-dumpable.

On Linux a process starts as a copy of its parent and becomes another program with `exec`. The monitor waits up to one second for that after the main process has exited, so a helper that was started last is reported under its own name. The new program is stopped before it runs any code. A copy that never calls `exec` and ends by itself in that time is not reported, although it was still running when the main process exited. What it did is recorded like the rest of the operation. The result depends on time here: the same copy is reported when it takes longer than the second. A copy that is still there after it and has not called `exec`, such as a subshell or a program that forks itself into the background, is reported as `<unidentified>`: nothing tells it from one that is about to start a program. It cannot be approved.

A child that the operation itself ended is not left behind, also when it is not gone yet when the main process exits. One that catches, ignores or blocks the signal and keeps running is, also when it ends by itself a moment later. On Linux the C library blocks every signal for a moment while it starts a thread. A process in that state gets up to a second to end from the signal. One that blocks every signal in the same way without the C library, and ends by itself in that time, is not reported.

The names of the processes that were left behind are stored with the result of the operation. The operation runs again when one of them is not approved any more, or was only accepted because of `-warnLeftBehind`.

### Supporting older versions of Soup
A Soup without approved processes aborts the generate phase when an extension calls a version with `approvedProcesses`. One that has them marks the `Soup` class with the runtime attribute `#!approvedProcesses`. An extension that also has to run in an older Soup checks for it and calls the versions without `approvedProcesses` when it is missing:

```wren
class Approvals {
	static isSupported {
		var attributes = Soup.attributes
		if (attributes == null || attributes.self == null) return false
		var values = attributes.self[null]
		return values != null && values.containsKey("approvedProcesses")
	}
}
```

`Soup.attributes` is `null` when the class has no attributes. The attribute has no group, so its values are under the key `null`. The host that runs the tests of an extension, `soup-generate-test`, has the attribute too. It records the operations of both calls in `SoupTest.operations`, as a `SoupTestOperation` or a `SoupTestPreprocessorOperation`.
