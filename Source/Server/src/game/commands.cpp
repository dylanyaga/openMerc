/*
 * The # commands (and / ...) players, staff and gods type: the table of
 * names, who may use each and its handler, the lookup, and the commands'
 * own code that nothing else uses (was do.cpp's do_command and the do_*
 * functions only it called). The lookup is the old one: the first entry
 * whose name the typed word abbreviates (prefix()) and whose rank fits
 * wins; an entry without a handler stops the search ("Unknown command"),
 * which keeps short forms like #eras from meaning #erase.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/depot.h"
#include "app/app.h"
#include "app/game.h"
#include "game/commands.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/do.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/npc/conversation.h"
#include "game/skills/skill_driver.h"

void Character::show_time() const
{
    Character cn = *this;
    int hour, minute, day, month, year;

    hour = globals()->mdtime / (60 * 60);
    minute = (globals()->mdtime / 60) % 60;
    day = globals()->mdday % 28 + 1;
    month = globals()->mdday / 28 + 1;
    year = globals()->mdyear;

    cn.log(1, "It's %d:%02d on the %d%s%s%s%s%s%s%s of the %d%s%s%s%s month of the year %d.\n", hour, minute, day,
           day == 1 ? "st" : "", day == 2 ? "nd" : "", day == 3 ? "rd" : "", day == 21 ? "st" : "",
           day == 22 ? "nd" : "", day == 23 ? "rd" : "", (day > 3 && day < 21) || day > 23 ? "th" : "", month,
           month == 1 ? "st" : "", month == 2 ? "nd" : "", month == 3 ? "rd" : "", month > 3 ? "th" : "", year);
}

static void scprintf(char *dst, const char *format, ...)
{
    va_list va;

    while (*dst) {
        dst++;
    }

    va_start(va, format);
    vsprintf(dst, format, va);
    va_end(va);
}

void Character::effectlist() const
{
    Character cn = *this;
    int n;
    char buf[256];

    for (n = 1; n < MAXEFFECT; n++) {
        if (!Effect(n)->used) {
            continue;
        }

        sprintf(buf, "%3d: ", n);

        switch (Effect(n)->type) {
        case 1:
            scprintf(buf, "REMINJ ");
            break;
        case 2:
            scprintf(buf, "RSPAWN (%d,%d t=%d)", Effect(n)->data[FXD_X], Effect(n)->data[FXD_Y],
                     Effect(n)->data[FXD_TEMPLATE]);
            break;
        case 3:
            scprintf(buf, "DTMIST ");
            break;
        case 4:
            scprintf(buf, "TSTONE ");
            break;
        case 5:
            scprintf(buf, "IMAGIC ");
            break;
        case 6:
            scprintf(buf, "GMAGIC ");
            break;
        case 7:
            scprintf(buf, "CMAGIC ");
            break;
        case 8:
            scprintf(buf, "RSMIST ");
            break;
        case 9:
            scprintf(buf, "MCREAT ");
            break;
        case 10:
            scprintf(buf, "RSOBJT ");
            break;
        case 11:
            scprintf(buf, "RQUEUE ");
            break;
        case 12:
            scprintf(buf, "TRMIST ");
            break;
        default:
            scprintf(buf, "?????? ");
            break;
        }
        scprintf(buf, "\n");
        cn.log(0, "%s", buf);
    }
}

namespace {

void do_allow(Character cn, Character co)
{
    cn->data[CHD_ALLOW] = co.nr();
    if (co) {
        cn.log(0, "%s is now allowed to access your grave.\n", co->name);
    } else {
        cn.log(0, "Nobody may now access your grave.\n");
    }
}

void do_balance(Character cn)
{
    int m, tmp;

    m = XY2M(cn->x, cn->y);
    if (!(Tile(m)->flags & MF_BANK)) {
        cn.log(0, "Sorry, balance works only in banks.\n");
        return;
    }
    cn.log(1, "Your balance is %dG %dS.\n", cn->data[CHD_BANK] / 100, cn->data[CHD_BANK] % 100);

    tmp = Depot(cn).rent();

    if (tmp) {
        cn.log(1, "The rent for your depot is %dG %dS per Astonian day or %dG %dS per Earth day.\n", tmp / 100,
               tmp % 100, (tmp * 18) / 100, (tmp * 18) % 100);
    }

    if (cn->depot_sold) {
        cn.log(1, "The bank sold %d items from your depot to cover the costs.\n", cn->depot_sold);
        cn->depot_sold = 0;
    }

    if (cn->depot_cost) {
        cn.log(1, "%dG %dS were deducted from your bank account as rent for your depot.\n", cn->depot_cost / 100,
               cn->depot_cost % 100);
        cn->depot_cost = 0;
    }
}

void do_become_purple(Character cn)
{
    if (globals()->ticker - cn->data[CHD_PURPLEASKED] < minutes(1) && !(cn->kindred & KIN_PURPLE)) {
        cn.log(0, " \n");
        cn.log(0, "You feel a god leave you. You feel alone. Scared. Unprotected.\n");
        cn.log(0, " \n");
        cn.log(0, "Another presence enters your mind. You feel hate. Lust. Rage. A Purple Cloud engulfs you.\n");
        cn.log(0, " \n");
        cn.log(0, "\"THE GOD OF THE PURPLE WELCOMES YOU, MORTAL! MAY YOU BE A GOOD SLAVE!\"\n");
        cn.log(0, " \n");
        cn.log(2, "Player killing flag set. May you enjoy the killing.\n");
        cn.log(0, " \n");
        cn->kindred |= KIN_PURPLE;
        cn->temple_x = 558;
        cn->temple_y = 542;

        cn.update();

        chlog(cn.nr(), "Converted to purple.");

        cn.show_effect(FX_EVILMAGIC);
    } else {
        cn.log(0, "Hmm. Nothing happened.\n");
    }
}

void do_become_skua(Character cn)
{
    int days;

    if (!(cn->kindred & KIN_PURPLE)) {
        cn.log(0, "Hmm. Nothing happened.\n");
        return;
    } else {
        days = (globals()->ticker - cn->data[CHD_ATTACKTIME]) / minutes(1) / 60 / 24;
        if (days < 30) {
            cn.log(0, "You have %u days of penance left.\n", 30 - days);
            return;
        }

        cn.log(0, " \n");
        cn.log(0, "You feel the presence of a god again. You feel protected.  Your desire to kill subsides.\n");
        cn.log(0, " \n");
        cn.log(0, "\"THE GOD SKUA WELCOMES YOU, MORTAL! YOUR BONDS OF SLAVERY ARE BROKEN!\"\n");
        cn.log(0, " \n");
        cn.log(2, "Player killing flag cleared.\n");
        cn.log(0, " \n");

        cn->kindred &= ~KIN_PURPLE;
        cn->data[CHD_ATTACKTIME] = 0;
        cn->data[CHD_ATTACKVICT] = 0;
        cn->temple_x = 512;
        cn->temple_y = 512;
        chlog(cn.nr(), "Converted to skua. (%u days elapsed)", days);
        cn.show_effect(FX_EVILMAGIC);
    }
}

void do_create_note(Character cn, char *text)
{
    int m, tmp = 132; // empty parchment template = 132

    if (!text) {
        return; // we wont create 'note' if we havent any text
    }
    if (strlen(text) >= 199) {
        return; // we wont create it if text is larger
    }
    // than size of description (200)

    chlog(cn.nr(), "created note: %s.", text);

    for (m = 0; m < MAXINV; m++) // looking for free space in inventory
    {
        if (cn->item[m] == 0) {
            tmp = Item::create(tmp).nr(); // creating from template 132
            if (tmp)                      // successful
            {
                Item(tmp)->temp = 0;                      // clear template
                strcpy(&Item(tmp)->description[0], text); // copy new description
                Item(tmp)->flags |= IF_NOEXPIRE;
                Item(tmp)->carried = cn.nr(); // carried by <cn.nr()>
                cn->item[m] = tmp;            // item is in inventory
            }

            cn.update();
            return;
        }
    }
    // failed to find free space
    cn.log(0, "You failed to create a note. Inventory is full!\n");
    return;
}

/* #deposit, #withdraw: money between the hand and the bank account, said in a bank */
class BankTransfer {
  public:
    void run(Character cn, int g, int s) const;

  protected:
    ~BankTransfer() = default;
    /* the answers outside a bank, to a negative amount, to more than there is */
    virtual const char *where_text() const = 0;
    virtual const char *negative_text() const = 0;
    virtual const char *short_text() const = 0;
    /* "deposited": the answer's verb */
    virtual const char *verb() const = 0;
    /* the money there is to move */
    virtual int available(Character cn) const = 0;
    virtual void move(Character cn, int v) const = 0;
};

void BankTransfer::run(Character cn, int g, int s) const
{
    int m, v;

    m = XY2M(cn->x, cn->y);
    if (!(Tile(m)->flags & MF_BANK)) {
        cn.log(0, "%s", where_text());
        return;
    }
    v = 100 * g + s;
    // DB: very large numbers map to negative signed integers - so this might be confusing as well
    if (v < 0) {
        cn.log(0, "%s", negative_text());
        return;
    }
    if (v > available(cn)) {
        cn.log(0, "%s", short_text());
        return;
    }
    move(cn, v);

    cn.update();

    cn.log(1, "You %s %dG %dS; your new balance is %dG %dS.\n", verb(), v / 100, v % 100, cn->data[CHD_BANK] / 100,
           cn->data[CHD_BANK] % 100);
}

class Deposit final : public BankTransfer {
    const char *where_text() const override
    {
        return "Sorry, deposit works only in banks.\n";
    }
    const char *negative_text() const override
    {
        return "If you want to withdraw money, then say so!\n";
    }
    const char *short_text() const override
    {
        return "Sorry, you don't have that much money.\n";
    }
    const char *verb() const override
    {
        return "deposited";
    }
    int available(Character cn) const override
    {
        return cn->gold;
    }
    void move(Character cn, int v) const override
    {
        cn->gold -= v;
        cn->data[CHD_BANK] += v;
    }
};

class Withdraw final : public BankTransfer {
    const char *where_text() const override
    {
        return "Sorry, withdraw works only in banks.\n";
    }
    const char *negative_text() const override
    {
        return "If you want to deposit money, then say so!\n";
    }
    const char *short_text() const override
    {
        return "Sorry, you don't have that much money in the bank.\n";
    }
    const char *verb() const override
    {
        return "withdraw";
    }
    int available(Character cn) const override
    {
        return cn->data[CHD_BANK];
    }
    void move(Character cn, int v) const override
    {
        cn->gold += v;
        cn->data[CHD_BANK] -= v;
    }
};

void do_depot(Character cn)
{
    cn.log(1,
           "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    Depot(cn).show(cn);
}

void do_emote(Character cn, char *text)
{
    if (!text) {
        return;
    }

    if (strchr(text, '%')) {
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You feel guilty.\n");
        chlog(cn.nr(), "emote: feels guilty (%s)", text);
    } else if (cn.is_invisible()) // JC: 091200: added anonymous emote
    {
        game().map.area_emote(cn, cn->x, cn->y, 2, ("Somebody " + std::string(text) + ".\n").c_str());
        chlog(cn.nr(), "emote(inv): %s", text);

    } else {
        game().map.area_emote(cn, cn->x, cn->y, 2, (std::string(cn->name) + " " + text + ".\n").c_str());
        chlog(cn.nr(), "emote: %s", text);
    }
}

void do_enter(Character cn)
{
    cn->flags &= ~(CF_NOWHO | CF_INVISIBLE);
    game().announcer.announce(cn, Character(), "%s entered the game.\n", cn->name);
}

void do_fightback(Character cn)
{
    if (cn->data[CHD_FIGHTBACK]) {
        cn->data[CHD_FIGHTBACK] = 0;
        cn.log(1, "Auto-Fightback enabled.\n");
    } else {
        cn->data[CHD_FIGHTBACK] = 1;
        cn.log(1, "Auto-Fightback disabled.\n");
    }
}

void do_follow(Character cn, char *name)
{
    int co;

    if (name[0] == 0) {
        if ((co = cn->data[CHD_FOLLOWING]) != 0) {
            cn.log(1, "You're following %s; type '#follow self' to stop.\n", Character(co)->name);
        } else {
            cn.log(1, "You're not following anyone.\n");
        }
        return;
    }
    co = cn.find_named(name).nr();
    if (!co) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    if (co == cn.nr()) {
        cn.log(1, "Now following no one.\n");
        cn->data[CHD_FOLLOWING] = 0;
        cn->goto_x = 0;
        return;
    }
    /* CS, 991127: No #FOLLOW of invisible Imps */
    if (Character(co).has(CF_INVISIBLE | CF_NOWHO) && Character(co).invis_level() > cn.invis_level()) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    cn->data[CHD_FOLLOWING] = co;
    cn.log(1, "Now following %s.\n", Character(co)->name);
}

void do_god_give(Character cn, Character co)
{
    int in;

    in = cn->citem;

    if (!in) {
        cn.log(0, "You have nothing under your mouse cursor!\n");
        return;
    }
    if (!co.sane() || !co || co->used == USE_EMPTY) { /* "#give 0" gave it to the empty record 0 */
        cn.log(0, "No such character.\n");
        return;
    }

    if (!co.take(Item(in))) {
        cn.log(1, "god_give_char() returned error.\n");
        return;
    }
    cn.log(1, "%s given to %s.\n", Item(in)->name, co->name);
    chlog(cn.nr(), "IMP: Gave %s (t=%d) to %s (%d)", Item(in)->name, in, co->name, co.nr());
    cn->citem = 0;
}

void do_gold(Character cn, int val)
{
    if (cn->citem) {
        cn.log(0, "Please remove the item from your mouse cursor first.\n");
        return;
    }
    if (val < 1) {
        cn.log(0, "That's not very much, is it?\n");
        return;
    }
    val *= 100;
    if (val > cn->gold || val < 0) {
        cn.log(0, "You don't have that much gold!\n");
        return;
    }

    cn->gold -= val;
    cn->citem = 0x80000000 | val;

    cn.update();

    cn.log(1, "You take %dG from your purse.\n", val / 100);
}

void do_group(Character cn, char *name)
{
    int n, co, tmp, allow;

    if (name[0] == 0) {
        cn.log(1, "Your group consists of:\n");
        cn.log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", cn->name, from_milli(cn->a_hp), cn->hp[ST_TOTAL],
               from_milli(cn->a_end), cn->end[ST_TOTAL], from_milli(cn->a_mana), cn->mana[ST_TOTAL]);
        for (n = 1; n < 10; n++) {
            if ((co = cn->data[n]) == 0) {
                continue;
            }
            if (Character(co).has_in_group(cn)) {
                cn.log(1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", Character(co)->name, from_milli(Character(co)->a_hp),
                       Character(co)->hp[ST_TOTAL], from_milli(Character(co)->a_end), Character(co)->end[ST_TOTAL],
                       from_milli(Character(co)->a_mana), Character(co)->mana[ST_TOTAL]);
            } else {
                cn.log(1, "%-15.15s (not acknowledged)\n", Character(co)->name);
            }
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            cn.log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn.nr()) {
            cn.log(0, "You're automatically part of your own group.\n");
            return;
        }
        if (!Character(co).is_player()) {
            cn.log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        if (Character(co)->used != USE_ACTIVE ||
            (Character(co).is_invisible() && (cn.invis_level() < Character(co).invis_level()))) {
            cn.log(0, "Sorry, %s seems not to be online.\n", name);
            for (n = 1; n < 10; n++) {
                if (cn->data[n] == co) {
                    cn.log(0, "Inactive player removed from your group.\n");
                    cn->data[n] = 0;
                }
            }
            return;
        }
        for (n = 1; n < 10; n++) {
            if (cn->data[n] == co) {
                cn->data[n] = 0;
                cn.log(1, "%s removed from your group.\n", Character(co)->name);
                Character(co).log(0, "You are no longer part of %s's group.\n", cn->name);
                return;
            }
        }

        switch (max(cn.rank(), Character(co).rank())) {
        case 21:
            allow = 4;
            break;
        case 22:
            allow = 5;
            break;
        case 23:
            allow = 6;
            break;
        default:
            allow = 3;
            break;
        }

        if (abs(tmp = cn.rank_diff(Character(co))) > allow) {
            cn.log(0, "Sorry, you cannot group with %s; he is %d ranks %s you. Maximum distance is %d.\n",
                   Character(co)->name, abs(tmp), tmp > 0 ? "above" : "below", allow);
            return;
        }

        for (n = 1; n < 10; n++) {
            if (cn->data[n] == 0) {
                cn->data[n] = co;
                cn.log(1, "%s added to your group.\n", Character(co)->name);
                Character(co).log(0, "You are now part of %s's group.\n", cn->name);

                if (Character(co).has_in_group(cn)) {
                    cn.log(1, "Two way group established.\n");
                    Character(co).log(1, "Two way group established.\n");
                } else {
                    Character(co).log(0, "Use \"#group %s\" to add her/him to your group.\n", cn->name);
                }
                return;
            }
        }
        cn.log(0, "Sorry, I can only handle ten group members.\n");
    }
}

void do_gtell(Character cn, char *text)
{
    int n, co, found = 0;

    if (!text) {
        cn.log(0, "Group-Tell. Yes. group-tell it will be. But what do you want to tell the other group members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to group-tell, but you only produce a croaking sound.\n");
        return;
    }

    for (n = CHD_MINGROUP; n <= CHD_MAXGROUP; n++) {
        if ((co = cn->data[n])) {
            if (!Character(co).has_in_group(cn)) {
                cn->data[n] = 0; // throw out defunct group member
            } else {
                Character(co).log(2, "%s group-tells: \"%s\"\n", cn->name, text);
                found = 1;
            }
        }
    }
    if (found) {
        cn.log(2, "Told the group: \"%s\"\n", text);
        if (cn.is_player()) {
            chlog(cn.nr(), "group-tells \"%s\"", text);
        }
    } else {
        cn.log(0, "You don't have a group to talk to!\n");
    }
}

void do_ignore(Character cn, char *name, int flag)
{
    int n, co, tmp;

    if (!flag) {
        tmp = CHD_IGNORE1ST;
    } else {
        tmp = CHD_HARDIGNORE1ST;
    }

    if (name[0] == 0) {
        cn.log(1, "Your ignore group consists of:\n");
        for (n = tmp; n < tmp + 10; n++) {
            if ((co = cn->data[n]) == 0) {
                continue;
            }
            cn.log(1, "%15.15s\n", Character(co)->name);
        }
    } else {
        co = Character::find(name).nr();
        if (co == 0) {
            cn.log(0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn.nr()) {
            cn.log(0, "Ignoring yourself won't do you much good.\n");
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (cn->data[n] == co) {
                cn->data[n] = 0;
                cn.log(1, "%s removed from your ignore group.\n", Character(co)->name);
                return;
            }
        }
        if (!Character(co).is_player()) {
            cn.log(0, "Sorry, %s is not a player.\n", name);
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (cn->data[n] == 0) {
                cn->data[n] = co;
                cn.log(1, "%s added to your ignore group.\n", Character(co)->name);
                return;
            }
        }
        cn.log(0, "Sorry, I can only handle ten ignore group members.\n");
    }
}

void do_itell(Character cn, char *text)
{
    int co;

    if (!text) {
        cn.log(0, "Imp-Tell. Yes. imp-tell it will be. But what do you want to tell the other imps?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to imp-tell, but you only produce a croaking sound.\n");
        return;
    }

    if (cn.is_usurp() && Character(co = cn->data[CHD_USURP]).sane()) {
        game().announcer.imps(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", cn->name, Character(co)->name, text);
    } else {
        game().announcer.imps(2, "%.30s imp-tells: \"%.200s\"\n", cn->name, text);
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "imp-tells \"%s\"", text);
    }
}

void do_lag(Character cn, int lag)
{
    if (lag == 0) {
        cn.log(1, "Lag control turned off (was at %d).\n", cn->data[CHD_LAG] / TICKS);
        cn->data[CHD_LAG] = 0;
        return;
    }
    if (lag > 20 || lag < 3) {
        cn.log(1, "Lag control needs a value between 3 and 20. Use 0 to turn it off.\n");
        return;
    }
    cn->data[CHD_LAG] = lag * TICKS;
    cn.log(1, "Lag control will turn you to stone if lag exceeds %d seconds.\n", lag);
}

void do_leave(Character cn)
{
    game().announcer.announce(cn, Character(), "%s left the game.\n", cn->name);
    cn->flags |= (CF_NOWHO | CF_INVISIBLE);
}

void do_list_all_flagged(Character cn, unsigned long long flag)
{
    for (Character co : Character::all()) {
        if (!co.is_player() || !co.has(flag)) {
            continue;
        }
        cn.log(1, "%04d %s\n", co.nr(), co->name);
    }
}

void do_list_net(Character cn, Character co)
{
    int n;

    cn.log(1, "%s is know to log on from the following addresses:\n", co->name);

    for (n = 80; n < 90; n++) {
        cn.log(1, "%d.%d.%d.%d\n", co->data[n] & 255, (co->data[n] >> 8) & 255, (co->data[n] >> 16) & 255,
               (co->data[n] >> 24) & 255);
    }
}

void do_make_soulstone(Character cn, int cexp)
{
    int in, rank;

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        rank = Ranks::rank_of(cexp);

        format_text(Item(in)->name, "Soulstone");
        format_text(Item(in)->reference, "soulstone");
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, cexp);

        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(cexp);
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

void do_mark(Character cn, Character co, char *msg)
{
    if (!(co.sane() && co.is_player())) {
        cn.log(0, "That's not a player\n");
        return;
    }

    if (!msg) {
        cn.log(1, "Removed mark \"%s\" from %s\n", co->text[3], co->name);
        co->text[3][0] = 0;
        return;
    } else {
        strncpy(co->text[3], msg, 159);
        co->text[3][159] = 0;
        cn.log(1, "Marked %s with \"%s\"\n", co->name, co->text[3]);
        return;
    }
}

/* #noshout, #nostaff, #notell: stop or start hearing one kind of talk */
class HearingToggle {
  public:
    void toggle(Character cn) const;

  protected:
    ~HearingToggle() = default;
    virtual unsigned long long flag() const = 0;
    /* what the speaker is told when the flag is now on (no longer hears) or off */
    virtual const char *on_text() const = 0;
    virtual const char *off_text() const = 0;
    /* the command's name in the log line */
    virtual const char *name() const = 0;
};

void HearingToggle::toggle(Character cn) const
{
    cn->flags ^= flag();

    if (cn.has(flag())) {
        cn.log(1, "%s", on_text());
    } else {
        cn.log(1, "%s", off_text());
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Set %s to %s", name(), cn.has(flag()) ? "on" : "off");
    }
}

class NoShout final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOSHOUT;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people #shout.\n";
    }
    const char *off_text() const override
    {
        return "You will hear people #shout.\n";
    }
    const char *name() const override
    {
        return "noshout";
    }
};

class NoStaff final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOSTAFF;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people using #stell.\n";
    }
    const char *off_text() const override
    {
        return "You will hear people using #stell.\n";
    }
    const char *name() const override
    {
        return "nostaff";
    }
};

class NoTell final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOTELL;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people #tell you something.\n";
    }
    const char *off_text() const override
    {
        return "You will hear if people #tell you something.\n";
    }
    const char *name() const override
    {
        return "notell";
    }
};

void do_npclist(Character cn, char *name)
{
    int n, foundalive = 0, foundtemp = 0;

    if (!name) {
        cn.log(0, "Gimme a name to work with, dude!\n");
        return;
    }
    if (strlen(name) < 3 || strlen(name) > 35) {
        cn.log(0, "What kind of name is that, dude?\n");
        return;
    }

    for (Character co : Character::all()) {
        if (co.is_player()) {
            continue;
        }
        if (!strstr(co->name, name)) {
            continue;
        }

        foundalive++;

        cn.log(1, "C%4d %-20.20s %.20s\n", co.nr(), co->name, co->description);
    }
    for (n = 1; n < MAXTCHARS; n++) {
        if (!CharTemplate(n)->used) {
            continue;
        }
        if (CharTemplate(n)->flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(CharTemplate(n)->name, name)) {
            continue;
        }

        foundtemp++;

        cn.log(1, "T%4d %-20.20s %.20s\n", n, CharTemplate(n)->name, CharTemplate(n)->description);
    }

    if (foundalive || foundtemp) {
        cn.log(1, " \n");
    }
    cn.log(1, "%d characters, %d templates by that name\n", foundalive, foundtemp);
}

void do_respawn(Character cn, Character co)
{
    if (co.nr() < 1 || co.nr() >= MAXTCHARS) {
        cn.log(0, "That template number is a bit strange, don't you think so, dude?\n");
        return;
    }
    globals()->reset_char = co.nr();
}

void do_stat(Character cn)
{
    cn.log(2, "items: %d/%d\n", globals()->item_cnt, MAXITEM);
    cn.log(2, "chars: %d/%d\n", globals()->character_cnt, MAXCHARS);
    cn.log(2, "effes: %d/%d\n", globals()->effect_cnt, MAXEFFECT);

    cn.log(2, "newmoon=%d\n", globals()->newmoon);
    cn.log(2, "fullmoon=%d\n", globals()->fullmoon);
    cn.log(2, "mdday=%d (%%28=%d)\n", globals()->mdday, globals()->mdday % 28);

    cn.log(2, "mayhem=%s, looting=%s, close=%s, cap=%s, speedy=%s\n", globals()->flags & GF_MAYHEM ? "yes" : "no",
           globals()->flags & GF_LOOTING ? "yes" : "no", globals()->flags & GF_CLOSEENEMY ? "yes" : "no",
           globals()->flags & GF_CAP ? "yes" : "no", globals()->flags & GF_SPEEDY ? "yes" : "no");
}

void do_stell(Character cn, char *text)
{
    if (!text) {
        cn.log(0, "Staff-Tell. Yes. staff-tell it will be. But what do you want to tell the other staff members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to staff-tell, but you only produce a croaking sound.\n");
        return;
    }

    game().announcer.staff(2, "%.30s staff-tells: \"%.200s\"\n", cn->name, text);

    if (cn.is_player()) {
        chlog(cn.nr(), "staff-tells \"%s\"", text);
    }
}

void do_tell(Character cn, char *con, char *text)
{
    int co;
    char buf[256];

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to speak, but you only produce a croaking sound.\n");
        return;
    }

    co = Character::find(con).nr();
    if (!co) {
        cn.log(0, "Unknown name: %s\n", con);
        return;
    }
    if (!Character(co).is_player() || Character(co)->used != USE_ACTIVE ||
        (Character(co).is_invisible() && cn.invis_level() < Character(co).invis_level()) ||
        (!cn.is_god() && (Character(co).has(CF_NOTELL) || cn.ignored_by(Character(co), 0)))) {
        cn.log(0, "%s is not listening\n", Character(co)->name);
        return;
    }

    /* CS, 991127: Support for AFK <message> */
    if (Character(co)->data[CHD_AFK]) {
        if (Character(co)->text[0][0]) {
            cn.log(0, "%s is away from keyboard; Message:\n", Character(co)->name);
            cn.log(3, "  \"%s\"\n", Character(co)->text[0]);
        } else {
            cn.log(0, "%s is away from keyboard.\n", Character(co)->name);
        }
    }

    if (!text) {
        cn.log(0, "I understand that you want to tell %s something. But what?\n", Character(co)->name);
        return;
    }

    if (cn.is_invisible() && cn.invis_level() > Character(co).invis_level()) {
        sprintf(buf, "Somebody tells you: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%s tells you: \"%.200s\"\n", cn->name, text);
    }
    Character(co).log(3, "%s", buf);

    cn.log(1, "Told %s: \"%.200s\"\n", Character(co)->name, text);

    if (cn.nr() == co) {
        cn.log(1, "Do you like talking to yourself?\n");
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Told %s: \"%s\"", Character(co)->name, text);
    }
}

/* ---- the handlers, one per table entry ---- */

static void cmd_afk(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).toggle_afk(args[0]);
}

static void cmd_allow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_allow(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_announce(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.announce(Character(cn), Character(cn), "%s\n", args[0]);
}

static void cmd_addban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_add_ban(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_bow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_BOW;
}

static void cmd_balance(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_balance(Character(cn));
}

static void cmd_black(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_BLACK);
}

static void cmd_build(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_build(Character(cn), atoi(arg[1]));
}

static void cmd_cap(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    game().login.set_limit(Character(cn), atoi(arg[1]));
}

static void cmd_caution(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.caution(Character(cn), Character(cn), "%s\n", args[0]);
}

static void cmd_ccp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CCP);
}

static void cmd_closenemey(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_CLOSEENEMY);
}

static void cmd_create(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_create(Character(cn), atoi(arg[1]));
}

static void cmd_creator(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CREATOR);
}

static void cmd_deposit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Deposit().run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

static void cmd_depot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_depot(Character(cn));
}

static void cmd_delban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_del_ban(Character(cn), atoi(arg[1]));
}

static void cmd_diffi(Character c, CommandArgs &a)
{
    auto &arg = a.arg;
    game().builder.set_level(atoi(arg[1]));
}

static void cmd_effect(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).effectlist();
}

static void cmd_emote(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

static void cmd_enemy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_enemy(Character(cn), arg[1], arg[2]);
}

static void cmd_enter(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_enter(Character(cn));
}

static void cmd_exit(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_exit_usurp(Character(cn));
}

static void cmd_erase(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 0);
}

static void cmd_fightback(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_fightback(Character(cn));
}

static void cmd_follow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_follow(Character(cn), arg[1]);
}

static void cmd_force(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_force(Character(cn), arg[1], args[1]);
}

static void cmd_gtell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_gtell(Character(cn), args[0]);
}

static void cmd_gold(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_gold(Character(cn), atoi(arg[1]));
}

static void cmd_golden(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_GOLDEN);
}

static void cmd_group(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_group(Character(cn), arg[1]);
}

static void cmd_gargoyle(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_gargoyle(Character(cn));
}

static void cmd_ggold(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_gold_char(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]), arg[3]);
}

static void cmd_give(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_god_give(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_goto(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(cn), arg[1], arg[2]);
}

static void cmd_god(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GOD);
}

static void cmd_greatergod(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERGOD);
}

static void cmd_greaterinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GREATERINV);
}

static void cmd_grolm(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm(Character(cn));
}

static void cmd_grolminfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm_info(Character(cn));
}

static void cmd_grolmstart(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_grolm_start(Character(cn));
}

static void cmd_help(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    show_help(Character(cn), args[0]);
}

static void cmd_ignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 0);
}

static void cmd_iignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_ignore(Character(cn), arg[1], 1);
}

static void cmd_iinfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_iinfo(Character(cn), atoi(arg[1]));
}

static void cmd_immortal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_IMMORTAL);
}

static void cmd_immortal2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMMORTAL);
}

static void cmd_imp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMP);
}

static void cmd_info(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_info(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_init(Character c, CommandArgs &a)
{
    int cn = c.nr();
    game().names.load_names();
    game().names.load_words();
    Character(cn).log(1, "Done.\n");
}

static void cmd_infrared(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INFRARED);
}

static void cmd_invisible(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_INVISIBLE);
}

static void cmd_ipshow(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_list_net(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_itell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_itell(Character(cn), args[0]);
}

static void cmd_kick(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_kick(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_lag(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_lag(Character(cn), atoi(arg[1]));
}

static void cmd_leave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_leave(Character(cn));
}

static void cmd_light(Character c, CommandArgs &a)
{
    game().populator.init_lights();
}

static void cmd_look(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).look_at(Character(Character(cn).char_from_arg(arg[1])), 1, 0, 0);
}

static void cmd_lookdepot(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    DepotLook().show(Character(cn), arg[1]);
}

static void cmd_lookinv(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    InventoryLook().show(Character(cn), arg[1]);
}

static void cmd_lookequip(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    EquipmentLook().show(Character(cn), arg[1]);
}

static void cmd_looting(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_LOOTING);
}

static void cmd_lower(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    ExpLower().apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

static void cmd_luck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

static void cmd_listban(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_list_ban(Character(cn));
}

static void cmd_listimps(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_implist(Character(cn));
}

static void cmd_listgolden(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_GOLDEN);
}

static void cmd_listblack(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_BLACK);
}

static void cmd_mayhem(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_MAYHEM);
}

static void cmd_mark(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_mark(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

static void cmd_me(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_emote(Character(cn), args[0]);
}

static void cmd_mirror(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_mirror(Character(cn), arg[1], arg[2]);
}

static void cmd_noshout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    NoShout().toggle(Character(cn));
}

static void cmd_nostaff(Character c, CommandArgs &a)
{
    int cn = c.nr();
    NoStaff().toggle(Character(cn));
}

static void cmd_notell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    NoTell().toggle(Character(cn));
}

static void cmd_name(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_set_name(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

static void cmd_nodesc(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_reset_description(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_nolist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_NOLIST);
}

static void cmd_noluck(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), -atoi(arg[2]));
}

static void cmd_nowho(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_NOWHO);
}

static void cmd_npclist(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_npclist(Character(cn), args[0]);
}

static void cmd_password(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(dbatoi(arg[1])), arg[2]);
}

static void cmd_password2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(cn), arg[1]);
}

static void cmd_poh(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH);
}

static void cmd_pol(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH_LEADER);
}

static void cmd_prof(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_PROF);
}

static void cmd_purple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_purple(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_purple2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_purple(Character(cn));
}

static void cmd_perase(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 1);
}

static void cmd_pktcnt(Character c, CommandArgs &a)
{
    game().packet_stats.log();
}

static void cmd_pktcl(Character c, CommandArgs &a)
{
    game().command_stats.log();
}

static void cmd_raise(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    ExpRaise().apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

static void cmd_recall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "512", "512");
}

static void cmd_respawn(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_respawn(Character(cn), Character(atoi(arg[1])));
}

static void cmd_shout(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).shout(args[0]);
}

static void cmd_safe(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_SAFE);
}

static void cmd_save(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_save(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_seen(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).tell_last_seen(arg[1]);
}

static void cmd_send(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(dbatoi(arg[1])), arg[2], arg[3]);
}

static void cmd_shutup(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_shutup(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_skill(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_skill(Character(cn), Character(Character(cn).char_from_arg(arg[1])), skill_lookup(arg[2]), atoi(arg[3]));
}

static void cmd_skua(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_become_skua(Character(cn));
}

static void cmd_slap(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_slap(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

static void cmd_sort(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).sort_inventory(arg[1]);
}

static void cmd_soulstone(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_make_soulstone(Character(cn), atoi(arg[1]));
}

static void cmd_speedy(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_SPEEDY);
}

static void cmd_spellignore(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).toggle_spellignore();
}

static void cmd_sprite(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_spritechange(Character(cn), Character(dbatoi(arg[1])), atoi(arg[2]));
}

static void cmd_stell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_stell(Character(cn), args[0]);
}

static void cmd_stat(Character c, CommandArgs &a)
{
    int cn = c.nr();
    do_stat(Character(cn));
}

static void cmd_staff(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_STAFF);
}

static void cmd_steal(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_steal(Character(cn), arg[1], arg[2]);
}

static void cmd_summon(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_summon(Character(cn), arg[1], arg[2], arg[3]);
}

static void cmd_tell(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_tell(Character(cn), arg[1], args[1]);
}

static void cmd_tavern(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_tavern(Character(cn));
}

static void cmd_temple(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "800", "800");
}

static void cmd_thrall(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_thrall(Character(cn), arg[1], arg[2]);
}

static void cmd_time(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn).show_time();
}

static void cmd_tinfo(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_tinfo(Character(cn), atoi(arg[1]));
}

static void cmd_unique(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_unique(Character(cn));
}

static void cmd_usurp(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_usurp(Character(cn), Character(dbatoi(arg[1])));
}

static void cmd_who(Character c, CommandArgs &a)
{
    int cn = c.nr();
    god_who(Character(cn));
}

static void cmd_who2(Character c, CommandArgs &a)
{
    int cn = c.nr();
    user_who(Character(cn));
}

static void cmd_wave(Character c, CommandArgs &a)
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_WAVE;
}

static void cmd_withdraw(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    Withdraw().run(Character(cn), atoi(arg[1]), atoi(arg[2]));
}

static void cmd_write(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &args = a.args;
    do_create_note(Character(cn), args[0]);
}

} // namespace

const GodCommand god_commands[] = {
        {"afk", Who::any_player, cmd_afk},
        {"allow", Who::any_player, cmd_allow},
        {"announce", Who::god_imp_usurp_staff, cmd_announce},
        {"addban", Who::god_imp, cmd_addban},
        {"bow", Who::not_shutup, cmd_bow},
        {"balance", Who::any_player, cmd_balance},
        {"black", Who::god, cmd_black},
        {"build", Who::creator, cmd_build},
        {"cap", Who::god, cmd_cap},
        {"caution", Who::god_imp_usurp_staff, cmd_caution},
        {"ccp", Who::imp, cmd_ccp},
        {"closenemey", Who::god, cmd_closenemey},
        {"create", Who::god, cmd_create},
        {"creator", Who::greater_god, cmd_creator},
        {"deposit", Who::any_player, cmd_deposit},
        {"depot", Who::any_player, cmd_depot},
        {"delban", Who::god_imp_usurp, cmd_delban},
        {"diffi", Who::god, cmd_diffi},
        {"effect", Who::god, cmd_effect},
        {"emote", Who::anyone, cmd_emote},
        {"enemy", Who::god_imp_usurp, cmd_enemy},
        {"enter", Who::god_imp, cmd_enter},
        {"exit", Who::usurp, cmd_exit},
        {"eras", Who::god, nullptr},
        {"erase", Who::god, cmd_erase},
        {"fightback", Who::anyone, cmd_fightback},
        {"follow", Who::any_player, cmd_follow},
        {"force", Who::god_imp_usurp, cmd_force},
        {"gtell", Who::any_player, cmd_gtell},
        {"gold", Who::anyone, cmd_gold},
        {"golden", Who::god, cmd_golden},
        {"group", Who::any_player, cmd_group},
        {"gargoyle", Who::god_imp, cmd_gargoyle},
        {"ggold", Who::god, cmd_ggold},
        {"give", Who::god_imp_usurp, cmd_give},
        {"goto", Who::god_imp_usurp, cmd_goto},
        {"god", Who::god, cmd_god},
        {"greatergod", Who::greater_god, cmd_greatergod},
        {"greaterinv", Who::greater_god, cmd_greaterinv},
        {"grolm", Who::god_imp, cmd_grolm},
        {"grolminfo", Who::god_imp, cmd_grolminfo},
        {"grolmstart", Who::god, cmd_grolmstart},
        {"help", Who::anyone, cmd_help},
        {"ignore", Who::any_player, cmd_ignore},
        {"iignore", Who::any_player, cmd_iignore},
        {"iinfo", Who::god, cmd_iinfo},
        {"immortal", Who::usurp, cmd_immortal},
        {"immortal", Who::god, cmd_immortal2},
        {"imp", Who::god, cmd_imp},
        {"info", Who::god_imp_usurp_staff, cmd_info},
        {"init", Who::god, cmd_init},
        {"infrared", Who::god_imp_usurp, cmd_infrared},
        {"invisible", Who::god_imp_usurp, cmd_invisible},
        {"ipshow", Who::god_imp_usurp, cmd_ipshow},
        {"itell", Who::god_imp_usurp, cmd_itell},
        {"kick", Who::god_imp_usurp, cmd_kick},
        {"lag", Who::any_player, cmd_lag},
        {"leave", Who::god_imp, cmd_leave},
        {"light", Who::creator, cmd_light},
        {"look", Who::god_imp_usurp_staff, cmd_look},
        {"lookdepot", Who::greater_god, cmd_lookdepot},
        {"lookinv", Who::greater_god, cmd_lookinv},
        {"lookequip", Who::greater_god, cmd_lookequip},
        {"looting", Who::god, cmd_looting},
        {"lower", Who::god, cmd_lower},
        {"luck", Who::god_imp_usurp, cmd_luck},
        {"listban", Who::god_imp_usurp, cmd_listban},
        {"listimps", Who::god_imp_usurp, cmd_listimps},
        {"listgolden", Who::god_imp_usurp, cmd_listgolden},
        {"listblack", Who::god_imp_usurp, cmd_listblack},
        {"mayhem", Who::god, cmd_mayhem},
        {"mark", Who::god_imp_usurp, cmd_mark},
        {"me", Who::anyone, cmd_me},
        {"mirror", Who::god_imp_usurp, cmd_mirror},
        {"noshout", Who::any_player, cmd_noshout},
        {"nostaff", Who::god_imp_usurp, cmd_nostaff},
        {"notell", Who::any_player, cmd_notell},
        {"name", Who::god_imp_usurp, cmd_name},
        {"nodesc", Who::god_imp_usurp, cmd_nodesc},
        {"nolist", Who::god_imp, cmd_nolist},
        {"noluck", Who::god_imp_usurp, cmd_noluck},
        {"nowho", Who::god_imp, cmd_nowho},
        {"npclist", Who::god_imp_usurp, cmd_npclist},
        {"passwor", Who::god, nullptr},
        {"password", Who::god, cmd_password},
        {"password", Who::anyone, cmd_password2},
        {"poh", Who::poh_leader, cmd_poh},
        {"pol", Who::poh_leader, cmd_pol},
        {"prof", Who::god, cmd_prof},
        {"purple", Who::god, cmd_purple},
        {"purpl", Who::not_god, nullptr},
        {"purple", Who::player_not_god, cmd_purple2},
        {"peras", Who::god, nullptr},
        {"perase", Who::god, cmd_perase},
        {"pktcnt", Who::god, cmd_pktcnt},
        {"pktcl", Who::god, cmd_pktcl},
        {"rac", Who::anyone, nullptr},
        {"rais", Who::anyone, nullptr},
        {"raise", Who::god_imp_usurp, cmd_raise},
        {"recall", Who::god_imp_usurp, cmd_recall},
        {"respawn", Who::god_imp_usurp, cmd_respawn},
        {"s", Who::anyone, nullptr},
        {"shout", Who::anyone, cmd_shout},
        {"safe", Who::god, cmd_safe},
        {"save", Who::god, cmd_save},
        {"seen", Who::anyone, cmd_seen},
        {"send", Who::god, cmd_send},
        {"shutup", Who::god_imp_usurp_staff, cmd_shutup},
        {"skill", Who::god, cmd_skill},
        {"skua", Who::anyone, cmd_skua},
        {"slap", Who::god_imp_usurp, cmd_slap},
        {"sort", Who::anyone, cmd_sort},
        {"soulstone", Who::god, cmd_soulstone},
        {"speedy", Who::god, cmd_speedy},
        {"spellignore", Who::any_player, cmd_spellignore},
        {"sprite", Who::god_imp_usurp, cmd_sprite},
        {"stell", Who::god_imp_usurp_staff, cmd_stell},
        {"stat", Who::god, cmd_stat},
        {"staff", Who::god, cmd_staff},
        {"steal", Who::greater_god, cmd_steal},
        {"summon", Who::god, cmd_summon},
        {"tell", Who::anyone, cmd_tell},
        {"tavern", Who::god_player, cmd_tavern},
        {"temple", Who::god_imp_usurp, cmd_temple},
        {"thrall", Who::god_imp_usurp, cmd_thrall},
        {"time", Who::anyone, cmd_time},
        {"tinfo", Who::god, cmd_tinfo},
        {"u", Who::anyone, nullptr},
        {"unique", Who::god, cmd_unique},
        {"usurp", Who::god_imp_usurp, cmd_usurp},
        {"who", Who::god_imp_usurp_staff, cmd_who},
        {"who", Who::anyone, cmd_who2},
        {"wave", Who::not_shutup, cmd_wave},
        {"withdraw", Who::any_player, cmd_withdraw},
        {"write", Who::god_imp_usurp, cmd_write},
};
const int god_command_count = (int)(sizeof(god_commands) / sizeof(god_commands[0]));

bool command_allowed(Who who, unsigned long long flags)
{
    bool f_gg = (flags & CF_GREATERGOD) != 0; // greater god
    bool f_c = (flags & CF_CREATOR) != 0;     // creator
    bool f_g = (flags & CF_GOD) != 0;         // god
    bool f_i = (flags & CF_IMP) != 0;         // imp
    bool f_s = (flags & CF_STAFF) != 0;       // staff
    bool f_p = (flags & CF_PLAYER) != 0;      // player
    bool f_u = (flags & CF_USURP) != 0;       // usurp
    bool f_m = !f_p;                          // mob
    bool f_sh = (flags & CF_SHUTUP) != 0;     // shutup
    bool f_gi = f_g || f_i;
    bool f_giu = f_gi || f_u;
    bool f_gius = f_giu || f_s;
    bool f_pol = (flags & (CF_POH_LEADER | CF_GOD)) != 0;

    switch (who) {
    case Who::anyone:
        return true;
    case Who::any_player:
        return !f_m;
    case Who::god:
        return f_g;
    case Who::god_imp:
        return f_gi;
    case Who::god_imp_usurp:
        return f_giu;
    case Who::god_imp_usurp_staff:
        return f_gius;
    case Who::greater_god:
        return f_gg;
    case Who::creator:
        return f_c;
    case Who::imp:
        return f_i;
    case Who::usurp:
        return f_u;
    case Who::not_shutup:
        return !f_sh;
    case Who::poh_leader:
        return f_pol;
    case Who::not_god:
        return !f_g;
    case Who::player_not_god:
        return !f_m && !f_g;
    case Who::god_player:
        return f_g && !f_m;
    }
    return false;
}

void Character::command(char *ptr) const
{
    int n, m;
    CommandArgs a;
    auto &arg = a.arg;
    auto &args = a.args;
    char *cmd;

    for (n = 0; n < 10; n++) {
        args[n] = NULL;
        arg[n][0] = 0;
    }

    for (n = 0; n < 10; n++) {
        m = 0;
        if (*ptr == '\"') {
            ptr++;
            while (*ptr && *ptr != '\"' && m < 39) {
                arg[n][m++] = *ptr++;
            }
            if (*ptr == '"') {
                ptr++;
            }
        } else {
            while (isalnum(*ptr) && m < 39) {
                arg[n][m++] = *ptr++;
            }
        }
        arg[n][m] = 0;
        while (isspace(*ptr)) {
            ptr++;
        }
        if (!*ptr) {
            break;
        }
        args[n] = ptr;
    }

    cmd = arg[0];
    strlower(cmd);

    for (n = 0; n < god_command_count; n++) {
        const GodCommand &e = god_commands[n];
        if (prefix(cmd, e.name) && command_allowed(e.who, rec().flags)) {
            if (!e.run) {
                break;
            }
            e.run(*this, a);
            return;
        }
    }
    log(0, "Unknown command #%s\n", cmd);
}
