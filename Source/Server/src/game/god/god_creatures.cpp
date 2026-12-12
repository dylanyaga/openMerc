/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* God commands that make and control creatures: #create, #summon, #mirror, #thrall, usurping, Grolm and Gargoyle, #force, #enemy. */

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "game/npc/brain_data.h"
#include "net/connection.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"

void god_create(Character cn, int x)
{
    int in;

    if (x == 0) {
        cn.log(0, "No such item.\n");
        return;
    } else if (!ItemTemplate(x).sane()) {
        cn.log(0, "Bad item number: %d.\n", x);
        return;
    }
    if (!(ItemTemplate(x)->flags & IF_TAKE)) {
        cn.log(0, "item is not take-able.\n");
        return;
    }
    in = Item::create(x).nr();
    if (in == 0) {
        cn.log(0, "god_create_item() failed.\n");
        return;
    }
    if (!cn.take(Item(in))) {
        cn.log(0, "Your inventory is full!\n");
        return;
    }
    cn.log(1, "created one %s.\n", Item(in)->name);
    chlog(cn.nr(), "IMP: created one %s.", Item(in)->name);
    return;
}

static int find_next_char(int startcn, char *spec1, char *spec2)
{
    int n;
    int rank;

    if (isdigit(*spec2)) {
        rank = atoi(spec2);
    } else {
        rank = -1;
    }
    for (n = startcn + 1; n < MAXCHARS; n++) {
        if (!Character(n).used()) {
            continue;
        }
        if (!strstr(Character(n)->name, spec1)) {
            continue;
        }
        if (rank == -1) {
            if (strstr(Character(n)->name, spec2)) {
                return n;
            }
        } else {
            if (Character(n).rank() == rank) {
                return n;
            }
        }
    }
    return 0;
}

static int invis(int looker, int target)
{
    if (!Character(target).is_invisible()) {
        return 0;
    }
    if (Character(looker).invis_level() >= Character(target).invis_level()) {
        return 0;
    }

    return 1;
}

void god_summon(Character cn, char *spec1, char *spec2, char *spec3)
{
    int co;
    int x, y, xo, yo;
    int which = 1, count = 0;

    if (!*spec1) // no arguments
    {
        cn.log(0, "summon whom?\n");
        return;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!Character(co).sane_used() || invis(cn.nr(), co)) // bad character number
        {
            cn.log(0, "No such character.\n");
            return;
        }
        if (Character(co).is_body()) // dead character
        {
            cn.log(0, "Character recently deceased; try %d.\n", Character(co)->data[CHD_CORPSEOWNER]);
            return;
        }
        if (co == cn.nr()) // self
        {
            cn.log(0, "You can't summon yourself!\n");
            return;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                cn.log(0, "No such rank: %s\n", spec2);
                return;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        if (*spec3) // 3 args
        {
            which = max(atoi(spec3), 1);
        }
        while (count < which) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn.nr()) {
                continue; // ignore self
            }
            if (Character(co).is_body()) {
                continue; // ignore bodies
            }
            if (Character(co).is_player() && !Character(co).active()) {
                continue; // ignore sleeping players
            }
            if (invis(cn.nr(), co)) {
                continue; // ignore whom we cant see
            }
            count++;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                if (count == 0) {
                    cn.log(0, "Couldn't find a %s %s.\n", spec1, spec2);
                } else {
                    cn.log(0, "Only found %d %s %s.\n", count, spec1, spec2);
                }
            } else {
                if (count == 0) {
                    cn.log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
                } else {
                    cn.log(0, "Only found %d %s %s.\n", count, spec1, rank_name[atoi(spec2)]);
                }
            }
            return;
        }
    }

    x = cn->x;
    y = cn->y;
    /* try to transfer char to in front of summoner */
    switch (cn->dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    xo = Character(co)->x;
    yo = Character(co)->y;

    if (!Character(co).transfer_to(x, y)) {
        cn.log(0, "god_transfer_char() failed.\n");

        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
        Character(co).show_effect(FX_TELEPORTMIST);

        return;
    }
    cn.log(1, "%s was summoned.\n", Character(co)->name);
    chlog(cn.nr(), "IMP: summoned %s.", Character(co)->name);
    return;
}

/*   creates a mirror-enemy in front of the target (*spec1) with the skills of target
     with a skillbonus of (*spec2) , no equipment, same spells active              */

void god_mirror(Character cn, char *spec1, char *spec2)
{
    int cc, co, i, hand, bonus = 0;

    co = dbatoi(spec1);
    if (!*spec1) // no arguments
    {
        cn.log(0, "create mirror-enemy of whom?\n");
        return;
    }
    // the checks hold with or without a bonus (they used to run only without
    // one, so "#mirror nobody 5" copied and changed the empty record 0)
    if (!Character(co).sane_used()) // bad character number
    {
        cn.log(0, "No such character.\n");
        return;
    }
    if (Character(co).is_body()) // dead character
    {
        cn.log(0, "Character recently deceased. \n");
        return;
    }
    if (!Character(co).is_player()) // only mirror players (should we allow usurps?)
    {
        cn.log(0, "%s is not a player, and you can't mirror monsters!\n", Character(co)->name);
        return;
    }
    if (co == cn.nr()) // self
    {
        cn.log(0, "You want an enemy? Here it is...!\n");
    }
    if (isdigit(*spec2)) {
        bonus = atoi(spec2);
    }

    if (!(cc = Character::create(CT_MIRROR_GHOST, 0).nr())) {
        cn.log(0, "god_create_char() failed.\n");
        return;
    }

    copy_text(Character(cc)->name, Character(co)->name);
    Character(cc)->sprite = Character(co)->sprite;
    for (i = 0; i < MAXATTRIB; i++) {
        Character(cc)->attrib[i][ST_BARE] = Character(co)->attrib[i][ST_BARE];
    }
    Character(cc)->hp[ST_BARE] = Character(co)->hp[ST_BARE];
    Character(cc)->end[ST_BARE] = Character(co)->end[ST_BARE];
    Character(cc)->mana[ST_BARE] = Character(co)->mana[ST_BARE];
    for (i = 1; i < 35; i++) {
        Character(cc)->skill[i][ST_BARE] = Character(co)->skill[i][ST_BARE];
    }

    // the mirror fights bare-handed: its hand to hand becomes the target's
    // weapon skill plus the bonus, and it gets the god's weapon and armour
    // values (as bonuses: the recompute rebuilds weapon/armor from them).
    // These used to be written to the target player, whose hand to hand
    // skill was replaced for good, and the mirror got neither.
    hand = Character(cc)->skill[SK_HAND][ST_BARE];
    if (Character(co)->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_SEYAN_DU)) // TH -> hand2hand (str,str,agi)
    {
        hand = Character(co)->skill[SK_TWOHAND][ST_BARE] + bonus +
               (Character(co)->attrib[AT_STREN][ST_BARE] - Character(co)->attrib[AT_BRAVE][ST_BARE]) / 5;
    } else if (Character(co)->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) // Dag-> hand2hand (wil,agi,int)
    {
        hand = Character(co)->skill[SK_DAGGER][ST_BARE] + bonus +
               (Character(co)->attrib[AT_INT][ST_BARE] - Character(co)->attrib[AT_STREN][ST_BARE]) / 5;
    } else if (Character(co)->kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR)) // Swo-> hand2hand (wil,agi,str)
    {
        hand = Character(co)->skill[SK_SWORD][ST_BARE] + bonus;
    }
    Character(cc)->skill[SK_HAND][ST_BARE] = max(0, min(hand, 250));

    Character(cc)->weapon_bonus = min((int)cn->weapon, 250);
    Character(cc)->armor_bonus = min((int)cn->armor, 250);
    Character(cc).update();

    Character(cc).place_near(cn->x,
                             cn->y); // to be replaced later by: _fuzzy(cc,Character(co)->x,Character(co)->y);
    //        if (!god_transfer_char(cc, cn->x, cn->y))  {
    //                do_char_log(cn,0,"god_transfer_char() failed.\n");
    //                return;
    //        }

    if (Npc mirror = Character(cc).as_npc()) { /* a new character from a template: an NPC */
        mirror.make_enemy(Character(co), 1);
    }
    cn.log(0, "Mirror of %s active (bonus: %s) \n", spec1, spec2);
    chlog(cn.nr(), "IMP: created mirror against %s.", Character(co)->name);
    return;
}

int god_thrall(Character cn, char *spec1, char *spec2)
{
    int co, ct, x, y, in;

    if (!*spec1) // no arguments
    {
        cn.log(0, "enthrall whom?\n");
        return 0;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!Character(co).sane_used()) // bad character number
        {
            cn.log(0, "No such character.\n");
            return 0;
        }
        if (Character(co).is_body()) // dead character
        {
            cn.log(0, "Character recently deceased; try %d.\n", Character(co)->data[CHD_CORPSEOWNER]);
            return 0;
        }
        if (co == cn.nr()) // self
        {
            cn.log(0, "You can't enthrall yourself!\n");
            return 0;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                cn.log(0, "No such rank: %s\n", spec2);
                return 0;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        while (1) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn.nr()) {
                continue; // ignore self
            }
            if (Character(co).is_body()) {
                continue; // ignore bodies
            }
            break;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                cn.log(0, "Couldn't find a %s %s.\n", spec1, spec2);
            } else {
                cn.log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
            }
            return 0;
        }
    }

    if (Character(co).is_player()) {
        cn.log(0, "%s is a player, and you can't enthrall players!\n", Character(co)->name);
        return 0;
    }

    if (Character(co).is_companion()) {
        cn.log(0, "%s is a companion/thrall, and you can't enthrall them!\n", Character(co)->name);
        return 0;
    }

    x = cn->x;
    y = cn->y;
    /* try to transfer char to in front of summoner */
    switch (cn->dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    if (!(ct = Character::create(Character(co)->temp, 1).nr())) {
        cn.log(0, "god_create_char() failed.\n");
        return 0;
    }

    copy_text(Character(ct)->name, Character(co)->name);
    copy_text(Character(ct)->reference, Character(co)->reference);
    copy_text(Character(ct)->description, Character(co)->description);

    /* tricky: make thrall act like a ghost companion */
    Character(ct)->temp = CT_COMPANION;
    Character(ct)->data[NPD_DIEAT] = globals()->ticker + hours(168); // die in one week if not otherwise
    Character(ct)->data[CHD_GROUP] = 65536 + cn.nr();                // set group
    Character(ct)->data[NPD_HELPGROUP] = 65536 + cn.nr();            // protect all other members of this group

    /* make thrall harmless */
    Character(ct)->data[NPD_FIGHTMODE] = 0;      // do not interfere in fights
    Character(ct)->data[NPD_FRUST] = 0;          // no walking around
    Character(ct)->data[NPD_ATTACKGROUP1ST] = 0; // don't attack anyone
    Character(ct)->data[CHD_ENEMY1ST] = 0;       // no enemies
    Character(ct)->data[CHD_MASTER] = cn.nr();   // obey and protect enthraller

    Character(ct)->flags |= CF_SHUTUP | CF_THRALL;

    for (auto [slot, it] : Character(ct).worn()) {
        if (it->flags & IF_LABYDESTROY) {
            it->used = 0;
            Character(ct)->worn[slot] = 0;
        }
    }

    for (auto [slot, it] : Character(ct).inventory()) {
        if (it->flags & IF_LABYDESTROY) {
            it->used = 0;
            Character(ct)->item[slot] = 0;
        }
    }

    if ((in = Character(ct).hand().item().nr()) && (Item(in)->flags & IF_LABYDESTROY)) {
        Item(in)->used = 0;
        Character(ct).hand().clear();
    }

    if (!Character(ct).place_near(x, y)) {
        cn.log(0, "god_drop_char_fuzzy() called from god_thrall() failed.\n");
        Character(ct).destroy_items();
        Character(ct)->used = USE_EMPTY;
        return 0;
    }
    cn.log(1, "%s was enthralled.\n", Character(co)->name);
    chlog(cn.nr(), "IMP: enthralled %s.", Character(co)->name);
    return ct;
}

void god_usurp(Character cn, Character co)
{
    int nr;

    if (!target_ok(cn, co)) {
        return;
    } else if (!co.used() || !(co.sane() && !co.is_player())) {
        cn.log(0, "Character %d is not an NPC.\n", co.nr());
        return;
    }

    chlog(cn.nr(), "IMP: Usurping %s (%d, t=%d)", co->name, co.nr(), co->temp);

    co->flags |= CF_USURP;
    nr = cn->player;

    co->player = nr;
    game().net.connection(nr).usnr = co.nr();

    if (cn.is_usurp()) {
        co->data[CHD_USURP] = cn->data[CHD_USURP];
        cn->data[CHD_USURP] = 0;
    } else {
        co->data[CHD_USURP] = cn.nr();
        cn->flags |= CF_CCP;
    }

    if (cn.is_player()) {
        cn->tavern_x = cn->x;
        cn->tavern_y = cn->y;
        cn.transfer_to(10, 10);
        if (!cn->data[CHD_AFK]) {
            cn.toggle_afk(NULL);
        }
    }
    game().login.log_out(cn, nr, LO_USURP);

    co.update();
}

void god_exit_usurp(Character cn)
{
    int co, nr;

    cn->flags &= ~(CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
    co = cn->data[CHD_USURP];
    Character(co)->flags &= ~CF_CCP;

    nr = cn->player;

    Character(co)->player = nr;
    game().net.connection(nr).usnr = co;
    Character(co).transfer_to(512, 512); // simulate recall
    Character(co).toggle_afk(NULL);

    cn.update();
}

void god_grolm(Character cn)
{
    int co;

    co = Npc::spawn(CT_GROLM, 1).nr();
    if (co) {
        chlog(cn.nr(), "IMP: is now playing %s (%d)", Character(co)->name, co);
        god_usurp(cn, Character(co));
    }
}

void god_grolm_info(Character cn)
{
    static const char *states[3] = {"at_home", "moving_out", "moving_in"};
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (Character(co)->temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || Character(co)->used != USE_ACTIVE || Character(co).is_body()) {
        cn.log(1, "Grolmy is dead.\n");
        return;
    }

    cn.log(2, "Current state=%s, runs=%d, timer=%2.2fm, id=%d.\n",
           (StunrunData(Character(co)).state() >= 0 && StunrunData(Character(co)).state() <= 2)
                   ? states[StunrunData(Character(co)).state()]
                   : "unknown",
           StunrunData(Character(co)).runs(),
           (double)(globals()->ticker - StunrunData(Character(co)).hometime()) / (TICKS * 60.0), co);
}

void god_grolm_start(Character cn)
{
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (Character(co)->temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || Character(co)->used != USE_ACTIVE || Character(co).is_body()) {
        cn.log(1, "Grolmy is dead.\n");
        return;
    }

    if (StunrunData(Character(co)).state() != 0) {
        cn.log(1, "Grolmy is already moving.\n");
        return;
    }

    StunrunData(Character(co)).set_state(1);
}

void god_gargoyle(Character cn)
{
    int co;

    co = Npc::spawn(CT_GARGOYLE, 1).nr();
    if (co) {
        chlog(cn.nr(), "is now playing %s (%d)", Character(co)->name, co);
        god_usurp(cn, Character(co));
    }
}

void god_minor_racechange(Character cn,
                          int t) // note: cannot deal with values which are already higher than the new max!
{
    int n;

    if (!cn.sane() || !CharTemplate(t).sane()) {
        return;
    }

    chlog(cn.nr(), "Changed into %s", CharTemplate(t)->name);

    cn->hp[ST_PRESET] = CharTemplate(t)->hp[ST_PRESET];
    cn->hp[ST_MAX] = CharTemplate(t)->hp[ST_MAX];
    cn->hp[ST_DIFFICULTY] = CharTemplate(t)->hp[ST_DIFFICULTY];

    cn->end[ST_PRESET] = CharTemplate(t)->end[ST_PRESET];
    cn->end[ST_MAX] = CharTemplate(t)->end[ST_MAX];
    cn->end[ST_DIFFICULTY] = CharTemplate(t)->end[ST_DIFFICULTY];

    cn->mana[ST_PRESET] = CharTemplate(t)->mana[ST_PRESET];
    cn->mana[ST_MAX] = CharTemplate(t)->mana[ST_MAX];
    cn->mana[ST_DIFFICULTY] = CharTemplate(t)->mana[ST_DIFFICULTY];

    cn->sprite = CharTemplate(t)->sprite;

    if (cn->kindred & KIN_PURPLE) {
        cn->kindred = CharTemplate(t)->kindred | KIN_PURPLE;
    } else {
        cn->kindred = CharTemplate(t)->kindred;
    }

    cn->temp = t;
    cn->weapon_bonus = CharTemplate(t)->weapon_bonus;
    cn->armor_bonus = CharTemplate(t)->armor_bonus;
    cn->gethit_bonus = CharTemplate(t)->gethit_bonus;

    // character flags??

    for (n = 0; n < MAXATTRIB; n++) {
        cn->attrib[n][ST_PRESET] = CharTemplate(t)->attrib[n][ST_PRESET];
        cn->attrib[n][ST_MAX] = CharTemplate(t)->attrib[n][ST_MAX];
        cn->attrib[n][ST_DIFFICULTY] = CharTemplate(t)->attrib[n][ST_DIFFICULTY];
    }

    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][ST_BARE] == 0 && CharTemplate(t)->skill[n][ST_BARE]) {
            cn->skill[n][ST_BARE] = CharTemplate(t)->skill[n][ST_BARE];
            xlog("added %s to %s", skill_table[n].name, cn->name);
        }
        cn->skill[n][ST_PRESET] = CharTemplate(t)->skill[n][ST_PRESET];
        cn->skill[n][ST_MAX] = CharTemplate(t)->skill[n][ST_MAX];
        cn->skill[n][ST_DIFFICULTY] = CharTemplate(t)->skill[n][ST_DIFFICULTY];
    }

    cn->data[CHD_RANKBONUS] = 0; // reset level
    cn.check_new_level();
}

void god_force(Character cn, char *whom, char *text)
{
    int co;

    if (cn.nr() <= 0) {
        return;
    }

    if (!*whom) {
        cn.log(0, "#FORCE whom?\n");
        return;
    }
    co = cn.char_from_arg(whom);
    if (co <= 0) {
        cn.log(0, "No such character.\n");
        return;
    }
    if (!Character(co).used()) {
        cn.log(0, "Character is not active.\n");
        return;
    }
    if (Character(co).is_player() && !cn.is_god()) {
        cn.log(0, "Not allowed to #FORCE players.\n");
        return;
    }
    if (!text || !*text) {
        cn.log(0, "#FORCE %s to what?\n", Character(co)->name);
        return;
    }
    chlog(cn.nr(), "IMP: Forced %s (%d) to \"%s\"", Character(co)->name, co, text);
    Character(co).say(text);
    cn.log(2, "%s was forced.\n", Character(co)->name);
}

/* CS, 991205: #ENEMY <NPC> <char> */
void do_enemy(Character cn, char *npc, char *victim)
{
    int co, cv;

    if (!*npc) {
        cn.log(0, "Make whom the enemy of whom?\n");
        return;
    }
    co = dbatoi(npc);
    if (co == 0) {
        cn.log(0, "No such character: '%s'.\n", npc);
        return;
    }
    if (!Character(co).used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (Character(co).is_player()) {
        cn.log(0, "#ENEMY only works on NPCs; %s is a player.\n", Character(co)->name);
        return;
    }
    Npc enemy_of = Character(co).as_npc();
    if (!enemy_of) {
        cn.log(0, "#ENEMY only works on NPCs; %s is dead.\n", Character(co)->name);
        return;
    }
    if (!*victim) {
        enemy_of.tell_enemies(cn);
        return;
    }
    cv = dbatoi(victim);
    if (cv == 0) {
        cn.log(0, "No such character: '%s'.\n", victim);
        return;
    }
    if (!Character(cv).used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (enemy_of.has_enemy(Character(cv))) {
        if (!enemy_of.remove_enemy(cv)) {
            cn.log(0, "Can't remove %s from %s's enemy list!\n", Character(cv)->name, Character(co)->name);
            xlog("#ENEMY failed to remove %s from %s's enemy list.", Character(cv)->name, Character(co)->name);
        } else {
            cn.log(0, "Removed %s from %s's enemy list.\n", Character(cv)->name, Character(co)->name);
            chlog(cn.nr(), "IMP: Removed %s from %s's enemy list.\n", Character(cv)->name, Character(co)->name);
        }
        return;
    }
    if (Character(co)->data[CHD_GROUP] == Character(cv)->data[CHD_GROUP]) {
        cn.log(0, "%s refuses to fight %s.\n", Character(co)->name, Character(cv)->name);
        return;
    }
    if (!enemy_of.make_enemy(Character(cv), 1)) {
        cn.log(0, "%s can't handle any more enemies.\n", Character(co)->name);
        return;
    }
    if (cn->text[1][0]) {
        Character(co).speak(Character(co)->text[1], Character(cv)->name);
    }
    chlog(cn.nr(), "IMP: Made %s an enemy of %s", Character(cv)->name, Character(co)->name);
    chlog(co, "Added %s to kill list (#ENEMY by %s)", Character(cv)->name, cn->name);
    cn.log(2, "%s is now an enemy of %s.\n", Character(cv)->name, Character(co)->name);
}
