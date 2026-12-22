#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# What the tests reach: builds the unit tests and the picture tests with
# --coverage (build/obj/coverage), runs both and writes a report per source
# file (gcov):
#
#   build/obj/coverage-report.txt   per file: lines run by the unit tests, by
#                                   the picture tests, and by either
#   build/obj/coverage-unrun.txt    the lines and functions nothing runs
#
#   tests/coverage.sh          (run from anywhere; also: make coverage)
#
# The program's start (main.cpp, main_sdl.cpp), the sound and the network of the
# OS are in no test program, so they are not in the report either.
set -euo pipefail
cd "$(dirname "$0")/.."

OBJ=build/obj/coverage
rm -rf $OBJ
echo "coverage: building"
make -s -j"$(nproc)" PLATFORM=linux BUILD=$OBJ/build TEST_DIR=$OBJ/test EXTRA_CFLAGS="--coverage -O0" \
	$OBJ/test/run-tests $OBJ/test/picture-tests > build/obj/coverage-build.log 2>&1 || {
	echo "coverage: the build failed:" >&2; tail -20 build/obj/coverage-build.log >&2; exit 1; }
# each set's counts go into a folder of their own
mkdir -p $OBJ/unit $OBJ/picture
echo "coverage: unit tests"
$OBJ/test/run-tests > build/obj/coverage-unit.log 2>&1 || { echo "coverage: unit tests failed" >&2; tail build/obj/coverage-unit.log >&2; exit 1; }
cp -r $OBJ/test $OBJ/unit/
find $OBJ/test -name '*.gcda' -delete
echo "coverage: picture tests"
tests/picture/run.sh $OBJ/test/picture-tests
cp -r $OBJ/test $OBJ/picture/

python3 -I tests/coverage_report.py build/obj/coverage-report.txt build/obj/coverage-unrun.txt \
	unit=$OBJ/unit picture=$OBJ/picture -- $(ls src/*/*.cpp)
echo "coverage: build/obj/coverage-report.txt, build/obj/coverage-unrun.txt"
