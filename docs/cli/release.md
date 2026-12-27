# Release
## Overview
Release a recipe by building the target package and publishing the artifact.
```
soup release <path> [-flavor <name>|-warnLeftBehind]
```

`path` - An optional parameter that directly follows the build command. If present this specifies the directory to look for a Recipe file to build. If not present then the command will use the current active directory.

`-flavor <name>` - An optional parameter to specify the build flavor. Common values include `Debug` or `Release`.

`-warnLeftBehind` - An optional parameter to only warn when an operation leaves a process running that is not [approved](../architecture/build-operation.md#approved-processes). Without it the build fails. This is temporary, it will be removed when the build extensions approve the processes their tools are known to leave behind.

## Examples
Release a Recipe in the current directory for release.
```
soup release
```

Release a Recipe in a different directory.
```
soup release C:\Code\MyProject\
```
