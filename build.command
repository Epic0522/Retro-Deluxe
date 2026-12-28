#!/bin/sh
cd "$(dirname "$0")" || exit 1
export PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
PYTHONUTF8=1 python3 tools/build_rd.py --prompt "$@"
result=$?
if [ "$#" -eq 0 ] && [ -t 0 ]; then
    printf 'Press Enter to close. '
    read -r answer
fi
exit "$result"
