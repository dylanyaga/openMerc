/*
 * Combat: attacking, hurting and dying, the experience it earns, new ranks,
 * who may attack whom, enemies and fleeing. Character methods, declared in
 * core/entity/character.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/driver.h"
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/do.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"

/* a dead NPC's body belongs to the player who killed it (or whose follower did) */
#define KILLERONLY

int Character::score() const
{
    Character cn = *this;
    return (int)(sqrt(cn->points_tot)) / 7 + 7;
}

void Character::forget_as_enemy() const
{
    Character co = *this;
    int n, m;

    for (n = 1; n < MAXCHARS; n++) {
        for (m = 0; m < 4; m++) {
            if (Character(n)->enemy[m] == co.nr()) {
                Character(n)->enemy[m] = 0;
            }
        }
    }
}

// For examining a corpse for special stuff at a glance with Sense Magic.
// msg must be a Character::log() format string like "you see %s in the corpse.\n".
void Character::sense_corpse(Character co, const char *msg) const
{
    Character cn = *this;
    int in, n;

    // Check for unique weapon in hand
    if ((in = co->worn[WN_RHAND]) && is_unique(in) && cn->skill[SK_SENSE][5] > RANDOM(200)) {
        cn.log(0, msg, "a rare weapon");
    }
    // Check for items in inventory
    /* SH 30.06.00 */
    for (n = 0; n < MAXINV; n++) {
        if (!(in = co->item[n])) {
            continue;
        }
        if (!(Item(in)->flags & IF_MAGIC)) {
            continue; // this item havent 'magic' flag
        }
        if (is_unique(in) && cn->skill[SK_SENSE][5] > RANDOM(200)) {
            cn.log(0, msg, "a rare weapon");
            continue;
        }
        if (is_scroll(in) && cn->skill[SK_SENSE][5] > RANDOM(200)) {
            cn.log(0, msg, "a magical scroll");
            continue;
        }
        if (is_potion(in) && cn->skill[SK_SENSE][5] > RANDOM(200)) {
            cn.log(0, msg, "a magical potion");
            continue;
        }
        if ((Item(in)->placement & 0x00) && cn->skill[SK_SENSE][5] > RANDOM(200)) {
            cn.log(0, msg, " a magical belt");
            continue;
        }
    }
}

// note: cn may be zero!!
/* the sound a dying character makes: Grolms and Gargoyles (by what they
   look like: sprite sets 10 and 16) have their own cries, 17 and 18; the
   rest use their sound group's death cry (sound + 2). The original gave the
   species cries only to the pentagram/arena Grolms and Gargoyles (templates
   364-381); a data fix can't do it, as `sound` is the base of a whole
   group (spell +1, death +2, miss +3, hit +4, ...). */
int Character::death_cry() const
{
    Character co = *this;
    int sprite = co->sprite;

    if (sprite >= 2000) {
        switch ((sprite - 2000) / 1024) {
        case 10:
            return 17; // Grolm
        case 16:
            return 18; // Gargoyle
        }
    }
    return co->sound + 2;
}

struct npc_class {
    const char *name;
};

struct npc_class npc_class[] = {{""},                         // 0
                                {"Weak Thief"},               // 1
                                {"Thief"},                    // 2
                                {"Ghost"},                    // 3
                                {"Weak Skeleton"},            // 4
                                {"Strong Skeleton"},          // 5
                                {"Skeleton"},                 // 6
                                {"Outlaw"},                   // 7
                                {"Grolm Fighter"},            // 8
                                {"Grolm Warrior"},            // 9
                                {"Grolm Knight"},             // 10
                                {"Lizard Youngster"},         // 11
                                {"Lizard Youth"},             // 12
                                {"Lizard Worker"},            // 13
                                {"Lizard Fighter"},           // 14
                                {"Lizard Warrior"},           // 15
                                {"Lizard Mage"},              // 16
                                {"Ratling"},                  // 17
                                {"Ratling Fighter"},          // 18
                                {"Ratling Warrior"},          // 19
                                {"Ratling Knight"},           // 20
                                {"Ratling Baron"},            // 21
                                {"Ratling Count"},            // 22
                                {"Ratling Duke"},             // 23
                                {"Ratling Prince"},           // 24
                                {"Ratling King"},             // 25
                                {"Spellcaster"},              // 26
                                {"Knight"},                   // 27
                                {"Weak Golem"},               // 28
                                {"Captain Gargoyle"},         // 29
                                {"Undead"},                   // 30
                                {"Very Strong Ice Gargoyle"}, // 31
                                {"Strong Outlaw"},            // 32
                                {"Private Grolm"},            // 33
                                {"PFC Grolm"},                // 34
                                {"Lance Corp Grolm"},         // 35
                                {"Corporal Grolm"},           // 36
                                {"Sergeant Grolm"},           // 37
                                {"Staff Sergeant Grolm"},     // 38
                                {"Master Sergeant Grolm"},    // 39
                                {"First Sergeant Grolm"},     // 40
                                {"Sergeant Major Grolm"},     // 41
                                {"2nd Lieutenant Grolm"},     // 42
                                {"1st Lieutenant Grolm"},     // 43
                                {"Major Gargoyle"},           // 44
                                {"Lt. Colonel Gargoyle"},     // 45
                                {"Colonel Gargoyle"},         // 46
                                {"Brig. General Gargoyle"},   // 47
                                {"Major General Gargoyle"},   // 48
                                {"Lieutenant Gargoyle"},      // 49
                                {"Weak Spider"},              // 50
                                {"Spider"},                   // 51
                                {"Strong Spider"},            // 52
                                {"Very Strong Outlaw"},       // 53
                                {"Lizard Knight"},            // 54
                                {"Lizard Archmage"},          // 55
                                {"Undead Lord"},              // 56
                                {"Undead King"},              // 57
                                {"Very Weak Ice Gargoyle"},   // 58
                                {"Strong Golem"},             // 59
                                {"Strong Ghost"},             // 60
                                {"Shiva"},                    // 61
                                {"Flame"},                    // 62
                                {"Weak Ice Gargoyle"},        // 63
                                {"Ice Gargoyle"},             // 64
                                {"Strong Ice Gargoyle"},      // 65
                                {"Greenling"},                // 66
                                {"Greenling Fighter"},        // 67
                                {"Greenling Warrior"},        // 68
                                {"Greenling Knight"},         // 69
                                {"Greenling Baron"},          // 70
                                {"Greenling Count"},          // 71
                                {"Greenling Duke"},           // 72
                                {"Greenling Prince"},         // 73
                                {"Greenling King"},           // 74
                                {"Strong Thief"},             // 75
                                {"Major Grolm"}};             // 76

int Character::killed_class(int val) const
{
    Character cn = *this;
    int bit, tmp;

    if (val < 32) {
        bit = 1 << (val);
        tmp = cn->data[CHD_KILLFLAGS1ST] & bit;
        cn->data[CHD_KILLFLAGS1ST] |= bit;
        return tmp;
    } else if (val < 64) {
        bit = 1 << (val - 32);
        tmp = cn->data[CHD_KILLFLAGS1ST + 1] & bit;
        cn->data[CHD_KILLFLAGS1ST + 1] |= bit;
        return tmp;
    } else if (val < 96) {
        bit = 1 << (val - 64);
        tmp = cn->data[CHD_KILLFLAGS1ST + 2] & bit;
        cn->data[CHD_KILLFLAGS1ST + 2] |= bit;
        return tmp;
    } else {
        bit = 1 << (val - 96);
        tmp = cn->data[CHD_KILLFLAGS1ST + 3] & bit;
        cn->data[CHD_KILLFLAGS1ST + 3] |= bit;
        return tmp;
    }
}

static const char *get_class_name(int nr)
{
    /* CS, 991128: Check for out-of-bounds on class number */
    if (nr < 0) {
        xlog("error: get_class_name(%d)", nr);
        return "err... nothing";
    } else if (nr >= (int)ARRAYSIZE(npc_class)) {
        xlog("error: get_class_name(%d)", nr);
        return "umm... whatzit";
    }
    return npc_class[nr].name;
}

/* a god's slap: -5000 hit points, endurance and mana (each only above
   10000), told to the target, the bystanders and the god (by; none for
   the punishment of a faked "Name: \"" line) */
void Character::slap(Character by) const
{
    Character co = *this;
    Character cn = by;

    if (co->a_hp > 10000) {
        co->a_hp -= 5000;
    }
    if (co->a_end > 10000) {
        co->a_end -= 5000;
    }
    if (co->a_mana > 10000) {
        co->a_mana -= 5000;
    }

    if (cn) {
        cn.log(1, "Slapped %s.\n", co->reference);
    }
    co.log(0, "A god reaches down and slaps you in the face.\n");
    game().map.area_log(cn, co, co->x, co->y, 1, "A god reaches down and slaps %s in the face.\n", co->reference);
    chlog(cn.nr(), "IMP: slapped %s (%d)", co->name, co.nr());
}

void Character::die(Character cn) const
{
    Character co = *this;
    int n, in, m, tmp, wimp, cc = 0, fn, r1, r2;
    unsigned long long mf;

    co.notify(NT_DIED, cn.nr(), 0, 0, 0);

    if (cn) {
        chlog(cn.nr(), "Killed %s (%d)", co->name, co.nr());
    } else {
        chlog(co.nr(), "Died");
    }

    mf = Tile(co->x + co->y * MAPX)->flags;
    if (cn) {
        mf &= Tile(cn->x + cn->y * MAPX)->flags;
    }

    {
        int cry = co.death_cry();
        game().map.area_sound(co, Character(), co->x, co->y, cry);
        co.play_sound(cry, -150, 0);
    }

    // cleanup for ghost companions
    if (co->temp == CT_COMPANION) {
        cc = co->data[CHD_MASTER];
        if (Character(cc).sane() && (Character(cc)->data[CHD_COMPANION] == co.nr())) {
            Character(cc)->data[CHD_COMPANION] = 0;
        }
        co->data[CHD_MASTER] = 0;
    }

    // a player killed someone or something.
    if (cn && cn != co && (cn->flags & (CF_PLAYER)) && !(mf & MF_ARENA)) {
        cn->alignment -= co->alignment / 50;
        if (cn->alignment > 7500) {
            cn->alignment = 7500;
        }
        if (cn->alignment < -7500) {
            cn->alignment = -7500;
        }

        // becoming purple
        if (co->temp == CT_PRIEST) // add all other priests of the purple one here...
        {
            if (cn->kindred & KIN_PURPLE) {
                cn.log(1, "Ahh, that felt good!\n");
            } else {
                cn->data[CHD_PURPLEASKED] = globals()->ticker;
                cn.log(0, "So, you want to be a player killer, right?\n");
                cn.log(0, "To join the purple one and be a killer, type #purple now.\n");
                fx_add_effect(FX_GOODMAGIC, 0, cn->x, cn->y, 0);
            }
        }

        if (!(co->flags & (CF_PLAYER)) && co->alignment == 10000) // shopkeepers & questgivers
        {
            cn.log(0, "You feel a god look into your soul. He seems to be angry.\n");

            cn->data[CHD_SHOPKILLS]++;
            if (cn->data[CHD_SHOPKILLS] < 50) {
                tmp = -cn->data[CHD_SHOPKILLS] * 100;
            } else {
                tmp = -5000;
            }
            cn->luck += tmp;
            chlog(cn.nr(), "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, cn->luck, co->name, co.nr(),
                  co->temp);
        }

        // update statistics
        r1 = cn.rank();
        r2 = co.rank();

        if (abs(r1 - r2) < 3) // aprox. own rank
        {
            cn->data[CHD_KILLS_AT]++; // overall counter
            if (co->data[CHD_GROUP] == 27) {
                cn->data[CHD_BSKILLS_AT]++; // black stronghold counter
            }
        } else if (r2 > r1) // above own rank
        {
            cn->data[CHD_KILLS_ABOVE]++;
            if (co->data[CHD_GROUP] == 27) {
                cn->data[CHD_BSKILLS_ABOVE]++;
            }
        } else // below own rank
        {
            cn->data[CHD_KILLS_BELOW]++;
            if (co->data[CHD_GROUP] == 27) {
                cn->data[CHD_BSKILLS_BELOW]++;
            }
        }

        if (co->flags & (CF_PLAYER)) {
            cn->data[CHD_PLAYERKILLS]++;
        } else {
            if (co->monster_class && !cn.killed_class(co->monster_class)) {
                cn.log(0, "You just killed your first %s. Good job.\n", get_class_name(co->monster_class));
                cn.give_exp(co.score() * 25, 0, -1);
            }
        }
    }

    // a follower (garg, ghost comp or whatever) killed someone or something.
    if (cn && cn != co && !(cn->flags & (CF_PLAYER)) && (cc = cn->data[CHD_MASTER]) != 0 &&
        (Character(cc)->flags & (CF_PLAYER))) {
        if (!(co->flags & (CF_PLAYER)) && co->alignment == 10000) {
            Character(cc).log(
                    0, "A goddess is about to turn your follower into a frog, but notices that you are responsible. "
                       "You feel her do something to you. Nothing good, that's for sure.\n");

            Character(cc)->data[CHD_SHOPKILLS]++;
            if (Character(cc)->data[CHD_SHOPKILLS] < 50) {
                tmp = -Character(cc)->data[CHD_SHOPKILLS] * 100;
            } else {
                tmp = -5000;
            }
            Character(cc)->luck += tmp;
            chlog(cc, "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, cn->luck, co->name, co.nr(), co->temp);
        }
        game().map.area_notify(Character(cc), co, Character(cc)->x, Character(cc)->y, NT_SEEHIT, cc, co.nr(), 0, 0);
    }

    if (co->flags & (CF_PLAYER)) {
        if (co->luck < 0) {
            co->luck = min(0, co->luck + 10);
        }

        // set killed by message (buggy!)
        co->data[CHD_DEATHS]++;
        if (cn) {
            if (cn->flags & (CF_PLAYER)) {
                co->data[CHD_KILLEDBY] = cn.nr() | 0x10000;
            } else {
                co->data[CHD_KILLEDBY] = cn->temp;
            }
        } else {
            co->data[CHD_KILLEDBY] = 0;
        }
        co->data[CHD_DEATHDATE] = globals()->mdday + globals()->mdyear * 300;
        co->data[CHD_DEATHAREA] = co->x + co->y * MAPX;
    }

    co.forget_as_enemy();

    if (co->flags & (CF_PLAYER)) {
        globals()->players_died++;
    } else {
        globals()->npcs_died++;
    }

    // remember template if we're to respawn this char
    if (co->flags & CF_RESPAWN) {
    }

    // really kill co:

    // check for Guardian Angel
    for (n = wimp = 0; n < MAXSPELL; n++) {
        if ((in = co->spell[n]) != 0) {
            chlog(co.nr(), "spell active: %s, power of %d", Item(in)->name, Item(in)->power);
            if (Item(in)->temp == SK_WIMPY) {
                wimp = Item(in)->power / 2;
            }
        }
    }

    if (mf & MF_ARENA) {
        wimp = 205;
    }

    // drop all items and money in original place (hehehe...)
    if (co->flags & (CF_PLAYER)) {
        // a god in build mode leaves it first: his build inventory holds markers and
        // templates, not items (the code below would take them for item numbers)
        co.leave_build_mode();

        // money in the hand joins the purse first (the item code below would take it for an item number)
        if (co->citem & 0x80000000) {
            co->gold += co->citem & 0x7fffffff;
            co->citem = 0;
        }

        // player death: clone char to resurrect him
        for (cc = 1; cc < MAXCHARS; cc++) {
            if (Character(cc)->used == USE_EMPTY) {
                break;
            }
        }
        if (cc == MAXCHARS) {
            chlog(co.nr(), "could not be cloned, all char slots full!");
            return; // BAD kludge! But what can we do?
        }

        Character(cc).rec() = co.rec();

        if (co->gold && wimp < RANDOM(100)) {
            co->gold = 0;
        } else {
            Character(cc)->gold = 0;
        }

        for (n = 0; n < MAXINV; n++) {
            if (!(in = co->item[n])) {
                continue;
            }
            if (!Item(in).may_give()) {
                Item(in)->used = USE_EMPTY;
                co->item[n] = 0;
                Character(cc)->item[n] = 0;
                continue;
            }
            if (wimp <= RANDOM(100)) {
                co->item[n] = 0;
                Item(in)->carried = cc;
                chlog(co.nr(), "Dropped %s (t=%d) in Grave", Item(in)->name, Item(in)->temp);
            } else {
                Character(cc)->item[n] = 0;
            }
        }

        if ((in = co->citem) != 0) {
            if (!Item(in).may_give()) {
                Item(in)->used = USE_EMPTY;
                co->citem = 0;
                Character(cc)->citem = 0;
            } else {
                if (wimp <= RANDOM(100)) {
                    co->citem = 0;
                    Item(in)->carried = cc;
                    chlog(co.nr(), "Dropped %s (t=%d) in Grave", Item(in)->name, Item(in)->temp);
                } else {
                    Character(cc)->citem = 0;
                }
            }
        }

        for (n = 0; n < MAXWORN; n++) {
            if (!(in = co->worn[n])) {
                continue;
            }
            if (!Item(in).may_give()) {
                Item(in)->used = USE_EMPTY;
                co->worn[n] = 0;
                Character(cc)->worn[n] = 0;
                continue;
            }
            if (wimp <= RANDOM(100)) {
                co->worn[n] = 0;
                Item(in)->carried = cc;
                chlog(co.nr(), "Dropped %s (t=%d) in Grave", Item(in)->name, Item(in)->temp);
            } else {
                Character(cc)->worn[n] = 0;
            }
        }

        for (n = 0; n < MAXSPELL; n++) {
            if (!(in = co->spell[n])) {
                continue;
            }
            co->spell[n] = Character(cc)->spell[n] = 0;
            Item(in)->used = USE_EMPTY; // destroy spells all the time
        }

        // move evidence (body) away
        if (co->x == co->temple_x && co->y == co->temple_y) {
            co.transfer_to(co->temple_x + 4, co->temple_y + 4);
        } else {
            co.transfer_to(co->temple_x, co->temple_y);
        }

        co->a_hp = 10000; // come alive! (10hp)
        co->status = 0;

        co->attack_cn = 0;
        co->skill_nr = 0;
        co->goto_x = 0;
        co->use_nr = 0;
        co->misc_action = 0;
        co->stunned = 0;
        co->retry = 0;
        co->current_enemy = 0;
        for (m = 0; m < 4; m++) {
            co->enemy[m] = 0;
        }
        co.reset_status();

        if (!(co->flags & CF_GOD) && !wimp) {
            tmp = co->hp[0] / 10;
            if (co->hp[0] - tmp < 50) {
                tmp = co->hp[0] - 50;
            }
            if (tmp > 0) {
                co.log(0, "You lost %d hitpoints permanently.\n", tmp);
                chlog(co.nr(), "Lost %d permanent hitpoints.", tmp);
                while (tmp) {
                    co.lower_hp();
                    tmp--;
                }
            } else {
                co.log(0, "You would have lost permanent hitpoints, but you're already at the minimum.\n");
            }

            tmp = co->mana[0] / 10;
            if (co->mana[0] - tmp < 50) {
                tmp = co->mana[0] - 50;
            }
            if (tmp > 0) {
                co.log(0, "You lost %d mana permanently.\n", tmp);
                chlog(co.nr(), "Lost %d permanent mana.", tmp);
                while (tmp) {
                    co.lower_mana();
                    tmp--;
                }
            } else {
                co.log(0, "You would have lost permanent mana, but you're already at the minimum.\n");
            }

        } else if (wimp && !(mf & MF_ARENA)) {
            co.log(1, "Sometimes a Guardian Angel is really helpful...\n");
        }

        co.update();

        Character(cc).reset_status();
        chlog(cc, "new player body");
        Character(cc)->player = 0;
        Character(cc)->flags = CF_BODY;
        Character(cc)->a_hp = 0;
        Character(cc)->data[CHD_CORPSEOWNER] = co.nr();
        Character(cc)->data[CHD_BODY_PLAYER] = 1;
        Character(cc)->data[CHD_BODY_AGE] = 0;

        Character(cc)->attack_cn = 0;
        Character(cc)->skill_nr = 0;
        Character(cc)->goto_x = 0;
        Character(cc)->use_nr = 0;
        Character(cc)->misc_action = 0;
        Character(cc)->stunned = 0;
        Character(cc)->retry = 0;
        Character(cc)->current_enemy = 0;
        for (m = 0; m < 4; m++) {
            Character(cc)->enemy[m] = 0;
        }
        Character(cc).update();
        co = Character(cc);
        game().map.place(co);
    } else if (!(co->flags & CF_LABKEEPER)) {
        // NPC death
        co.reset_status();
        if (co->flags & CF_USURP) {
            int nr, c2;

            c2 = co->data[CHD_USURP];

            if (Character(c2).sane()) {
                nr = co->player;

                Character(c2)->player = nr;
                game().net.connection(nr).usnr = c2;
                Character(c2)->flags &= ~(CF_CCP);

            } else {
                game().login.leave(co->player);
            }
        }
        chlog(co.nr(), "new npc body");
        if (co->flags & CF_RESPAWN) {
            co->flags = CF_BODY | CF_RESPAWN;
        } else {
            co->flags = CF_BODY;
        }
        co->a_hp = 0;
#ifdef KILLERONLY
        if ((cc = cn->data[CHD_MASTER]) != 0 && (Character(cc)->flags & (CF_PLAYER))) {
            co->data[CHD_CORPSEOWNER] = cc;
        } else if (cn->flags & (CF_PLAYER)) {
            co->data[CHD_CORPSEOWNER] = cn.nr();
        } else {
            co->data[CHD_CORPSEOWNER] = 0;
        }
#else
        co->data[CHD_CORPSEOWNER] = 0;
#endif
        co->data[CHD_BODY_PLAYER] = 0;
        co->data[CHD_BODY_AGE] = 0;

        co->attack_cn = 0;
        co->skill_nr = 0;
        co->goto_x = 0;
        co->use_nr = 0;
        co->misc_action = 0;
        co->stunned = 0;
        co->retry = 0;
        co->current_enemy = 0;
        for (m = 0; m < 4; m++) {
            co->enemy[m] = 0;
        }

        for (n = 0; n < MAXSPELL; n++) {
            if (!(in = co->spell[n])) {
                continue;
            }
            co->spell[n] = 0;
            Item(in)->used = USE_EMPTY; // destroy spells all the time
        }
        // if killer is a player, check for special items in grave
        if (Character(cn.nr()).sane() && Character(cn.nr()).is_player()) {
            cn.sense_corpse(co, "You notice %s tumble into the grave of your victim.\n");
        }
        co.update();
    } else // CF_LABKEEPER
    {
        int z;

        game().map.remove(co);

        co.destroy_items();
        co->citem = 0;
        co->gold = 0;
        for (z = 0; z < MAXINV; z++) {
            co->item[z] = 0;
        }
        for (z = 0; z < MAXWORN; z++) {
            co->worn[z] = 0;
        }

        co->used = USE_EMPTY;
        cn.use_labtransfer2(co);

        return;
    }
    // show death and tomb animations and schedule respawn
    fn = fx_add_effect(FX_DEATHMIST, 0, co->x, co->y, co.nr());
    Effect(fn)->data[FXD_KILLER] = cn.nr();
}

bool Character::can_flee() const
{
    Character cn = *this;
    int per = 0, co, ste, m, chance;

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0 && Character(co)->current_enemy != cn.nr()) {
            cn->enemy[m] = 0;
        }
    }

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0 && Character(co)->attack_cn != cn.nr()) {
            cn->enemy[m] = 0;
        }
    }

    if (!cn->enemy[0] && !cn->enemy[1] && !cn->enemy[2] && !cn->enemy[3]) {
        return 1;
    }

    if (cn->escape_timer) {
        return 0;
    }

    for (m = 0; m < 4; m++) {
        if ((co = cn->enemy[m]) != 0) {
            per += Character(co)->skill[SK_PERCEPT][5];
        }
    }

    ste = cn->skill[SK_STEALTH][5];

    chance = ste * 15 / per;
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 18) {
        chance = 18;
    }

    if (RANDOM(20) <= chance) {
        cn.log(1, "You manage to escape!\n");
        for (m = 0; m < 4; m++) {
            cn->enemy[m] = 0;
        }
        cn.forget_as_enemy();
        return 1;
    }

    cn->escape_timer = TICKS;
    cn.log(0, "You cannot escape!\n");

    return 0;
}

static void add_enemy(Character cn, Character co)
{
    if (cn->enemy[0] != co.nr() && cn->enemy[1] != co.nr() && cn->enemy[2] != co.nr() && cn->enemy[3] != co.nr()) {
        if (!cn->enemy[0]) {
            cn->enemy[0] = co.nr();
        } else if (!cn->enemy[1]) {
            cn->enemy[1] = co.nr();
        } else if (!cn->enemy[2]) {
            cn->enemy[2] = co.nr();
        } else if (!cn->enemy[3]) {
            cn->enemy[3] = co.nr();
        }
    }
}

int Character::fight_skill() const
{
    Character cn = *this;
    int in;

    in = cn->worn[WN_RHAND];
    if (!in) {
        return max(cn->skill[SK_KARATE][5], cn->skill[SK_HAND][5]);
    }

    if (Item(in)->flags & IF_WP_SWORD) {
        return cn->skill[SK_SWORD][5];
    }
    if (Item(in)->flags & IF_WP_DAGGER) {
        return cn->skill[SK_DAGGER][5];
    }
    if (Item(in)->flags & IF_WP_AXE) {
        return cn->skill[SK_AXE][5];
    }
    if (Item(in)->flags & IF_WP_STAFF) {
        return cn->skill[SK_STAFF][5];
    }
    if (Item(in)->flags & IF_WP_TWOHAND) {
        return cn->skill[SK_TWOHAND][5];
    }

    return max(cn->skill[SK_KARATE][5], cn->skill[SK_HAND][5]);
}

void Character::give_exp(int p, int gflag, int rank) const
{
    Character cn = *this;
    int n, c, co, s, master;

    if (p < 0) {
        xlog("PANIC: do_give_exp got negative amount");
        return;
    }

    if (gflag) {
        if (cn->flags & (CF_PLAYER)) {
            for (n = 1, c = 1; n < 10; n++) {
                if ((co = cn->data[n]) != 0 && Character(co).has_in_group(cn) && cn.sees(Character(co))) {
                    c++;
                }
            }

            for (n = 1, s = 0; n < 10; n++) {
                if ((co = cn->data[n]) != 0 && Character(co).has_in_group(cn) && cn.sees(Character(co))) {
                    Character(co).give_exp(p / c, 0, rank);
                    s += p / c;
                }
            }
            cn.give_exp(p - s, 0, rank);
        } else // we're an NPC
        {
            if ((co = cn->data[CHD_MASTER]) != 0) // we are the follower of someone
            {
                cn.give_exp(p, 0, rank);
                if ((master = cn->data[CHD_MASTER]) > 0 && master < MAXCHARS &&
                    Character(master)->points_tot > cn->points_tot) {
                    cn->data[NPD_EXP] += Character(master).scale_exp(rank, p);
                } else {
                    cn->data[NPD_EXP] += cn.scale_exp(rank, p);
                }
            }
        }
    } else {
        if (rank >= 0 && rank <= 24) {
            if ((master = cn->data[CHD_MASTER]) > 0 && master < MAXCHARS &&
                Character(master)->points_tot > cn->points_tot) {
                p = Character(master).scale_exp(rank, p);
            } else {
                p = cn.scale_exp(rank, p);
            }
        }
        if (p) {
            cn->points += p;
            cn->points_tot += p;
            cn.log(1, "You get %d experience points.\n", p);

            cn.log(1, "Experience until next rank: %d\n", Ranks::to_next(cn->points_tot));
            cn.notify(NT_GOTEXP, p, 0, 0, 0);
            chlog(cn.nr(), "Gets %d EXP", p);
            cn.update();
            cn.check_new_level();
        }
    }
}

// right now we know only four types: 0=normal, 1=blast, 2=holy water/staff of kill undead, 3=gethit
// returns actual damage done
int Character::hurt(Character cn, int dam, int type) const
{
    Character co = *this;
    int tmp = 0, n, in, rank = 0, noexp = 0;
    unsigned long long mf;

    mf = Tile(co->x + co->y * MAPX)->flags;
    if (cn) {
        mf |= Tile(cn->x + cn->y * MAPX)->flags;
    }

    if (co->flags & CF_BODY) {
        return 0;
    }

    if (co->flags & (CF_PLAYER)) {
        co.damage_armor(dam);
    }

    if (!(cn->flags & CF_PLAYER) && cn->data[CHD_MASTER] == co.nr()) {
        noexp = 1;
    }

    // no exp for killing players
    if (co->flags & CF_PLAYER) {
        noexp = 1;
    }

    // no exp for killing ghosts
    if (co->temp == CT_COMPANION && !(co->flags & CF_THRALL)) {
        noexp = 1;
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in = co->spell[n]) != 0) {
            if (Item(in)->temp == SK_MSHIELD) {
                tmp = Item(in)->active / 1024 + 1;

                tmp = (dam + tmp - co->armor) * 5;

                if (tmp > 0) {
                    if ((unsigned int)tmp >= Item(in)->active) {
                        co->spell[n] = 0;
                        Item(in)->used = 0;
                        co.update();
                    } else {
                        Item(in)->active -= tmp;
                        Item(in)->armor[1] = Item(in)->active / 1024 + 1;
                        Item(in)->power = Item(in)->active / 256;
                        co.update();
                    }
                }
            }
        }
    }

    if (type == 0) {
        dam -= co->armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 250;
        }
    } else if (type == 3) {
        dam *= 1000;
    } else {
        dam -= co->armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 750;
        }
    }

    if (co->flags & CF_IMMORTAL) {
        dam = 0;
    }

    if (type != 3) {
        game().map.area_notify(cn, co, cn->x, cn->y, NT_SEEHIT, cn.nr(), co.nr(), 0, 0);
        co.notify(NT_GOTHIT, cn.nr(), dam / 1000, 0, 0);
        cn.notify(NT_DIDHIT, co.nr(), dam / 1000, 0, 0);
    }

    if (dam < 1) {
        return 0;
    }

    // give some EXPs to the attacker for a succesful blow:

    if (type != 2 && type != 3 && !noexp) {
        tmp = dam / 4000;
        if (tmp > 0 && cn) {
            tmp = cn.scale_exp(co, tmp);
            if (tmp > 0) {
                cn->points += tmp;
                cn->points_tot += tmp;
                cn.check_new_level();
            }
        }
    }

    if (type != 1) {
        if (dam < 10000) {
            Tile(co->x + co->y * MAPX)->flags |= MF_GFX_INJURED;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else if (dam < 30000) {
            Tile(co->x + co->y * MAPX)->flags |= MF_GFX_INJURED | MF_GFX_INJURED1;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else if (dam < 50000) {
            Tile(co->x + co->y * MAPX)->flags |= MF_GFX_INJURED | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        } else {
            Tile(co->x + co->y * MAPX)->flags |= MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, co->x, co->y, 0);
        }
    }

    if (co->a_hp - dam < 500 && co->luck >= 100 && !(mf & MF_ARENA) && RANDOM(10000) < 5000 + co->luck) {
        co->a_hp = co->hp[5] * 500;
        co->luck /= 2;
        co.log(0, "A god reached down and saved you from the killing blow. You must have done the gods a favor "
                  "sometime in the past!\n");
        game().map.area_log(co, Character(), co->x, co->y, 0,
                            "A god reached down and saved %s from the killing blow.\n", co->reference);
        fx_add_effect(FX_GOODMAGIC, 0, co->x, co->y, 0);
        co.transfer_to(co->temple_x, co->temple_y);
        fx_add_effect(FX_GOODMAGIC, 0, co->x, co->y, 0);

        chlog(co.nr(), "Saved by the Gods (new luck=%d)", co->luck);
        co->data[CHD_SAVED]++;

        cn.notify(NT_DIDKILL, co.nr(), 0, 0, 0);
        game().map.area_notify(cn, co, cn->x, cn->y, NT_SEEKILL, cn.nr(), co.nr(), 0, 0);

    } else {
        co->a_hp -= dam;
    }

    if (co->a_hp < 8000 && co->a_hp >= 500) {
        co.log(0, "You're almost dead... Give running a try!\n");
    }

    if (co->a_hp < 500) {
        game().map.area_log(cn, co, cn->x, cn->y, 0, "%s is dead!\n", co->reference);
        cn.log(0, "You killed %s.\n", co->reference);
        if (cn->flags & CF_INVISIBLE) {
            co.log(0, "Oh dear, that blow was fatal. Somebody killed you...\n");
        } else {
            co.log(0, "Oh dear, that blow was fatal. %s killed you...\n", cn->name);
        }
        cn.notify(NT_DIDKILL, co.nr(), 0, 0, 0);
        game().map.area_notify(cn, co, cn->x, cn->y, NT_SEEKILL, cn.nr(), co.nr(), 0, 0);

        if (type != 2 && cn && !(mf & MF_ARENA) && !noexp) {
            tmp = co.score();
            rank = co.rank();

            if (!co->skill[SK_MEDIT][0]) {
                for (n = 0; n < MAXSPELL; n++) {
                    if ((in = co->spell[n])) {
                        if (Item(in)->temp == SK_PROTECT || Item(in)->temp == SK_ENHANCE ||
                            Item(in)->temp == SK_BLESS) {
                            tmp += tmp / 5;
                        }
                    }
                }
            }
        }
        co.die(cn);

        if (type != 2 && cn && cn != co && !(mf & MF_ARENA) && !noexp) {
            cn.give_exp(tmp, 1, rank);
        }

        cn->cerrno = ERR_SUCCESS;
    } else {
        if (type == 0 && co->gethit_dam > 0) {
            cn.hurt(co, RANDOM(co->gethit_dam) + 1, 3);
        }
    }

    return dam / 1000;
}

void Character::attack(Character co, int surround) const
{
    Character cn = *this;
    int hit, dam = 0, die, m, odam = 0;
    int chance, s1, s2, bonus = 0, diff;

    if (!cn.may_attack(co, 1)) {
        chlog(cn.nr(), "Prevented from attacking %s (%d)", co->name, co.nr());
        cn->attack_cn = 0;
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (co->flags & CF_STONED) {
        cn->attack_cn = 0;
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->current_enemy != co.nr()) {
        cn->current_enemy = co.nr(); // reset current_enemy whenever char does something different !!!

        chlog(cn.nr(), "Attacks %s (%d)", co->name, co.nr());
    }

    add_enemy(co, cn);

    s1 = cn.fight_skill();
    s2 = co.fight_skill();

    if (globals()->flags & GF_MAYHEM) {
        if (!(cn->flags & CF_PLAYER)) {
            s1 += 10;
        }
        if (!(co->flags & CF_PLAYER)) {
            s2 += 10;
        }
    }

    if (cn->flags & (CF_PLAYER)) {
        if (cn->luck < 0) {
            s1 += cn->luck / 250 - 1;
        }
    }

    if (co->flags & (CF_PLAYER)) {
        if (co->luck < 0) {
            s2 += co->luck / 250 - 1;
        }
    }

    if (!co.is_facing(cn)) {
        s2 -= 10;
    }
    if (co.is_back(cn)) {
        s2 -= 10;
    }

    if (co->stunned || !co->attack_cn) {
        s2 -= 10;
    }

    diff = s1 - s2;

    if (diff < -40) {
        chance = 1;
        bonus = -16;
    } else if (diff < -36) {
        chance = 2;
        bonus = -8;
    } else if (diff < -32) {
        chance = 3;
        bonus = -4;
    } else if (diff < -28) {
        chance = 4;
        bonus = -2;
    } else if (diff < -24) {
        chance = 5;
        bonus = -1;
    } else if (diff < -20) {
        chance = 6;
    } else if (diff < -16) {
        chance = 7;
    } else if (diff < -12) {
        chance = 8;
    } else if (diff < -8) {
        chance = 9;
    } else if (diff < -4) {
        chance = 10;
    } else if (diff < 0) {
        chance = 11;
    } else if (diff == 0) {
        chance = 12;
    } else if (diff < 4) {
        chance = 13;
    } else if (diff < 8) {
        chance = 14;
    } else if (diff < 12) {
        chance = 15;
    } else if (diff < 16) {
        chance = 16;
        bonus = 1;
    } else if (diff < 20) {
        chance = 17;
        bonus = 2;
    } else if (diff < 24) {
        chance = 18;
        bonus = 3;
    } else if (diff < 28) {
        chance = 19;
        bonus = 4;
    } else if (diff < 32) {
        chance = 19;
        bonus = 5;
    } else if (diff < 36) {
        chance = 19;
        bonus = 10;
    } else if (diff < 40) {
        chance = 19;
        bonus = 15;
    } else {
        chance = 19;
        bonus = 20;
    }

    /* chance=get_fight_skill(cn)*12/get_fight_skill(co);

	   if (chance<1) chance=1;
	   if (chance>19) chance=19; */

    die = RANDOM(20) + 1;
    if (die <= chance) {
        hit = 1;
    } else {
        hit = 0;
    }

    if (hit) {
        dam = cn->weapon + RANDOM(6) + 1;
        if (cn->attrib[AT_STREN][5] > 3) {
            dam += RANDOM(cn->attrib[AT_STREN][5] / 2);
        }
        if (die == 2) {
            dam += RANDOM(6) + 1;
        }
        if (die == 1) {
            dam += RANDOM(6) + RANDOM(6) + 2;
        }
        odam = dam;
        dam += bonus;

        if (cn->flags & (CF_PLAYER)) {
            cn.damage_weapon(dam);
        }

        dam = co.hurt(cn, dam, 0);

        if (dam < 1) {
            game().map.area_sound(co, Character(), co->x, co->y, cn->sound + 3);
            co.play_sound(cn->sound + 3, -150, 0);
        } else {
            game().map.area_sound(co, Character(), co->x, co->y, cn->sound + 4);
            co.play_sound(cn->sound + 4, -150, 0);
        }
        if (surround && cn->skill[SK_SURROUND][0]) {
            m = cn->x + cn->y * MAPX;
            if ((co = Character((int)Tile(m + 1)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][5] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m - 1)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][5] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m + MAPX)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][5] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
            if ((co = Character((int)Tile(m - MAPX)->ch)) && co->attack_cn == cn.nr()) {
                if (cn->skill[SK_SURROUND][5] + RANDOM(20) > co.fight_skill()) {
                    co.hurt(cn, odam - odam / 4, 0);
                }
            }
        }
    } else {
        game().map.area_sound(co, Character(), co->x, co->y, cn->sound + 5);
        co.play_sound(cn->sound + 5, -150, 0);

        game().map.area_notify(cn, co, cn->x, cn->y, NT_SEEMISS, cn.nr(), co.nr(), 0, 0);
        co.notify(NT_GOTMISS, cn.nr(), 0, 0, 0);
        cn.notify(NT_DIDMISS, co.nr(), 0, 0, 0);
    }
}

/* Check if cn may attack co. if (msg), tell cn if not. */
bool Character::may_attack(Character co, bool msg) const
{
    Character cn = *this;
    int m1, m2;

    if (!Character(cn.nr()).sane() || !Character(co.nr()).sane()) {
        return 1;
    }

    // unsafe gods may attack anyone
    if (cn->flags & CF_GOD && !(cn->flags & CF_SAFE)) {
        return 1;
    }

    // unsafe gods may be attacked by anyone!
    if (co->flags & CF_GOD && !(co->flags & CF_SAFE)) {
        return 1;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (Character(cn.nr()).is_companion() && cn->data[NPD_DIEAT] == 0) {
        cn = Character(cn->data[CHD_MASTER]);
        if (!Character(cn.nr()).sane()) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // NPCs may attack anyone, anywhere
    if (!Character(cn.nr()).is_player()) {
        return 1;
    }

    // Check for NOFIGHT
    m1 = XY2M(cn->x, cn->y);
    m2 = XY2M(co->x, co->y);
    if ((Tile(m1)->flags | Tile(m2)->flags) & MF_NOFIGHT) {
        if (msg) {
            cn.log(0, "You can't attack anyone here!\n");
        }
        return 0;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (Character(co.nr()).is_companion() && co->data[NPD_DIEAT] == 0) {
        co = Character(co->data[CHD_MASTER]);
        if (!Character(co.nr()).sane()) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // Check for plr-npc (OK)
    if (!Character(cn.nr()).is_player() || !Character(co.nr()).is_player()) {
        return 1;
    }

    // Both are players. Check for Arena (OK)
    if (Tile(m1)->flags & Tile(m2)->flags & MF_ARENA) {
        return 1;
    }

    // Check if aggressor is purple
    if (!Character(cn.nr()).is_purple()) {
        if (msg) {
            cn.log(0, "You can't attack other players! You're not a follower of the Purple One.\n");
        }
        return 0;
    }

    // Check if victim is purple
    if (!Character(co.nr()).is_purple()) {
        if (msg) {
            cn.log(0, "You can't attack %s! %s's not a follower of the Purple One.\n", co->name,
                   Character(co.nr()).is_female() ? "She" : "He");
        }
        return 0;
    }

    // See if the ranks match:
    /*if (Character(cn).rank()<9 && Character(co).rank()>=9) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. %s is an officer, but you are not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (Character(cn).rank()>=9 && Character(co).rank()<9) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. You are an officer, but %s is not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (Character(cn).rank()<20 && Character(co).rank()>=20) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. %s is of noble birth, but you are not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (Character(cn).rank()>=20 && Character(co).rank()<20) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. You are of noble birth, but %s is not.\n", Character(co)->name, (Character(co)->kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (Character(cn).rank()<9 && abs(Character(cn).rank()-Character(co).rank())>3) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. The rank difference is too large.\n", Character(co)->name);
	        return 0;
	   }
	   if (Character(cn).rank()<20 && abs(Character(cn).rank()-Character(co).rank())>5) {
	        if (msg) Character(cn).log(0, "You're not allowed to attack %s. The rank difference is too large.\n", Character(co)->name);
	        return 0;
	   }*/

    if (abs(cn.rank() - co.rank()) > 3) {
        if (msg) {
            cn.log(0, "You're not allowed to attack %s. The rank difference is too large.\n", co->name);
        }
        return 0;
    }

    return 1;
}

void Character::check_new_level() const
{
    Character cn = *this;
    int hp = 0, end = 0, mana = 0, diff, rank, temp, n;

    if (!Character(cn.nr()).is_player()) {
        return;
    }

    rank = cn.rank();

    if (cn->data[CHD_RANKBONUS] < rank) {
        if (cn->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR)) {
            hp = 15;
            end = 10;
            mana = 5;
        }
        if (cn->kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR | KIN_SEYAN_DU)) {
            hp = 10;
            end = 10;
            mana = 10;
        }
        if (cn->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) {
            hp = 5;
            end = 10;
            mana = 15;
        }
        if (hp == 0) {
            return;
        }

        diff = rank - cn->data[CHD_RANKBONUS];
        cn->data[CHD_RANKBONUS] = rank;

        if (diff == 1) {
            cn.log(0, "You rose a level! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                   hp * diff, end * diff, mana * diff);
        } else {
            cn.log(0, "You rose %d levels! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                   diff, hp * diff, end * diff, mana * diff);
        }
        /* CS, 991203: Announce the player's new rank */
        temp = (cn->kindred & KIN_PURPLE) ? CT_PRIEST : CT_LGUARD;
        // Find a character with appropriate template
        for (n = 1; n < MAXCHARS; n++) {
            if (Character(n)->used != USE_ACTIVE) {
                continue;
            }
            if (Character(n)->flags & CF_BODY) {
                continue;
            }
            if (Character(n)->temp == temp) {
                break;
            }
        }
        // Have him yell it out
        if (n < MAXCHARS) {
            char message[100];
            sprintf(message, "Hear ye, hear ye! %s has attained the rank of %s!", cn->name, rank_name[rank]);
            Character(n).shout(message);
        }

        cn->hp[1] = hp * rank;
        cn->end[1] = end * rank;
        cn->mana[1] = mana * rank;

        cn.update();
    }
}

/* CS, 000209: Remember PvP attacks */
void Character::remember_pvp(Character co) const
{
    Character cn = *this;
    int mf;
    mf = Tile(XY2M(cn->x, cn->y))->flags;
    if (mf & MF_ARENA) {
        return; // Arena attacks don't count
    }
    /* Substitute masters for companions, some sanity checks */
    if (!Character(cn.nr()).sane_used()) {
        return;
    }
    if (Character(cn.nr()).is_companion()) {
        cn = Character(cn->data[CHD_MASTER]);
    }
    if (!(Character(cn.nr()).sane() && Character(cn.nr()).is_player())) {
        return;
    }
    if (!Character(cn.nr()).is_purple()) {
        return;
    }

    if (!Character(co.nr()).sane_used()) {
        return;
    }
    if (Character(co.nr()).is_companion()) {
        co = Character(co->data[CHD_MASTER]);
    }
    if (!(Character(co.nr()).sane() && Character(co.nr()).is_player())) {
        return;
    }

    if (cn == co) {
        return;
    }

    cn->data[CHD_ATTACKTIME] = globals()->ticker;
    cn->data[CHD_ATTACKVICT] = co.nr();
}
