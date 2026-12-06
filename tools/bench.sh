#!/bin/bash
# ESPER: run the host benches this branch has, the same way on fm1-smk37 and esper-fm1.
#   tools/bench.sh          the SMK-37 Pro bench, then the FM-1 bench (when this branch has it)
#   SHOTS=dir tools/bench.sh   also writes the SMK bench's screens (PPM) to dir
# Exit status: the number of benches that failed (0: all passed).
cd "$(dirname "$0")/.." || exit 99
CC="${CC:-cc} -O1 -ffp-contract=off -w"
ESPER_DEFS="-DESPER=1 -DESPER_BLADE=1 -DESPER_SAMPLES=0"
bad=0
mkdir -p build/host

echo "== SMK-37 Pro bench (tests/esper_test.c)"
BOARD=smk37 python3 tools/build.py --gen-only >/dev/null || exit 99
if $CC -DBOARD_SMK37=1 $ESPER_DEFS -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/esper_test tests/esper_test.c -lm; then
    build/host/esper_test > build/host/esper_test.log 2>&1
    grep -E "^FAIL" build/host/esper_test.log
    tail -1 build/host/esper_test.log
    grep -q "^0 failed" build/host/esper_test.log || bad=$((bad + 1))
else
    echo "the SMK bench did not compile"; bad=$((bad + 1))
fi

if [ -f tests/seance_test.c ]; then
    echo "== SEANCE: the screen mirrored to the phone, its knobs (tests/seance_test.c)"
    if $CC -DBOARD_SMK37=1 $ESPER_DEFS -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/seance_test tests/seance_test.c -lm; then
        build/host/seance_test > build/host/seance_test.log 2>&1
        grep -E "^FAIL" build/host/seance_test.log
        tail -1 build/host/seance_test.log
        grep -q "all passed" build/host/seance_test.log || bad=$((bad + 1))
    else
        echo "the SEANCE test did not compile"; bad=$((bad + 1))
    fi
fi

if [ -f tests/esper_fm1_test.c ] && grep -q esperfm1 tools/build.py; then
    echo "== FM-1 bench (tests/esper_fm1_test.c)"
    BOARD=esperfm1 python3 tools/build.py --gen-only >/dev/null || exit 99
    if $CC $ESPER_DEFS -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o build/host/esper_fm1_test tests/esper_fm1_test.c -lm; then
        build/host/esper_fm1_test > build/host/esper_fm1_test.log 2>&1
        grep -E "^FAIL" build/host/esper_fm1_test.log
        tail -1 build/host/esper_fm1_test.log
        grep -q " 0 failed" build/host/esper_fm1_test.log || bad=$((bad + 1))
    else
        echo "the FM-1 bench did not compile"; bad=$((bad + 1))
    fi
fi
if [ -f tests/seance_test.c ] && [ -f tests/esper_fm1_test.c ] && grep -q esperfm1 tools/build.py; then
    echo "== SEANCE on the FM-1 (tests/seance_test.c, ESPER=1)"
    BOARD=esperfm1 python3 tools/build.py --gen-only >/dev/null || exit 99
    if $CC $ESPER_DEFS -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/seance_fm1 tests/seance_test.c -lm; then
        build/host/seance_fm1 > build/host/seance_fm1.log 2>&1
        grep -E "^FAIL" build/host/seance_fm1.log
        tail -1 build/host/seance_fm1.log
        grep -q "all passed" build/host/seance_fm1.log || bad=$((bad + 1))
    else
        echo "the FM-1 SEANCE test did not compile"; bad=$((bad + 1))
    fi
fi
[ $bad -eq 0 ] && echo "== all benches passed" || echo "== $bad bench(es) failed"
exit $bad
