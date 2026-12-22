/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* God commands that change a character: password, place, experience, gold, flags, race, looks, name. */

#include <sys/stat.h>
#include <fcntl.h>

#include "core/server.h"
#include "app/app.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/world/area.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"

int god_change_pass(Character cn, Character co, char *pass)
{
    int hash, n;

    if (co.nr() < 1 || co.nr() >= MAXCHARS) {
        cn.log(0, "Character out of bounds.\n");
        return 0;
    }
    if (!pass || !*pass) {
        if (cn != co) {
            cn.log(1, "Removed %s's password.\n", co->name);
        } else {
            cn.log(1, "Removed password.\n");
        }
        chlog(cn.nr(), "Removed password");
        co->flags &= ~CF_PASSWD;
        bzero(co->passwd, sizeof(co->passwd));
        return 1;
    }
    memcpy(co->passwd, pass, 15);
    co->passwd[15] = 0;

    if (cn != co) {
        cn.log(1, "Set %s's password to \"%s\".\n", co->name, co->passwd);
    } else {
        cn.log(1, "Set your password to \"%s\".\n", co->passwd);
    }

    for (n = hash = 0; n < 15 && co->passwd[n]; n++) {
        hash ^= (co->passwd[n] << (n * 2));
    }

    chlog(cn.nr(), "Set %s's (%d) password to hash %u", co->name, co.nr(), hash);

    co->flags |= CF_PASSWD;

    return 1;
}

/* CS, 991128: GOTO n|e|s|w <nnn> */
void god_goto(Character cn, Character co, const char *cx, const char *cy)
{
    int xo, yo;

    xo = co->x;
    yo = co->y;

    if (!*cy) // GOTO to a character
    {
        int who = dbatoi(cx);
        if (!Character(who).sane() || (Character(who).is_god() && !cn.is_god())) {
            cn.log(0, "Bad character: %s!\n", cx);
            return;
        } else if (co.transfer_to(Character(who)->x, Character(who)->y)) {
            chlog(cn.nr(), "IMP: transferred %s to %s (%s).", co->name, Character(who)->name,
                  get_area_m(Character(who)->x, Character(who)->y, 0));
            if (!co.is_invisible()) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                co.show_effect(FX_TELEPORTMIST);
            }
            return;
        }
    } else // x,y coordinates
    {
        int x, y;

        x = co->x;
        y = co->y;
        if (!strcasecmp(cx, "n")) {
            x -= atoi(cy);
        } else if (!strcasecmp(cx, "e")) {
            y += atoi(cy);
        } else if (!strcasecmp(cx, "s")) {
            x += atoi(cy);
        } else if (!strcasecmp(cx, "w")) {
            y -= atoi(cy);
        } else {
            x = atoi(cx);
            y = atoi(cy);
        }
        if (!SANEXY(x, y)) {
            cn.log(0, "Bad coordinates(%d %d)\n", x, y);
            return;
        }
        if (co.transfer_to(x, y)) {
            chlog(cn.nr(), "IMP: transferred %s to %d,%d (%s).", co->name, x, y, get_area_m(x, y, 0));
            if (!co.is_invisible()) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                co.show_effect(FX_TELEPORTMIST);
            }
            return;
        }
    }
    cn.log(0, "GOTO failed. Dykstra was right (Elrac will explain this comment if you ask nicely).\n");
    return;
}

/* the target a god command names: nobody (0) or a number past the characters is refused with a word to cn */
bool target_ok(Character cn, Character co)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return false;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return false;
    }
    return true;
}

void god_tavern(Character cn)
{
    // DB: tavern does nothing to NPCs... But better be safe than sorry ;-)
    if (cn.is_usurp()) {
        cn.log(0, "Not with NPCs!\n");
        return;
    }
    cn.leave_build_mode();
    cn->tavern_x = cn->x;
    cn->tavern_y = cn->y;
    chlog(cn.nr(), "Entered tavern");
    game().login.log_out(cn, cn->connection, LO_TAVERN);
}

void ExpChange::apply(Character cn, Character co, int v) const
{
    if (!target_ok(cn, co)) {
        return;
    } else if (v < 0) {
        cn.log(0, "%s", negative_text);
        return; // #lower went on and raised the character, unlike #raise
    }
    change(co, v);

    cn.log(1, "%s %s by %d.\n", verb, co->name, v);
    chlog(cn.nr(), "IMP: %s %s by %d.", verb, co->name, v);
    co.log(0, "%s %d experience points.\n", told, v);

    if (after) {
        after(co);
    }
}

const ExpChange exp_raise{.negative_text = "Raising by a negative amount??\n",
                          .verb = "Raised",
                          .told = "You have been rewarded by the gods. You received",
                          .change =
                                  [](Character co, int v) {
                                      co->points += v;
                                      co->points_tot += v;
                                  },
                          .after = [](Character co) { co.check_new_level(); }};

const ExpChange exp_lower{.negative_text = "Lowering by a negative amount??\n",
                          .verb = "Lowered",
                          .told = "You have been punished by the gods. You lost",
                          .change = [](Character co, int v) {
                              co->points_tot -= v;
                              co->points -= v;
                          }};

/* CS, 991127: Now takes either <silver> or <gold> <silver> */
void god_gold_char(Character cn, Character co, int v, char *silver)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (v < 0) {
        cn.log(0, "Handing out negative gold?\n");
        return;
    } else if (*silver && (atoi(silver) < 0)) {
        cn.log(0, "Handing out negative silver?\n");
        return;
    }
    if (*silver) {
        v = v * 100 + atoi(silver);
    }
    co->gold += v;

    cn.log(1, "Added %dG %dS to %s.\n", v / 100, v % 100, co->name);
    chlog(cn.nr(), "IMP: Added %dG %dS to %s.", v / 100, v % 100, co->name);
    co.log(0, "You have been rewarded by the gods. You received %dG %dS.\n", v / 100, v % 100);

    co.update();
}

void god_erase(Character cn, Character co, int erase_player)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is unused anyway.\n", co.nr());
        return;
    }

    if (co.is_played() && !erase_player) {
        cn.log(0, "%-.20s is a player or QM; use #PERASE if you insist.\n", co->name);
        return;
    }
    if (erase_player && !co.is_played()) {
        cn.log(0, "%-.20s is not a player; use #ERASE for NPCs.\n", co->name);
        return;
    }
    if (erase_player) {
        if (co->connection) {
            game().login.log_out(co, co->connection, LO_SHUTDOWN);
        }
        co->used = USE_EMPTY;
        chlog(cn.nr(), "IMP: Erased player %d (%-.20s).", co.nr(), co->name);
        cn.log(1, "Player %d (%-.20s) is no more.\n", co.nr(), co->name);
    } else {
        co.die(Character());
        chlog(cn.nr(), "IMP: Erased NPC %d (%-.20s).", co.nr(), co->name);
        cn.log(1, "NPC %d (%-.20s) is no more.\n", co.nr(), co->name);
    }
}

void god_kick(Character cn, Character co)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used() || !co.is_player()) {
        cn.log(0, "Character %d is not a player!\n", co.nr());
        return;
    }
    game().login.log_out(co, co->connection, LO_IDLE);
    cn.log(1, "Kicked %s.\n", co->name);
    chlog(cn.nr(), "IMP: kicked %s (%d)", co->name, co.nr());
    co->flags |= CF_KICKED;
}

void god_skill(Character cn, Character co, int n, int val)
{
    if (n == -1) // no skill of that name or number
    {
        cn.log(0, "No such skill.\n");
        return;
    } else if (!target_ok(cn, co)) {
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not in the game!\n", co.nr());
        return;
    } else if (!SANESKILL(n)) {
        cn.log(0, "Skill number %d out of range.\n", n);
        return;
    } else if (val < 0 || val > 199) {
        cn.log(0, "Skill amount %d out of range.\n", val);
        return;
    }
    co->skill[n][ST_BARE] = val;
    co.update();

    cn.log(1, "Set %s of %s to %d.\n", skill_table[n].name, co->name, val);
    chlog(cn.nr(), "IMP: Set %s of %s to %d.", skill_table[n].name, co->name, val);
}

void god_donate_item(int in, int place)
{
    static int don_x[] = {497, 560}; // Temple of Skua
    static int don_y[] = {512, 542}; // Temple of the Purple One
    int x, y;

    if (!Item(in).sane_used()) {
        xlog("Attempt to god_donate_item %d", in);
        return;
    }
    if (place < 1 || place > 2) {
        place = RANDOM(2) + 1;
    }

    x = don_x[place - 1];
    y = don_y[place - 1];

    if (!Item(in).drop_near(x, y)) {
        Item(in)->used = USE_EMPTY;
    }
}

void god_set_flag(Character cn, Character co, unsigned long long flag)
{
    const char *ptr = "unknown";

    if (!co || !co.sane()) {
        cn.log(0, "Character %d does not exist, dude!\n", co.nr());
        return;
    }

    co->flags ^= flag;

    switch (flag) {
    case CF_IMMORTAL:
        ptr = "immortal";
        break;
    case CF_GOD:
        ptr = "god";
        break;
    case CF_CREATOR:
        ptr = "creator";
        break;
    case CF_BUILDMODE:
        ptr = "buildmode";
        break;
    case CF_RESPAWN:
        ptr = "respawn";
        break;
    case CF_PLAYER:
        ptr = "player";
        break;
    case CF_CCP:
        ptr = "ccp";
        break;
    case CF_NEWUSER:
        ptr = "newuser";
        break;
    case CF_NOTELL:
        ptr = "notell";
        break;
    case CF_NOSHOUT:
        ptr = "noshout";
        break;
    case CF_MERCHANT:
        ptr = "merchant";
        break;
    case CF_STAFF:
        ptr = "staff";
        break;
    case CF_NOHPREG:
        ptr = "nohpreg";
        break;
    case CF_NOENDREG:
        ptr = "noendreg";
        break;
    case CF_NOMANAREG:
        ptr = "nomanareg";
        break;
    case CF_INVISIBLE:
        ptr = "invisible";
        co.show_effect(FX_TELEPORTMIST);
        break;
    case CF_INFRARED:
        ptr = "infrared";
        break;
    case CF_BODY:
        ptr = "body";
        break;
    case CF_UNDEAD:
        ptr = "undead";
        break;
    case CF_NOMAGIC:
        ptr = "nomagic";
        break;
    case CF_STONED:
        ptr = "stoned";
        break;
    case CF_USURP:
        ptr = "usurp";
        break;
    case CF_IMP:
        ptr = "imp";
        break;
    case CF_SHUTUP:
        ptr = "shutup";
        break;
    case CF_NODESC:
        ptr = "nodesc";
        break;
    case CF_PROF:
        ptr = "prof";
        break;
    case CF_NOLIST:
        ptr = "nolist";
        break;
    case CF_NOWHO:
        ptr = "nowho";
        break;
    case CF_SAFE:
        ptr = "safe";
        break;
    case CF_POH:
        ptr = "purple of honor";
        break;
    case CF_POH_LEADER:
        ptr = "poh leader";
        break;
    case CF_GOLDEN:
        ptr = "golden list";
        break;
    case CF_BLACK:
        ptr = "black list";
        break;
    case CF_GREATERGOD:
        ptr = "greater god";
        break;
    case CF_GREATERINV:
        ptr = "greater inv";
        if (cn.has(CF_GREATERINV)) {
            cn->flags |= CF_INVISIBLE;
            ptr = "greater inv & invisible";
        }
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn.nr(), "IMP: set %s (%llX) on %s (%d) to %s", ptr, flag, co->name, co.nr(),
          (co->flags & flag) ? "on" : "off");
    cn.log(3, "Set %s on %s to %s.\n", ptr, co->name, (co->flags & flag) ? "on" : "off");

    if (flag == CF_STAFF) {
        if (co->kindred & KIN_PURPLE) {
            co->temple_x = co->tavern_x = 558;
            co->temple_y = co->tavern_y = 542;
        } else if (co.is_staff()) {
            co->temple_x = co->tavern_x = 813;
            co->temple_y = co->tavern_y = 165;
        } else {
            co->temple_x = co->tavern_x = 512;
            co->temple_y = co->tavern_y = 512;
        }
    }
}

void god_set_gflag(Character cn, int flag)
{
    const char *ptr = "unknown";

    globals()->flags ^= flag;

    switch (flag) {
    case GF_LOOTING:
        ptr = "looting";
        break;
    case GF_MAYHEM:
        ptr = "mayhem";
        break;
    case GF_CAP:
        ptr = "cap";
        break;
    case GF_SPEEDY:
        ptr = "speedy";
        break;
    case GF_CLOSEENEMY:
        ptr = "close enemy";
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn.nr(), "IMP: set %s (%X) to %s", ptr, flag, (globals()->flags & flag) ? "on" : "off");
    cn.log(3, "Set %s to %s.\n", ptr, (globals()->flags & flag) ? "on" : "off");
}

/* toggle purple (PK) status */
void god_set_purple(Character cn, Character co)
{
    if (!target_ok(cn, co)) {
        return;
    }
    co->kindred ^= KIN_PURPLE;
    cn.log(1, "%s purple: %s.\n", co->name, co.is_purple() ? "on" : "off");
    chlog(cn.nr(), "IMP: Set purple status of %s to %s.", co->name, co.is_purple() ? "on" : "off");
    /* CS, 000209: Reset last kill time and victim */
    if (!co.is_purple()) {
        co->player.attack_time = 0;
        co->player.attack_victim = 0;
        co->temple_x = 512;
        co->temple_y = 512;
    } else {
        co->temple_x = 558;
        co->temple_y = 542;
    }
}

void god_racechange(Character co, int temp)
{
    int n;
    struct character old;

    if (!co.sane_used() || !co.is_player()) {
        return;
    }

    co.destroy_items();

    old = co.rec();

    co.rec() = CharTemplate(temp).rec();

    co->temp = temp;
    co->pass1 = old.pass1;
    co->pass2 = old.pass2;
    co->gold = old.gold;

    copy_text(co->name, old.name);
    copy_text(co->reference, old.name);
    copy_text(co->description, old.description);

    co->dir = old.dir;

    co->temple_x = co->tavern_x = HOME_MERCENARY_X;
    co->temple_y = co->tavern_y = HOME_MERCENARY_Y;

    co->creation_date = old.creation_date;
    co->login_date = old.login_date;
    co->flags = old.flags;
    if (old.kindred & KIN_PURPLE) {
        co->kindred |= KIN_PURPLE;
        co->temple_x = 558;
        co->temple_y = 542;
    }
    co->total_online_time = old.total_online_time;
    co->current_online_time = old.current_online_time;
    co->comp_volume = old.comp_volume;
    co->raw_volume = old.raw_volume;
    co->idle = old.idle;

    co->a_end = 1000000;
    co->a_hp = 1000000;
    co->a_mana = 1000000;

    co->x = old.x;
    co->y = old.y;
    co->tox = old.tox;
    co->toy = old.toy;
    co->frx = old.frx;
    co->fry = old.fry;

    co->mode = old.mode;
    co->used = USE_ACTIVE;
    co->connection = old.connection;
    co->alignment = 0;
    co->luck = old.luck;
    co->light = old.light;
    co->status = old.status;
    co->status2 = old.status2;

    for (n = 0; n < MAXINV; n++) {
        co->item[n] = 0;
    }

    for (n = 0; n < MAXWORN; n++) {
        co->worn[n] = 0;
    }

    for (n = 0; n < MAXSPELL; n++) {
        co->spell[n] = 0;
    }

    co->any = old.any;
    char_layout::assign_numbers(co->player, old.player);
    co->corpse = old.corpse;
    char_layout::assign_numbers(co->npc, old.npc);
    char_layout::assign_numbers(co->npc_state, old.npc_state);

    co->player.pent_exp = 0;      // pentagram experience
    co->player.gorge_solved = 0;  // highest gorge solved
    co->player.seyan_shrines = 0; // seyan'du sword bits
    co->player.arena_monster = 0; // arena monster reset
    co->player.rank_bonus = 0;    // current rank

    for (n = 0; n < MAXDEPOT; n++) {
        co->depot[n] = old.depot[n];
    }

    co.update();
}

/* #save <player>: export the player's login file <export_dir>/<name>.moa
   (export_dir in server.conf, default .save), the file the client loads
   with "Load" - for account recovery */
int god_save(Character cn, Character co)
{
    int handle;
    char buf[300];
    const char *dir = app().config.get("export_dir", ".save");

    if (!target_ok(cn, co)) {
        return 0;
    } else if (!co.is_player()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return 0;
    }

    if (mkdir(dir, 0700) == -1 && errno != EEXIST) {
        cn.log(0, "Could not create the export directory.\n");
        xlog("god_save: mkdir(%s): %s", dir, strerror(errno));
        return 0;
    }
    snprintf(buf, sizeof(buf), "%s/%.40s.moa", dir, co->name);
    handle = open(buf, O_WRONLY | O_TRUNC | O_CREAT, 0600);
    if (handle == -1) {
        cn.log(0, "Could not open file.\n");
        perror(buf);
        return 0;
    }
    xwrite(handle, &co, 4);
    xwrite(handle, &co->pass1, 4);
    xwrite(handle, &co->pass2, 4);
    xwrite(handle, co->name, 40);
    xwrite(handle, (char *)&co.rec() + offsetof(struct character, temp),
           4); // 2-byte temp + next 2 bytes, as the file always had
    close(handle);
    cn.log(1, "Saved as %s.\n", buf);
    chlog(cn.nr(), "IMP: Saved %s as %s.", co->name, buf);

    return 1;
}

void god_slap(Character cn, Character co)
{
    // DB: why else ... else .. else ?
    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not active.\n", co.nr());
        return;
    } else if (!co.active() || co.is_god()) {
        cn.log(0, "%s is not available to feel your punishment.\n", co->name);
        return;
    }

    co.slap(cn);
}

void god_spritechange(Character cn, Character co, int sprite)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not active.\n", co.nr());
        return;
    } else if (sprite > 31 || sprite < 0) {
        cn.log(0, "Sprite base out of bounds.\n");
        return;
    } else if (sprite == 14) {
        // set 14's image block (16336-17359) is world graphics (mine walls,
        // doors, furniture), not a character: docs/original-notes/README.MD
        cn.log(0, "Sprite base 14 is not a character (world graphics).\n");
        return;
    } else if (co.is_player() && !cn.is_god()) {
        cn.log(0, "Sorry, you cannot change a player's sprite.\n");
        return;
    }

    chlog(cn.nr(), "IMP: changed sprite of %s (%d) from %d to %d", co->name, co.nr(), (co->sprite - 2000) / 1024,
          sprite);
    cn.log(0, "%s former sprite base was %d.\n", co->name, (co->sprite - 2000) / 1024);
    co->sprite = sprite * 1024 + 2000;
}

void god_luck(Character cn, Character co, int val)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (!co.is_player()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return;
    }
    co->luck = val;

    cn.log(2, "Set %s luck to %d.\n", co->name, val);
    chlog(cn.nr(), "IMP: Set %s luck to %d.", co->name, val);
}

void god_reset_description(Character cn, Character co)
{
    char old_desc[LENDESC];

    if (!target_ok(cn, co)) {
        return;
    } else if (!co.is_played()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return;
    }

    if (co.has(CF_NODESC)) // is currently hindered from describing self
    {
        co->flags &= ~CF_NODESC;
        cn.log(2, "%s is again able to change his/her description.\n", co->name);
        co.log(0, "The gods have restored your ability to describe yourself.\n");
        chlog(cn.nr(), "IMP: reset NODESC flag on %s", co->name);
    } else {
        strncpy(old_desc, co->description, LENDESC);
        format_text(co->description, "%s chose an indecent description and it was removed by the gods.", co->name);
        co->flags |= CF_NODESC;
        cn.log(2, "Reset description of %s (%d).\n", co->name, co.nr());
        co.log(0, "A god has removed your inappropriate description.\n");
        chlog(cn.nr(), "IMP: reset description of %s (%d)", co->name, co.nr());
        chlog(co.nr(), "previous description: %-.*s", LENDESC, old_desc);
    }
}

void god_set_name(Character cn, Character co, char *name)
{
    if (!target_ok(cn, co)) {
        return;
    } else if (!cn.is_god() && co->npc_state.master != cn.nr()) {
        cn.log(0, "Character %d isn't one of your thralls.\n", co.nr());
        return;
    }

    if (!name || strlen(name) < 3 || strlen(name) > 35) {
        cn.log(0, "Name too short or long.\n");
        return;
    }
    //titlecase_str(name);

    chlog(cn.nr(), "IMP: changed name %s (%d) to %s", co->name, co.nr(), name);

    copy_text(co->name, name);
    copy_text(co->reference, name);
    cn.log(1, "Done.\n");

    co.update();
}

void god_shutup(Character cn, Character co)
{
    god_set_flag(cn, co, CF_SHUTUP);
    if (co.nr() < 0 || co.nr() >= MAXCHARS) { /* refused by god_set_flag; there is no record to name */
        return;
    }
    if (cn.has(CF_IMP | CF_GOD)) {
        return;
    }

    game().announcer.imps(2, "%s set %s %s shutup (just for info).\n", cn->name, co->name,
                          co.has(CF_SHUTUP) ? "on" : "off");
}

void god_steal(Character cn, const char *cv, const char *ci)
{
    int n;
    int i_index = 0;
    char found_i = 0;
    char found_d = 0;
    char found_e = 0;

    Character co(dbatoi(cv));
    int in = atoi(ci);

    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    } else if (in == 0) {
        return;
    }

    //look through depot and inventory for this item
    for (n = 0; n < MAXINV; n++) {
        if ((unsigned int)in == co->item[n]) {
            i_index = n;
            found_i = !(0);
            break;
        }
    }

    if (!found_i) {
        for (n = 0; n < MAXDEPOT; n++) {
            if ((unsigned int)in == co->depot[n]) {
                i_index = n;
                found_d = !(0);
                break;
            }
        }
    }

    if (!found_i && !found_d) {
        for (n = 0; n < MAXWORN; n++) {
            if ((unsigned int)in == co->worn[n]) {
                i_index = n;
                found_e = !(0);
                break;
            }
        }
    }

    if (found_i | found_d | found_e) {
        if (cn.take(Item(in))) {
            if (found_i) {
                co->item[i_index] = 0;
            } else if (found_d) {
                co->depot[i_index] = 0;
            } else if (found_e) {
                co->worn[i_index] = 0;
            }

            cn.log(1, "You stole %s from %s.\n", Item(in)->reference, co->name);
        } else {
            cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
        }
    } else {
        cn.log(0, "Item not found.\n");
    }
}
