#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# What the tests reach: builds the client's pieces and the unit tests with
# --coverage (build/obj/coverage*), runs the screen replay (all three
# layouts) and the unit tests, and writes a report per source file (gcov):
#
#   build/obj/coverage-report.txt   per file: lines run by the replay, by the
#                                   unit tests, and by both
#   build/obj/coverage-unrun.txt    the lines and functions nothing runs
#
#   tests/coverage.sh          (run from anywhere; also: make coverage)
#
# Variant builds never link into build/linux (they use build/coverage).
set -euo pipefail
cd "$(dirname "$0")/.."

OBJ=build/obj
rm -rf $OBJ/coverage $OBJ/coverage-screens $OBJ/coverage-test
echo "coverage: building"
FLAGS=(PLATFORM=linux BUILD=$OBJ/coverage PKG=build/coverage SCREENS_DIR=$OBJ/coverage-screens
	TEST_DIR=$OBJ/coverage-test EXTRA_CFLAGS="--coverage -O0"
	LDFLAGS="-Wl,-rpath,'\$\$ORIGIN' --coverage")
make -s "${FLAGS[@]}" $OBJ/coverage-screens/replay package $OBJ/coverage-test/run-tests > $OBJ/coverage-build.log 2>&1 || {
	echo "coverage: the build failed:" >&2; tail -20 $OBJ/coverage-build.log >&2; exit 1; }
# only runs the replay (the references are for the normal build)
tests/screens/check.sh --run-only $OBJ/coverage-screens/replay build/coverage | sed 's/^/coverage: /'
echo "coverage: unit tests"
# the replay's main.o is built apart (game_main renamed): its counts belong to src/app/main.cpp
$OBJ/coverage-test/run-tests > $OBJ/coverage-unit.log 2>&1 || { echo "coverage: unit tests failed" >&2; tail $OBJ/coverage-unit.log >&2; exit 1; }

SRCS=$(ls src/*/*.cpp)
python3 -I tests/coverage_report.py $OBJ/coverage-report.txt $OBJ/coverage-unrun.txt \
	replay=$OBJ/coverage:$OBJ/coverage-screens unit=$OBJ/coverage-test -- $SRCS
echo "coverage: build/obj/coverage-report.txt, build/obj/coverage-unrun.txt"
