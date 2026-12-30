# Luau Build Extension (prototype)
A prototype of a build extension written in [Luau](https://luau.org) instead of Wren. It is based on the [C++ Build Extension](../../cpp/build-extension/) task: it adds a preprocessor definition to the active state and creates an operation that runs a custom tool. It also writes to the shared state.

The extension declares the state it uses as a schema. The state is converted from SML into typed values before the task runs, and back into SML afterwards.

> Soup cannot load Luau extensions. `run.luau` stands in for the generate phase, so this sample has no `recipe.sml` and is not built by CI.

## Schemas
A schema is declared once, and small schemas combine into larger ones:

```luau
local SourceFile = Sml.object({
	File = Sml.string,
	Module = Sml.optional(Sml.string),
})

local Build = Sml.openObject({
	TargetType = Sml.enum({ Executable = true, StaticLibrary = true }),
	Source = Sml.list(SourceFile),
})
```

Each schema provides three things:

* **A static type**, which the type checker derives from the declaration. Here `Build` is `{ TargetType: "Executable" | "StaticLibrary", Source: { { File: string, Module: string? } } }`.
* **`decode`**, which checks an SML value and returns the typed value. An error names the full path, such as `SML property [Recipe.Source[1].File] is required`.
* **`encode`**, which converts the typed value back into SML.

| Schema | SML | Luau type |
|---|---|---|
| `Sml.string`, `Sml.boolean` | String, Boolean | `string`, `boolean` |
| `Sml.integer` | Integer | `number`, checked to be whole |
| `Sml.version` | Version, as text | `{ major: number, minor: number?, patch: number? }` |
| `Sml.path` | String | A normalized `Path` |
| `Sml.value` | Anything | `Value`, passed along without being checked |
| `Sml.enum` | String | A union of the allowed strings |
| `Sml.list`, `Sml.map` | List, Table | `{ T }`, `{ [string]: T }` |
| `Sml.optional` | A property that can be missing | `T?` |
| `Sml.object` | Table | A table type. An undeclared property is an error. |
| `Sml.openObject` | Table | A table type. Undeclared properties are hidden from the task and written back unchanged. |

`Sml.openObject` is for state that is shared with other extensions. The hidden properties belong to the decoded table, so change that table instead of replacing it with a copy.

## Files
| File | Purpose |
|---|---|
| `extension/build-state.luau` | The schemas for the state that the extension uses |
| `extension/custom-build-task.luau` | The build extension |
| `../soup/sml.luau` | The schema library, and conversion to SML text |
| `../soup/path.luau` | Normalized paths, with the same rules as the Wren `Path` |
| `../soup/soup.luau` | The Soup interface. `Soup.task` decodes and encodes the state around a task. |
| `run.luau` | Runs the extension with sample state and prints the result as SML |
| `../soup/tests/sml-tests.luau` | Tests for the rules that are checked at runtime |
| `tests/type-errors.luau` | Mistakes that the type checker must reject |

## Run
Install `luau` and `luau-analyze` from a [Luau release](https://github.com/luau-lang/luau/releases) (tested with 0.751) and run these from this folder:

```bash
# Type check, expect no output
luau-analyze run.luau extension/build-state.luau extension/custom-build-task.luau ../soup/path.luau ../soup/sml.luau ../soup/soup.luau ../soup/tests/sml-tests.luau

# Expect seven type errors
luau-analyze tests/type-errors.luau

luau ../soup/tests/sml-tests.luau
luau run.luau
```

## Limits
* The `luau` runtime ignores types. A real integration has to run the type checker itself before it runs an extension.
* Luau has one table type, so a plain `{}` could be an empty list or an empty table. A schema resolves this for declared properties. The host has to mark empty values with `Sml.rawList` or `Sml.rawTable` so that undeclared properties can be written back.
* Luau has one number type. An undeclared Float with a whole value is written back as an Integer.
* A path is normalized when it is decoded, so it can be written back as different text, such as `./bin/` for `bin/`.
* A schema cannot refer to itself, and there are no schemas for package and language references yet.
* The type checker cannot infer the parameter of `evaluate`, so a task has to name its `Context` type.
