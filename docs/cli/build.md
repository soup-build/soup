# Build
## Overview
Build a recipe and all recursive dependencies.
```
soup build <path> [-flavor <name>|-force|-warnLeftBehind]
```

`path` - An optional parameter that directly follows the build command. If present this specifies the directory to look for a Recipe file to build. If not present then the command will use the current active directory.

`-flavor <name>` - An optional parameter to specify the build flavor. Common values include `Debug` or `Release`.

`-force` - An optional parameter that forces the build to ignore incremental state and rebuild the world.

`-warnLeftBehind` - An optional parameter to only warn when an operation leaves a process running that is not [approved](../architecture/build-operation.md#approved-processes). Without it the build fails. This is temporary, it will be removed when the build extensions approve the processes their tools are known to leave behind.

## Examples
Build a Recipe in the current directory for release.
```
soup build
```

Build a debug Recipe in a different directory.
```
soup build C:\Code\MyProject\ -flavor debug
```
