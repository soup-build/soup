# Developer Setup

## Requirements

### Windows
* Windows 11
* Build Tools
  * [Visual Studio 2022](https://visualstudio.microsoft.com/downloads/) with "Desktop development with c++" workload.
  * OR
  * [Build Tools For Visual Studio 2022](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022) with "c++ build tools" workload.
* [Latest Release](https://github.com/soup-build/soup/releases)

### Linux
* Verified on Ubuntu 22.04.1 LTS WSL
* Install GCC 12
  ```
  sudo apt install g++-12
  ```
* Install .Net SDK 6.0
  ```
  sudo apt install dotnet-sdk-6.0
  ```
* [Latest Release](https://github.com/soup-build/soup/releases)

## Setup
Clone the repository and all submodules recursively.

```
git clone --recursive https://github.com/soup-build/soup.git
```

## Build

### Build the Client
```
cd code/client/cli
soup restore
soup build
```

## LSP Generation

Soup does not yet integrate directly into clangd language service so we need to generate the compile commands before loading the service so it knowns how to compile all of our source files.

Install [Bear](https://github.com/rizsotto/Bear)
```
bear -- soup build code/client/cli/ -force
```
this will force rebuild the entire project so bear can track commands to compile each source file.

## Devcontainer and GitHub access

The `.devcontainer` includes the toolchain plus the GitHub CLI (`gh`). To push branches and manage pull requests from inside the container, set `GH_TOKEN` in the container's environment. The devcontainer does not provide it. On each start, if `GH_TOKEN` is present, the container runs `gh auth setup-git` so `git` and `gh` both authenticate with it. Use a fine-grained token with Contents, Pull requests and Issues read/write, or a classic token with `repo`.

If the variable is not set the container still builds and starts normally and prints a warning; you can build and test, but `gh` and `git push` will be unauthenticated. Set the variable and run `gh auth setup-git` (or restart the container) to fix that.

## Browser VS Code

The devcontainer also runs [openvscode-server](https://github.com/gitpod-io/openvscode-server) so the workspace can be opened in a browser. It starts automatically on `127.0.0.1:3000` (log: `~/.openvscode-server/server.log`) and has no connection token, so it must only be reached through a Cambium preview of port 3000. Never publish or forward the port. Editor settings and extensions are read from `customizations.vscode` in `.devcontainer/devcontainer.json` on each start.

