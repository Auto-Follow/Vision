#!/usr/bin/env bash
# Stand-in for m06's tez/sim/kur.sh in the interface's tests: "--denetle --json" prints a recorded setup check (k6's,
# 29.11, made-up HOME: 11 ok, 2 warnings, 1 error) and exits 1 as the real one does when it finds an error.
here="$(cd "$(dirname "$0")" && pwd)"
[ "$1" = "--denetle" ] && [ "$2" = "--json" ] || { echo "sınama kopyası: yalnız --denetle --json" >&2; exit 2; }
cat "$here/denetim/kurulum_denetimi.json"
exit 1
