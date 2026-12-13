#!/bin/sh
# Starts a scenario with its layout file as at its first run, every time it runs: "ctest --repeat" runs a test again
# without running its fixtures again, so a clean-up test (af_clean) alone leaves the second run the first one's layout.
# "-" removes the layout file; a file instead copies that one over it (a scenario that goes on from another one's file:
# every run starts from what that scenario left, not from what an earlier run of this one saved).
#   fresh_layout.sh <layout file> <- | layout file to start from> <command> [arguments...]
set -e
layout="$1"
from="$2"
shift 2

if [ "$from" = "-" ]; then
	rm -f "$layout"
else
	mkdir -p "$(dirname "$layout")"   # a sample layout file: its scenario may be the first to use the work folder
	cp "$from" "$layout"
fi

exec "$@"
