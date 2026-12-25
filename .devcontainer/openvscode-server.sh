#!/usr/bin/env sh
# Starts openvscode-server on loopback port 3000 for this workspace, detached
# so the post-start hook returns. Reach it through a Cambium preview of the
# port; it has no connection token because the preview label is the access
# capability and nothing publishes or forwards the port.
set -eu

repo_root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
port=3000
data_dir="$HOME/.openvscode-server"

if curl --fail --silent --output /dev/null "http://127.0.0.1:$port/"; then
  echo "openvscode-server already answers on 127.0.0.1:$port"
  exit 0
fi

# Machine settings come from the server, so every browser gets them. They are
# rewritten on each start: the theme defaults, then the repository's
# devcontainer.json customizations.vscode.settings over them.
mkdir -p "$data_dir/data/Machine"
python3 -I - "$repo_root/.devcontainer/devcontainer.json" \
  "$data_dir/data/Machine/settings.json" "$data_dir/extensions.txt" <<'EOF'
import json
import re
import sys

definition, settings_path, extensions_path = sys.argv[1:]
with open(definition, encoding="utf-8") as f:
    # devcontainer.json is JSONC; drop whole-line comments only, so URLs in
    # strings stay intact.
    config = json.loads(re.sub(r"^\s*//.*$", "", f.read(), flags=re.M))
vscode = config.get("customizations", {}).get("vscode", {})

settings = {
    "workbench.colorTheme": "Default Dark Modern",
    "window.autoDetectColorScheme": False,
    "workbench.startupEditor": "none",
}
settings.update(vscode.get("settings", {}))
with open(settings_path, "w", encoding="utf-8") as f:
    json.dump(settings, f, indent=2)
    f.write("\n")
with open(extensions_path, "w", encoding="utf-8") as f:
    f.writelines(f"{extension}\n" for extension in vscode.get("extensions", []))
EOF

# Extensions install from Open VSX before the server starts; a failed install
# is logged and does not stop the server.
setsid -f sh -c '
  while read -r extension; do
    openvscode-server --install-extension "$extension" || echo "failed to install $extension"
  done < "$3"
  exec openvscode-server --host 127.0.0.1 --port "$1" --without-connection-token \
    --telemetry-level off --disable-workspace-trust --default-folder "$2"
' sh "$port" "$repo_root" "$data_dir/extensions.txt" \
  </dev/null >"$data_dir/server.log" 2>&1

echo "openvscode-server starting on 127.0.0.1:$port (log: $data_dir/server.log)"
