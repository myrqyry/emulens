#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# The reusable workflow exports the verified engine checkout and immutable revision.
# Local callers must supply both explicitly; never fetch an unverified fallback.
engine="${OBS_CI_ENGINE_ROOT:?Missing verified shared engine}"
[[ "$(git -C "$engine" rev-parse HEAD)" == "${ENGINE_REVISION:?Missing engine pin}" ]]
python "$root/tests/test_shared_ci.py"
if [[ "$TARGET" == linux-x86_64 ]]; then
    exec python "$engine/scripts/standard_linux.py" "$root"
fi
exec python "$engine/scripts/native_caller.py" "$root"
