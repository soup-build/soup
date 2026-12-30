# Luau C++ Build Task (prototype)
The build task from [soup-cpp](https://github.com/soup-build/soup-cpp/blob/main/code/extension/tasks/build-task.wren), ported from Wren to [Luau](https://luau.org). It shows what real build logic looks like with the typed state from the [Build Extension](../build-extension/) sample.

> Soup cannot load Luau extensions, and this sample is not built by CI. The build engine and the compilers are not ported, only their interface is.

## Files
| File | Purpose |
|---|---|
| `build-state.luau` | The schemas for the build state that the task reads and writes |
| `build-engine.luau` | The types of the build engine and its arguments |
| `build-task.luau` | The build task |
| `tests/build-task-tests.luau` | Runs the task with a stub engine that records its arguments |

## Compared to Wren
Reading a property needs no key checks or conversions, because the schema has already done both:

```wren
if (buildTable.containsKey("ResourcesFile")) {
	arguments.ResourceFile = Path.new(buildTable["ResourcesFile"])
}

if (buildTable.containsKey("OptimizationLevel")) {
	arguments.OptimizationLevel = buildTable["OptimizationLevel"]
} else {
	arguments.OptimizationLevel = BuildOptimizationLevel.None
}
```

```luau
resourceFile = build.ResourcesFile,
optimizationLevel = build.OptimizationLevel or "None",
```

The behavior differs in these ways:

* The whole build state is checked before the task runs. An unknown target type, language standard or compiler is an error that names the property.
* `Compiler` has to be Clang, GCC or MSVC. `registerCompiler` is replaced by a factory that is passed to the task, which the tests use to provide stubs.
* Paths in the active state are written back normalized.

## Run
Run these from this folder with a [Luau release](https://github.com/luau-lang/luau/releases) (tested with 0.751):

```bash
# Type check, expect no output
luau-analyze build-state.luau build-engine.luau build-task.luau tests/build-task-tests.luau

luau tests/build-task-tests.luau
```
