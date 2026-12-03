#!/usr/bin/env bash
# CI entry point: build the firmware and keep the compiler's error lines for the caller.
set -uo pipefail
mkdir -p build
./tools/validate.sh --firmware 2>&1 | tee build/build.log
status=${PIPESTATUS[0]}
if [[ "${status}" != 0 ]]; then
    grep -E '(error|warning|undefined reference|overflowed)' build/build.log | head -n 40 > build/errors.txt || true
    [[ -s build/errors.txt ]] || tail -n 30 build/build.log > build/errors.txt
fi
exit "${status}"
