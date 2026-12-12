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
# (.obj/coverage/), runs the golden scenarios, then the unit tests, and
# writes a report per source file and per function (gcov, no other tool):
#
#   .obj/coverage/report.txt   per file: lines run by the golden scenarios,
#                              and by golden + unit tests
#   .obj/coverage/unrun.txt    the game functions nothing runs (golden + unit)
#
#   tests/coverage.sh [files...]   (default: every server source)
#
# Environment: COVERAGE_SCENARIOS (default "golden golden2"), COVERAGE_UNIT=0
# skips the unit tests (quicker, while writing a golden script).
#
# The golden run only proves "no change" for code it reaches, so this shows
# where the golden scripts or unit tests need to grow before code is
# converted (make coverage).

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

run_golden() {   # $1 = scenario
	local dir TICKS
	TICKS=${GOLDEN_TICKS:-$(sed -n 's/^# golden-ticks \([0-9]*\)$/\1/p' "tests/golden/$1.sim" | grep . || echo 10800)}
	dir=$(mktemp -d "${TMPDIR:-/tmp}/coverage.XXXXXX")
	cp .obj/seed/world.db data/badnames.txt data/badwords.txt "$dir/"
	[ ! -f "tests/golden/$1.conf" ] || cp "tests/golden/$1.conf" "$dir/server.conf"
	(cd "$dir" && "$OLDPWD/$BIN" simulate --ticks "$TICKS" --seed 1 --script "$OLDPWD/tests/golden/$1.sim" > sim.log 2>&1) || {
		echo "coverage: $1 failed" >&2; tail "$dir/sim.log" >&2; exit 1; }
	rm -rf "$dir"
}

for sc in ${COVERAGE_SCENARIOS:-golden golden2}; do
	[ -f tests/golden/$sc.sim ] || continue
	echo "coverage: golden scenario $sc"
	run_golden $sc
done
snapshot $COV/golden.json
if [ "${COVERAGE_UNIT:-1}" = 1 ]; then
	echo "coverage: unit tests"
	# each case in its own process, as make test runs them: in one process
	# some cases depend on the order, and a crash loses every count
	python3 -I tests/run_unit.py "$TESTS" > $COV/unit.log 2>&1 || echo "coverage: (unit tests failed under coverage, see $COV/unit.log)"
fi
snapshot $COV/all.json
python3 -I tests/coverage_report.py report $COV/golden.json $COV/all.json $COV/report.txt $COV/unrun.txt
