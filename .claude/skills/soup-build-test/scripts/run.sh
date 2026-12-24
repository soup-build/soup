#!/bin/bash
# Build and test one area of the Soup repo, mirroring .github/workflows/main.yml.
# Usage: run.sh <area> [Debug|Release]
# Areas: cli | core-tests | generate-test | native | tools | dotnet | migrate | samples | all
# Add FORCE=1 to rebuild everything (needed after a clang upgrade leaves stale .pcm files).
set -u
AREA="${1:-}"
FLAVOR="${2:-Debug}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
cd "$ROOT" || exit 1
EXTRA=()
[ "${FORCE:-0}" = "1" ] && EXTRA=(-force)
FAILED=()

run() {
	echo ">>> $*"
	"$@" || { FAILED+=("$*"); return 1; }
}

soup_pkg() { # path
	run soup restore "$1" && run soup build "$1" -flavor "$FLAVOR" "${EXTRA[@]}"
}

core_tests() {
	local h
	h=$(ls out/cpp/local/soup-core/*/*/bin/tests/TestHarness 2>/dev/null | head -1)
	if [ -z "$h" ]; then FAILED+=("TestHarness not found; run the cli area first"); return; fi
	echo ">>> $h"
	( cd "$(dirname "$h")" && ./TestHarness ) || FAILED+=("TestHarness")
}

samples() {
	local s
	for s in c/build-extension/application c/console-application c/dynamic-library/application \
		c/static-library/application csharp/build-extension/application csharp/console-application \
		csharp/library/application cpp/build-extension/application cpp/console-application \
		cpp/dynamic-library/application cpp/generate/application cpp/header-library/application \
		cpp/module-dynamic-library/application cpp/module-interface cpp/module-partitions \
		cpp/parse-json cpp/static-library/application interop/cpp-to-c/application \
		interop/csharp-to-c/application interop/csharp-to-cpp/application; do
		soup_pkg "samples/$s/"
	done
}

case "$AREA" in
	cli) soup_pkg code/client/cli/ && run soup run code/client/cli/ -flavor "$FLAVOR" -- version ;;
	core-tests) core_tests ;;
	generate-test) soup_pkg code/generate-test/ ;;
	native) soup_pkg code/client/native/ ;;
	tools) soup_pkg code/tools/print/ ;;
	migrate) soup_pkg code/generate-sharp/migrate/ ;;
	dotnet)
		SLN=code/generate-sharp/generate-sharp.sln
		run dotnet restore $SLN && run dotnet build -c "$FLAVOR" --no-restore $SLN \
			&& run dotnet test -c "$FLAVOR" --no-build $SLN ;;
	samples) samples ;;
	all)
		"$0" cli "$FLAVOR"; "$0" core-tests "$FLAVOR"; "$0" generate-test "$FLAVOR"
		"$0" native "$FLAVOR"; "$0" tools "$FLAVOR"; "$0" dotnet "$FLAVOR"
		"$0" migrate "$FLAVOR"; "$0" samples "$FLAVOR"; exit $? ;;
	*) sed -n '2,5p' "$0"; exit 2 ;;
esac

if [ ${#FAILED[@]} -gt 0 ]; then
	echo "FAILED:"; printf '  %s\n' "${FAILED[@]}"; exit 1
fi
echo "OK: $AREA ($FLAVOR)"
