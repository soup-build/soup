# Luau Build Extension (prototype)
A prototype of a build extension written in [Luau](https://luau.org) instead of Wren. It is the Luau version of the [C++ Build Extension](../../cpp/build-extension/) task: it adds a preprocessor definition to the active state and creates an operation that runs a custom tool.

> Soup cannot load Luau extensions. `run.luau` stands in for the generate phase, so this sample has no `recipe.sml` and is not built by CI.

## Files
| File | Purpose |
|---|---|
| `extension/custom-build-task.luau` | The build extension |
| `soup/soup.luau` | Types for the Soup interface: `Soup`, `SoupTask` and `Operation` |
| `soup/sml.luau` | Typed access to SML values, and conversion to SML text |
| `run.luau` | Runs the extension with sample state and prints the result as SML |
| `tests/sml-tests.luau` | Tests for the SML rules that are checked at runtime |
| `tests/type-errors.luau` | Mistakes that the type checker must reject |

## Run
Install `luau` and `luau-analyze` from a [Luau release](https://github.com/luau-lang/luau/releases) (tested with 0.751) and run these from this folder:

```bash
# Type check, expect no output
luau-analyze run.luau extension/custom-build-task.luau soup/sml.luau soup/soup.luau tests/sml-tests.luau

# Expect five type errors
luau-analyze tests/type-errors.luau

luau tests/sml-tests.luau
luau run.luau
```

The `luau` runtime ignores types. A real integration has to run the type checker itself before it runs an extension.

## How SML maps to Luau
| SML | Luau | Notes |
|---|---|---|
| String, Boolean | `string`, `boolean` | |
| Integer, Float | `number` | Whole floats and integers look the same, and integers above 2^53 lose precision. Wren has the same limits. |
| Version, Package and Language Reference | `string` | Not covered by the sample. The Wren host also converts these to strings. |
| List | `{ Value }` | Create with `Sml.list` |
| Table | `{ [string]: Value }` | Create with `Sml.table`. Keys are sorted when written because Luau does not define an order. |

There are two places where the type checker is not enough:

* **Empty values:** Luau has one table type, so `{}` could be an empty list or an empty table. `Sml.list` and `Sml.table` mark which one is meant, and writing an unmarked `{}` is an error. The host would need to mark the state it passes in.
* **Unchecked state:** The shape of a recipe is only known when the extension runs. `Sml.getString`, `Sml.getTable` and the other accessors check a property once and return a precise type. Reading a missing key directly returns `nil`, even though its type says otherwise.
