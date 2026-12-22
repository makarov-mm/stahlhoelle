#!/usr/bin/env bash
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cd "${RATTLE_ROOT:-$HOME/rattle/rattle}"
bazel build --package_path="%workspace%:$root/rattle" --jobs=4 --noshow_progress //stahl:stahl_plan
cmp bazel-bin/stahl/stahl_plan bazel-bin/stahl/stahl_plan.verdict
mkdir -p "$root/bin/Release"
install -m 755 bazel-bin/stahl/stahl_plan "$root/bin/Release/stahl_plan"
