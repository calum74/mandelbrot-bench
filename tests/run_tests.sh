#!/bin/sh
# Usage: run_tests.sh mandelbrot-bench plugins-dir
# Tests how the driver treats libraries, using those in test_plugin.cpp
bench=$1
plugins=$2
failures=0

run() {
    "$bench" --plugins-dir "$plugins" --samples flare --size 8x8 --csv "$@" 2>&1
}

check() { # name actual expected
    if [ "$2" = "$3" ]; then
        echo "ok: $1"
    else
        echo "FAILED: $1: got '$2', expected '$3'"
        failures=$((failures + 1))
    fi
}

cell() { # library options...
    lib=$1
    shift
    run --libs "$lib" "$@" | sed -n 2p | cut -d, -f5
}

check "unsupported" "$(cell unsupported)" "-"
check "prepare fails" "$(cell prepare-fails)" "error"
check "render fails" "$(cell fails)" "error"
check "crash" "$(cell crashes)" "crash"
check "timeout" "$(cell hangs --timeout 0.3)" "timeout"
check "missing command" "$(cell missing-command)" "error"

run --libs fails >/dev/null
check "exit status after an error" $? 1
run --libs mandelbrot >/dev/null
check "exit status" $? 0
run --libs nothing >/dev/null
check "exit status for an unknown library" $? 2
run --samples nothing >/dev/null
check "exit status for an unknown sample" $? 2
for bad in "--size 10" "--size 0x10" "--depth x" "--depth -1" "--what" "--threads"; do
    # shellcheck disable=SC2086
    run $bad >/dev/null
    check "exit status for $bad" $? 2
done

# The 100ms to start it should be subtracted
ms=$(cell command --depth 400 --repeats 3)
if [ "${ms%.*}" -ge 385 ] 2>/dev/null && [ "${ms%.*}" -le 430 ]; then
    echo "ok: command takes ${ms}ms, expected 400ms"
else
    echo "FAILED: command takes ${ms}ms, expected 400ms"
    failures=$((failures + 1))
fi
check "command that is mostly overhead" "$(cell command --depth 20)" "~"

# An unusual duration, so that we can find the process
check "command timeout" "$(cell command --depth 98765 --timeout 0.8)" "timeout"
check "processes left behind" "$(pgrep -f 'sleep 98\.765' | wc -l | tr -d ' ')" "0"

[ $failures = 0 ]
