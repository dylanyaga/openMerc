#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# What the tests reach: builds the server and the unit tests with --coverage
# (.obj/coverage/), runs the unit tests, and writes a report per source file
# and per function (gcov, no other tool):
#
#   .obj/coverage/report.txt   per file: lines run by the unit tests
#   .obj/coverage/unrun.txt    the game functions nothing runs
#
#   tests/coverage.sh [files...]   (default: every server source)
#
# It shows where the unit tests need to grow before code is changed
# (make coverage).

set -euo pipefail
cd "$(dirname "$0")/.."

COV=.obj/coverage
BIN=$COV/merc-server
TESTS=$COV/tests/run-tests

echo "coverage: building ($COV)"
make -s seed testworld >/dev/null
make -s "$BIN" "$TESTS" OBJDIR=$COV SERVER_BIN=$BIN \
	EXTRA_CXXFLAGS="--coverage -O0 -ftrivial-auto-var-init=zero" EXTRA_LDFLAGS=--coverage > $COV.build.log 2>&1 || {
	echo "coverage: build failed:" >&2; tail -20 $COV.build.log >&2; exit 1; }

SRCS=("$@")
[ ${#SRCS[@]} -gt 0 ] || mapfile -t SRCS < <(make -s -f - print-srcs <<'EOF'
include Makefile
print-srcs:
	@printf '%s\n' $(SERVER_SRCS)
EOF
)

find $COV -name '*.gcda' -delete

snapshot() {   # $1 = output .json
	python3 -I tests/coverage_report.py snapshot $COV "$1" "${SRCS[@]}"
}

echo "coverage: unit tests"
# each case in its own process, as make test runs them: in one process
# some cases depend on the order, and a crash loses every count
python3 -I tests/run_unit.py "$TESTS" > $COV/unit.log 2>&1 || echo "coverage: (unit tests failed under coverage, see $COV/unit.log)"
snapshot $COV/all.json
python3 -I tests/coverage_report.py report $COV/all.json $COV/report.txt $COV/unrun.txt
