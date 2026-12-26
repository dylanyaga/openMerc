/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The # commands that make and move creatures (game/god/god_creatures.cpp):
 * #mirror, #thrall, #summon by name, #gargoyle, #grolm, #recall, #temple and
 * #light, said on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"
#include "game/world/direction.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE("#mirror: makes a fighter with a player's name and bare skills, who is the player's enemy")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .kindred = KIN_MERCENARY, .skill = 40, .x = ARENA_X + 8});

    define_char_template(CT_MIRROR_GHOST, {.name = "Mirror"});
    pat->any.group = 7; /* a monster never makes an enemy of its own group */
    pat->sprite = 4321;
    for (int n = 0; n < MAXATTRIB; n++) {
        pat->attrib[n][ST_BARE] = (unsigned char)(30 + n);
    }
    pat->hp[ST_BARE] = 210;
    pat->end[ST_BARE] = 220;
    pat->mana[ST_BARE] = 230;
    imp.c->weapon = 12;
    imp.c->armor = 7;
    CHECK(has(imp.say("mirror"), "create mirror-enemy of whom?"));
    CHECK(has(imp.say("mirror 0"), "No such character."));
    const std::string text = imp.say("mirror " + num(pat) + " 5");

    CHECK(has(text, "Mirror of " + num(pat) + " active (bonus: 5)"));
    Character mirror;

    for (Character c : Character::all()) {
        if (c.nr() != pat.nr() && c.nr() != imp.c.nr() && std::string(c->name) == "Pat") {
            mirror = c;
        }
    }
    REQUIRE(mirror);
    CHECK(mirror->skill[SK_HAND][ST_BARE] == 45);
    CHECK(mirror->skill[SK_WARCRY][ST_BARE] == 40); /* the last of the skills too */
    CHECK(mirror->sprite == 4321);
    for (int n = 0; n < MAXATTRIB; n++) {
        INFO("attribute ", n);
        CHECK(mirror->attrib[n][ST_BARE] == 30 + n);
    }
    CHECK(mirror->hp[ST_BARE] == 210);
    CHECK(mirror->end[ST_BARE] == 220);
    CHECK(mirror->mana[ST_BARE] == 230);
    CHECK(mirror->weapon_bonus == 12);
    CHECK(mirror->armor_bonus == 7);
    REQUIRE(mirror.as_npc());
    CHECK(mirror.as_npc().has_enemy(pat));
}

TEST_CASE("#mirror: the hand to hand skill is the one of the weapon the player's kind fights with, and at most 250")
{
    const struct {
        unsigned int kindred;
        int bonus, hand;
    } rows[] = {
            {KIN_TEMPLAR, 5, 60 + 5 + (90 - 40) / 5}, /* two-handed, for strength instead of braveness */
            {KIN_ARCHTEMPLAR, 0, 60 + (90 - 40) / 5}, /**/
            {KIN_SEYAN_DU, 0, 60 + (90 - 40) / 5},    /**/
            {KIN_HARAKIM, 5, 50 + 5 + (70 - 90) / 5}, /* dagger, for intuition instead of strength */
            {KIN_ARCHHARAKIM, 0, 50 + (70 - 90) / 5}, /**/
            {KIN_MERCENARY, 5, 80 + 5},               /* sword */
            {KIN_SORCERER, 0, 80},                    /**/
            {KIN_WARRIOR, 0, 80},                     /**/
            {KIN_WARRIOR, 300, 250},                  /**/
            {0, 5, 33},                               /* none of them: its own */
    };

    for (const auto &r : rows) {
        BlankWorld w;
        Speaker imp({.name = "Ivy", .flags = CF_IMP});
        Character pat = make_player({.name = "Pat", .kindred = r.kindred | KIN_MALE, .x = ARENA_X + 8});

        INFO("kindred ", r.kindred, " bonus ", r.bonus);
        define_char_template(CT_MIRROR_GHOST, {.name = "Mirror", .skill = 33});
        pat->skill[SK_TWOHAND][ST_BARE] = 60;
        pat->skill[SK_DAGGER][ST_BARE] = 50;
        pat->skill[SK_SWORD][ST_BARE] = 80;
        pat->attrib[AT_STREN][ST_BARE] = 90;
        pat->attrib[AT_BRAVE][ST_BARE] = 40;
        pat->attrib[AT_INT][ST_BARE] = 70;
        imp.say("mirror " + num(pat) + " " + std::to_string(r.bonus));

        Character mirror;

        for (Character c : Character::all()) {
            if (c != pat && std::string(c->name) == "Pat") {
                mirror = c;
            }
        }
        REQUIRE(mirror);
        CHECK(mirror->skill[SK_HAND][ST_BARE] == r.hand);
        /* its values are worked out at once */
        tick();
        CHECK(mirror->skill[SK_HAND][ST_TOTAL] >= r.hand);
    }
}

TEST_CASE("#mirror: only players can be mirrored; nobody and the dead are refused; mirroring oneself says so")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3});

    define_char_template(CT_MIRROR_GHOST, {.name = "Mirror"});
    CHECK(has(imp.say("mirror 5000"), "No such character."));
    CHECK(has(imp.say("mirror " + num(rat)), "Rat is not a player, and you can't mirror monsters!"));
    CHECK(has(imp.say("mirror " + num(imp.c)), "You want an enemy? Here it is...!"));
}

TEST_CASE("#thrall: makes a harmless, silent copy of a monster that obeys the imp; players and companions are refused")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 6}); /* the last: the copy is made from its template */
    CharTemplate made(rat->temp); /* what a rat is made with: it fights and carries things of the labyrinth */

    made->npc.fight_mode = 1;
    made->npc_state.frustration = 9;
    made->npc.attack_groups[0] = 5;
    made->npc_state.enemies[0] = pat.nr();
    copy_text(rat->reference, "the old rat");
    copy_text(rat->description, "An old rat.");
    imp.c->dir = DX_RIGHT;

    CHECK(has(imp.say("thrall"), "enthrall whom?"));
    CHECK(has(imp.say("thrall 5000"), "No such character."));
    CHECK(has(imp.say("thrall " + num(imp.c)), "You can't enthrall yourself!"));
    CHECK(has(imp.say("thrall " + num(pat)), "Pat is a player, and you can't enthrall players!"));
    CHECK(has(imp.say("thrall " + num(rat)), "Rat was enthralled."));
    Character thrall;

    for (Character c : Character::all()) {
        if (c.nr() != rat.nr() && c.has(CF_THRALL)) {
            thrall = c;
        }
    }
    REQUIRE(thrall);
    CHECK(std::string(thrall->name) == "Rat");
    CHECK(thrall->npc_state.master == imp.c.nr());
    CHECK(thrall.has(CF_SHUTUP));
    CHECK(thrall->any.group == imp.c.own_group());
    CHECK(thrall->npc.die_at == globals()->ticker + hours(168));
    CHECK(thrall->npc.help_group == imp.c.own_group());
    CHECK(std::string(thrall->reference) == "the old rat");
    CHECK(std::string(thrall->description) == "An old rat.");
    CHECK(thrall->temp == CT_COMPANION);
    CHECK(thrall->npc.fight_mode == 0);
    CHECK(thrall->npc_state.frustration == 0);
    CHECK(thrall->npc.attack_groups[0] == 0);
    CHECK(thrall->npc_state.enemies[0] == 0);
    CHECK(thrall->x == imp.c->x + step_to(DX_RIGHT).dx); /* in front of the imp */
    CHECK(thrall->y == imp.c->y + step_to(DX_RIGHT).dy);
    /* the monster itself is as it was */
    CHECK(rat->temp != CT_COMPANION);
    CHECK(rat->npc_state.master == 0);
    CHECK_FALSE(rat.has(CF_THRALL | CF_SHUTUP));
    CHECK(has(imp.say("thrall " + num(thrall)), "Rat is a companion/thrall, and you can't enthrall them!"));
}

TEST_CASE("#thrall: what the labyrinth destroys does not come along, worn, in the pack or in the hand")
{
    constexpr int KEY = 900, HAT = 901;
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 6});
    CharTemplate made(rat->temp);

    define_item_template(KEY, {.name = "key", .flags = IF_TAKE | IF_LABYDESTROY});
    define_item_template(HAT, {.name = "hat"});
    made->worn[WN_HEAD] = HAT;
    made->worn[WN_NECK] = KEY;
    made->item[0] = KEY;
    made->item[1] = HAT;
    made->citem = KEY;
    CHECK(has(imp.say("thrall " + num(rat)), "Rat was enthralled."));

    Character thrall;

    for (Character c : Character::all()) {
        if (c.has(CF_THRALL)) {
            thrall = c;
        }
    }
    REQUIRE(thrall);
    CHECK(thrall->worn[WN_HEAD] != 0);
    CHECK(thrall->worn[WN_NECK] == 0);
    int hats = 0;

    for (auto [slot, it] : thrall.inventory()) {
        CHECK(it->temp == HAT);
        hats++;
    }
    CHECK(hats == 1);
    CHECK(thrall.hand().empty());
    for (Item it : Item::all()) {
        CHECK(it->temp != KEY);
    }
}

TEST_CASE("#thrall and #summon: a name and a rank, or a name and part of a name, find the n-th matching character")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP | CF_GOD});
    Character a = make_npc({.name = "Giant Rat", .x = ARENA_X + 6});
    make_npc({.name = "Giant Bat", .x = ARENA_X + 9});

    CHECK(has(imp.say("summon Giant Rat"), "Giant Rat was summoned."));
    CHECK(a->x == imp.c->x + step_to(imp.c->dir).dx); /* in front of him */
    CHECK(a->y == imp.c->y + step_to(imp.c->dir).dy);
    CHECK(has(imp.say("summon giant rat"), "Giant Rat was summoned.")); /* small letters will do */
    CHECK(has(imp.say("summon Giant Bat 2"), "Only found 1 Giant Bat."));
    CHECK(has(imp.say("summon Giant Zzz"), "Couldn't find a Giant Zzz."));
    CHECK(has(imp.say("thrall Giant Zzz"), "Couldn't find a Giant Zzz."));
    CHECK(has(imp.say("thrall Giant 99"), "No such rank: 99"));
    CHECK(has(imp.say("thrall Giant Bat"), "Giant Bat was enthralled."));
}

TEST_CASE("#gargoyle and #grolm: an imp starts playing a new gargoyle or grolm, and gets back with #exit")
{
    struct Row {
        const char *command, *name;
        int temp;
    };
    for (const Row &r : {Row{"gargoyle", "Gargoyle", CT_GARGOYLE}, Row{"grolm", "Grolm", CT_GROLM}}) {
        BlankWorld w;
        Speaker imp({.name = "Ivy", .flags = CF_IMP, .x = ARENA_X + 10});

        INFO(std::string(r.command));
        define_char_template(r.temp, {.name = r.name});
        world.char_templates[r.temp].x = ARENA_X; /* where it appears */
        world.char_templates[r.temp].y = ARENA_Y;
        imp.say(r.command);

        Character body;

        for (Character c : Character::all()) {
            if (c->temp == r.temp) {
                body = c;
            }
        }
        REQUIRE(body);
        CHECK(body.has(CF_USURP));
        CHECK(body->any.usurped_by == imp.c.nr());
        CHECK(body->connection == imp.ear.nr);
        CHECK(imp.c.has(CF_CCP));

        char line[] = "exit";

        body.command(line);
        CHECK_FALSE(imp.c.has(CF_CCP));
        CHECK(imp.c->connection == imp.ear.nr);
    }
}

TEST_CASE("#temple and #recall: an imp goes to the imps' temple or to the temple square")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});

    imp.say("temple");
    CHECK(abs(imp.c->x - 800) <= 2);
    CHECK(abs(imp.c->y - 800) <= 2);
    imp.say("recall");
    CHECK(abs(imp.c->x - 512) <= 2);
    CHECK(abs(imp.c->y - 512) <= 2);
}

TEST_CASE("#light: a creator has every light of the map recomputed from the lamps that shine")
{
    BlankWorld w;
    Speaker c({.name = "Cleo", .flags = CF_GOD | CF_CREATOR});
    Item lamp = make_item({.name = "lamp", .x = ARENA_X + 20, .y = ARENA_Y});

    lamp->light[0] = 100; /* nobody told the map */
    Tile::at(ARENA_X - 20, ARENA_Y)->light = 77;
    CHECK(c.say("light").empty());
    CHECK(Tile::at(ARENA_X + 20, ARENA_Y)->light >= 100);
    CHECK(Tile::at(ARENA_X - 20, ARENA_Y)->light == 0);
}
