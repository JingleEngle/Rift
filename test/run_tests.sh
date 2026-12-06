#!/bin/sh
# Offline test suite for Rift. Needs g++, python3 + numpy + scipy.
# VALLEY=<path to ValleyRackFree/src> is only needed for the parity test.
set -e
cd "$(dirname "$0")"
CXX=${CXX:-g++}
$CXX -O3 -std=c++17 -o stress stress.cpp ../src/dsp/RiftDSP.cpp
$CXX -O3 -std=c++17 -o guardstock guardstock.cpp ../src/dsp/RiftDSP.cpp
$CXX -O3 -shared -fPIC -std=c++17 -o librift.so capi.cpp ../src/dsp/RiftDSP.cpp
if [ -n "$VALLEY" ]; then
  $CXX -O2 -DNDEBUG -DSR=48000 -std=c++17 -I"$VALLEY" -o parity parity.cpp ../src/dsp/RiftDSP.cpp \
    "$VALLEY/Plateau/Dattorro.cpp" "$VALLEY/dsp/filters/OnePoleFilters.cpp" "$VALLEY/utilities/Utilities.cpp"
  ./parity
fi
./stress motion | awk '{n+=$NF} END {print NR " knobs dragged end-to-end, safety resets: " n}'
./guardstock | tail -1
./stress fuzz 1000 7 > fuzz.csv 2>/dev/null && python3 verdict.py fuzz.csv
echo "Full sweep (≈6 min):  ./stress sweep > sweep.csv && python3 analyze_sweep.py"
echo "Impact ranking (≈1 min): python3 impact.py"
