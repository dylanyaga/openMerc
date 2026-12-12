#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The ratchet for the move to classes: counts, per source file, what the
# class-based code replaces, and fails if any count went up compared with
# tests/oo_ratchet.txt. It also fails when a count went down but the file
# wasn't updated (--update), so the numbers are locked in as they fall.
#
#   tests/oo_ratchet.sh            compare (make check)
#   tests/oo_ratchet.sh --update   write the current counts to tests/oo_ratchet.txt
#   tests/oo_ratchet.sh --summary  the totals per kind
#
# Kinds:
#   chars, items, map   raw record access: world.chars[ / world.items[ / world.map[
#                       (also world.char_templates[ / world.item_templates[ under chars/items)
#   player              the connection array: player[
#   intcn               functions taking a character number: "(int cn" / ", int co"
#   global              file-level variables that are not const (a rough match)
#   static              function-local static variables that are not const
#   flags               a handle's flags tested by hand: "->flags & CF_" (use
#                       c.is_player(), c.has(CF_X): character.h)
#   xy                  a tile number by hand: "a->x + a->y * MAPX" (use
#                       XY2M(x, y) or Tile::at(x, y))
#   loops               an index loop over all characters or items, or over a
#                       character's inventory/worn/spell slots ("for (n = 1;
#                       n < MAXCHARS", "for (n = 0; n < MAXINV;"; use
#                       Character::all() / Item::all() / c.inventory() ...:
#                       core/entity/ranges.h); left: loops that must see empty
#                       records or slots, or use the index after the loop
#   stat                a stat's part by number: "skill[n][5]", "c->hp[0]" (use
#                       ST_BARE..ST_TOTAL on characters, IB_WORN/IB_ACTIVE/
#                       IB_REQUIRED on items: core/data.h)
#   fx                  an effect where a character stands, by hand:
#                       "fx_add_effect(FX_X, 0, c->x, c->y, 0)" (use c.show_effect(FX_X))
#   sound               a character's sound by hand: "c->sound + 4",
#                       "play_sound(s, -150, 0)" (use c.sound_of(SND_HIT), co.hear_sound(s))
#   ticks               a duration by hand: "TICKS * 60", "18 * 60" (use
#                       seconds(n), minutes(n), hours(n): core/gendefs.h)
#   milli               hp/end/mana thousandths by hand: "hp[ST_TOTAL] * 1000",
#                       "(a_hp + 500) / 1000" (use to_milli(), from_milli())
#   text                strcpy/sprintf into a record's text field ("strcpy(c->name,";
#                       use copy_text(), format_text(): core/helper.h)
#   notify              an NT_ note by number: "c.notify(NT_GOTHIT, ...",
#                       "area_notify(" (use c.notice_got_hit(), map.notice_see(), ...)
#   slots               a driver's or special brain's data slot by hand:
#                       "data[IDD_TOMB_BODY]", ".data(SR_STATE)" (use the views:
#                       TombData(it).body(), StunrunData(npc).state(); game/items/item_data.h,
#                       game/npc/brain_data.h, which are the only places allowed)
#   create              a new item with its failure logged by hand: "xlog(\"god_create_item
#                       failed in" (use Item::create_or_log(temp, where): game/characters/creation.cpp,
#                       the only place allowed)
#   temp                a template by number: "temp == 57", "t1 == 360", "->temp = 101",
#                       "Item::create(132)", "Character::create(968, 0)" (use the
#                       IT_/CT_ names in core/numbers.h; spell items' temp: SK_ names)
#   hand                the mouse cursor's raw value: "c->citem" (an item number, money
#                       0x80000000|amount or a build marker; use c.hand(): item(), money(),
#                       empty(), hold(), clear(): core/entity/hand.h, the only
#                       place allowed; left: character templates (creation.cpp) and the
#                       client's copy (view_sync.cpp))
# Only src/ is counted (not tests/, not third_party).
#
# The end state (2026-11-29): raw record access is left only where it belongs
# (core/entity/*, core/world.h, src/storage), and (int cn) only in the int
# interfaces kept on purpose (chlog, Character(int), storage.h's
# player_login/logout/transfer, web_api.cpp's helpers, ban_character). Any
# other file starts at 0, so a new raw access or (int cn) function fails.

set -eu   # (no pipefail: grep finding nothing is a count of 0)
cd "$(dirname "$0")/.."
REF=tests/oo_ratchet.txt

count() {
	local f=$1
	local chars items map player intcn global static flags xy loops stat fx sound ticks milli text notify slots create temp hand
	chars=$(grep -oE 'world\.(chars|char_templates)\[' "$f" | wc -l)
	items=$(grep -oE 'world\.(items|item_templates)\[' "$f" | wc -l)
	map=$(grep -oE 'world\.map\[' "$f" | wc -l)
	player=$(grep -oE '(^|[^a-zA-Z_.>])player\[' "$f" | wc -l)
	intcn=$(grep -oE '\(int (cn|co)\b|, int (cn|co)\b' "$f" | wc -l)
	global=$(grep -E '^(static )?(volatile )?(unsigned |signed )?(int|char|long|short|unsigned|long long|unsigned long long|double|float|time_t|bool|struct [a-zA-Z_]+)[ *]+[a-zA-Z_][a-zA-Z_0-9]*(\[[^]]*\])*( *=[^;(]*)?;' "$f" | grep -vc 'const' || true)
	static=$(grep -E '^[[:space:]]+static [^(]*;' "$f" | grep -vE 'const|constexpr' | grep -vc '(' || true)
	flags=$(grep -oE -- '->flags & \(?CF_' "$f" | wc -l)
	xy=$(grep -oE '(->|\.)x \+ [^;]*(->|\.)y \* MAPX' "$f" | wc -l)
	loops=$(grep -oE 'for \(\w+ = 1; \w+ < (MAXCHARS|MAXITEM)\b|for \(\w+ = 0; \w+ < (MAXINV|MAXWORN|MAXSPELL);' "$f" | wc -l)
	stat=$(grep -oE '(skill|attrib)\[[^]]+\]\[[0-5]\]|(->|\.)(hp|end|mana)\[[0-5]\]' "$f" | wc -l)
	fx=$(grep -oE 'fx_add_effect\(FX_\w+, 0, \w+->x, \w+->y, 0\)' "$f" | wc -l)
	sound=$(grep -oE -- '->sound \+|play_sound\([^;]*, -150, 0\)' "$f" | wc -l)
	ticks=$(grep -oE 'TICKS \* [0-9]|[0-9] \* TICKS|\b18 \* 60\b' "$f" | wc -l)
	milli=$(grep -oE '(hp|end|mana)\[\w+\] \* 1000|a_(hp|end|mana) \+ 500\) / 1000' "$f" | wc -l)
	text=$(grep -oE '\b(strcpy|sprintf)\([^,]*(->|\.)(name|reference|description|text\[[0-9]\])\s*,' "$f" | wc -l)
	notify=$(grep -oE '\.notify\(NT_|[^:]area_notify\(' "$f" | wc -l)
	case "$f" in src/game/items/item_data.h | src/game/npc/brain_data.h) slots=0 ;;
	*) slots=$(grep -oE 'data[[(](IDD|SR|MALTE|CA)_' "$f" | wc -l) ;;
	esac
	case "$f" in src/game/characters/creation.cpp) create=0 ;;
	*) create=$(grep -oE 'xlog\("god_create_item failed' "$f" | wc -l) ;;
	esac
	temp=$(grep -oE '\b(temp|t1|t2) *[!=]= *[0-9]{2,}\b|->temp = [0-9]{2,}\b|(Item|Character|Npc)::(create|create_or_log|create_for|spawn)\( *[0-9]{2,}\b|(CharTemplate|ItemTemplate)\( *[0-9]{2,}\b' "$f" | wc -l)
	case "$f" in src/core/entity/hand.h) hand=0 ;;
	*) hand=$(grep -oE '(->|\.)citem\b' "$f" | wc -l) ;;
	esac
	for k in chars items map player intcn global static flags xy loops stat fx sound ticks milli text notify slots create temp hand; do
		local v=${!k}
		[ "$v" = 0 ] || echo "$f $k $v"
	done
}

current() {
	find src -name '*.cpp' -o -name '*.h' | sort | while read -r f; do count "$f"; done
}

case "${1:-}" in
	--update)
		{ echo "# tests/oo_ratchet.sh --update: per file, what is left to move into classes (only goes down)"; current; } > "$REF"
		echo "oo_ratchet: $REF updated ($(grep -vc '^#' "$REF") entries)"
		exit 0 ;;
	--summary)
		current | awk '{t[$2] += $3} END {for (k in t) printf "%-7s %6d\n", k, t[k]}' | sort
		exit 0 ;;
	"") ;;
	*) echo "usage: $0 [--update|--summary]" >&2; exit 2 ;;
esac

[ -f "$REF" ] || { echo "oo_ratchet: no $REF; run $0 --update" >&2; exit 2; }
CUR=$(mktemp)
trap 'rm -f "$CUR"' EXIT
current > "$CUR"
FAIL=0
# every current count must be <= the recorded one (missing = 0)
while read -r f k v; do
	old=$(awk -v f="$f" -v k="$k" '$1 == f && $2 == k {print $3}' "$REF")
	old=${old:-0}
	if [ "$v" -gt "$old" ]; then
		echo "oo_ratchet: $f: $k went up from $old to $v (use the classes instead)" >&2
		FAIL=1
	fi
done < "$CUR"
if [ $FAIL = 0 ]; then
	lower=$(grep -v '^#' "$REF" | sort | diff - <(sort "$CUR") | grep -c '^<' || true)
	if [ "$lower" -gt 0 ]; then
		echo "oo_ratchet: $lower counts went down: lock them in with tests/oo_ratchet.sh --update" >&2
		FAIL=1
	else
		echo "oo_ratchet: OK"
	fi
fi
exit $FAIL
