#!/usr/bin/env bash
# CI entry point: build the firmware and keep the compiler's error lines for the caller.
set -uo pipefail
mkdir -p build
export FIRMWARE_BUILD_DIR=/tmp/ai-passport-firmware.ci
ccache -z >/dev/null 2>&1 || true
./tools/validate.sh --firmware 2>&1 | tee build/build.log
status=${PIPESTATUS[0]}
ccache -s 2>&1 || true
if [[ "${status}" != 0 ]]; then
    # Diagnostics only: not the compiler command lines, nor source files that have "error" in their name.
    grep -E -A2 '(: (fatal )?error: |undefined reference to|overflowed by|partition is too small)' build/build.log \
        | grep -vE '(^ccache|^\[[0-9]+/[0-9]+\]|^--$)' | cut -c1-400 | head -n 60 > build/errors.txt || true
    [[ -s build/errors.txt ]] || tail -n 30 build/build.log > build/errors.txt
fi
exit "${status}"
