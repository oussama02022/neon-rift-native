#!/usr/bin/env bash
# X6 (docs/TASKS.md): the original has js/ui/testGrant.js (long-press -> 99,999,999 shards). It must never be ported.
# Fails if a grant-style cheat appears in shipped sources (app/src). Tests/docs/tools may mention it.
set -euo pipefail
cd "$(dirname "$0")/.."
# MAX_SHARDS = 99_999_999 is the original's legitimate shard cap (SecurityGuard), so that line is allowed.
if grep -rnIE '99999999|99_999_999|99,999,999|testGrant' app/src | grep -v 'MAX_SHARDS'; then
  echo "FAIL: dev cheat/grant found in app/src (see lines above)" >&2
  exit 1
fi
echo "check_no_cheats OK"
