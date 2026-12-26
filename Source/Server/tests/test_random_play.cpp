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
 * Random play: players do whatever comes into their heads, and after every tick the rules of world_rules.h must hold.
 * Here they move things about on a blank world, where the rule is exact: nothing and no gold appears or is lost.
 *
 * A game comes from its seed alone. One that breaks a rule is played again with fewer and fewer actions, until only
 * those are left that matter; these are printed. By hand (make play, tests/README.MD):
 *   PLAY_SEED=N     the first game's seed (1)
 *   PLAY_GAMES=N    how many games, each with the next seed
 *   PLAY_ACTIONS=N  how long each is
 */
#include "testutil.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "client_player.h"
#include "core/world.h"
#include "fixture.h"
#include "world_rules.h"

namespace {

/* what one player does, and how many ticks go by afterwards */
struct Action {
    int who = 0;
    std::string verb;
    int a = 0, b = 0;
    int ticks = 0;
};

constexpr const char *NAMES[] = {"Ann", "Bob", "Cat", "Dan"};
constexpr int PLAYERS = 4;

/* the things they have: templates of their own */
constexpr int GOODS = 4000;
const ItemSpec goods[] = {
        {.name = "sword", .flags = IF_TAKE | IF_WP_SWORD, .value = 500, .placement = PL_WEAPON},
        {.name = "claymore", .flags = IF_TAKE | IF_WP_TWOHAND, .value = 900, .placement = PL_WEAPON | PL_TWOHAND},
        {.name = "shield", .flags = IF_TAKE | IF_ARMOR, .value = 300, .placement = PL_SHIELD},
        {.name = "helmet", .flags = IF_TAKE | IF_ARMOR, .value = 200, .placement = PL_HEAD},
        {.name = "ring", .flags = IF_TAKE | IF_MAGIC, .value = 5000, .placement = PL_RING},
        {.name = "cloak", .flags = IF_TAKE | IF_ARMOR, .value = 100, .placement = PL_CLOAK}, /* it shines when worn */
        {.name = "lamp", .flags = IF_TAKE | IF_MISC, .value = 50},
        {.name = "heirloom", .flags = IF_TAKE | IF_NODEPOT, .value = 70000},
};
constexpr int KINDS = (int)std::size(goods);

bool is_goods(int temp)
{
    return temp >= GOODS && temp < GOODS + KINDS;
}

/* ---- what there is ---- */

/* the things and the money of everybody, to be compared before and after */
struct Wealth {
    std::vector<int> things; /* item numbers, in order */
    std::vector<int> wares;  /* those of them that the merchant has */
    long long money = 0;
    int sold = 0; /* what the bank sold to pay for a depot */

    explicit Wealth(Character merchant)
    {
        for (int in = 1; in < MAXITEM; in++) {
            const struct item &it = world.items[in];
            if (it.used != USE_EMPTY && is_goods(it.temp)) {
                things.push_back(in);
                if (it.carried == merchant.nr()) {
                    wares.push_back(in);
                }
            }
        }
        for (const Character c : Character::all()) {
            money += c->gold + c.hand().money();
            if (c.is_player()) { /* (a player's body still has his numbers) */
                money += c->player.bank + c->depot_cost;
                sold += c->depot_sold;
            }
        }
    }
};

std::string thing(int in)
{
    return std::string(world.items[in].name) + " (" + std::to_string(in) + ")";
}

/* What was lost or came from nowhere between the two, "" for nothing. The merchant's own wares come and go, and what is
   paid in a trade with him; the bank may sell what is in a depot. */
std::string difference(const Wealth &before, const Wealth &now, bool traded)
{
    std::vector<int> lost, found;
    const auto had = [](const std::vector<int> &all, int in) {
        return std::binary_search(all.begin(), all.end(), in);
    };

    std::set_difference(before.things.begin(), before.things.end(), now.things.begin(), now.things.end(),
                        std::back_inserter(lost));
    std::set_difference(now.things.begin(), now.things.end(), before.things.begin(), before.things.end(),
                        std::back_inserter(found));
    std::erase_if(lost, [&](int in) { return had(before.wares, in); });
    std::erase_if(found, [&](int in) { return had(now.wares, in); });
    if ((int)lost.size() > now.sold - before.sold + (traded ? 1 : 0)) {
        return thing(lost[0]) + " is lost";
    }
    if (!found.empty()) {
        return thing(found[0]) + " came from nowhere";
    }
    if (now.money != before.money && !traded && now.sold == before.sold) {
        return "there was money of " + std::to_string(before.money) + ", now " + std::to_string(now.money);
    }
    return "";
}

/* ---- a game ---- */

class MovingThings {
  public:
    explicit MovingThings(unsigned seed) : dice_(seed)
    {
        srandom(seed);
        globals()->mdtime = MD_DAY - 600; /* the rent for the depots is due during the game */
        globals()->flags = GF_LOOTING | GF_CLOSEENEMY;
        define_item_template(IT_TOMBSTONE, {.name = "grave", .flags = 0, .driver = IDR_TOMB});
        world.item_templates[IT_TOMBSTONE].max_age[0] = (unsigned)minutes(30);
        for (int k = 0; k < KINDS; k++) {
            define_item_template(GOODS + k, goods[k]);
        }
        world.item_templates[GOODS + 5].light[0] = 30;
        world.item_templates[GOODS + 6].light[0] = 60; /* the lamp */
        for (const int dx : {-6, 6}) {                 /* light to see each other by */
            for (const int dy : {-6, 6}) {
                const Item lantern = make_item({.name = "lantern", .flags = 0, .x = ARENA_X + dx, .y = ARENA_Y + dy});
                lantern->light[0] = 200;
                game().map.add_light(lantern->x, lantern->y, 200);
            }
        }
        for (int x = ARENA_X - 12; x <= ARENA_X + 12; x++) {
            for (int y = ARENA_Y - 12; y <= ARENA_Y + 12; y++) {
                world.map[XY2M(x, y)].flags |= MF_BANK | MF_NOEXPIRE;
                if (x == ARENA_X - 12 || x == ARENA_X + 12 || y == ARENA_Y - 12 || y == ARENA_Y + 12 || roll(25) == 0) {
                    world.map[XY2M(x, y)].flags |= MF_MOVEBLOCK;
                }
            }
        }
        for (int n = 0; n < PLAYERS; n++) {
            int x, y;
            free_tile(x, y);
            clients_.emplace_back(CharSpec{.name = NAMES[n], .attrib = 50, .skill = 20, .hp = 200, .x = x, .y = y},
                                  MAXPLAYER - 1 - n);
            const Character c = clients_.back().c;
            c->gold = roll(3) * 1000;
            c->player.bank = roll(3) * 100;
            c.settle_at({ARENA_X, ARENA_Y});
            outfit(c, pick({5, 38, 39, 40}), roll(KINDS));
            dress(c);
            outfit(c, pick({0, 40, 40}), roll(KINDS));
        }
        int x, y;
        free_tile(x, y);
        eve_ = make_npc({.name = "Eve", .hp = 200, .x = x, .y = y});
        outfit(eve_, pick({0, 40}), roll(KINDS));
        eve_->npc.want_item = GOODS + 90; /* which nobody has: she hands back what she is given */
        eve_->npc.give_item = GOODS + 90;
        free_tile(x, y);
        merchant_ = make_npc({.name = "Merchant", .flags = CF_MERCHANT | CF_IMMORTAL, .x = x, .y = y});
        merchant_->gold = 1000000;
        for (int k = 0; k < 3; k++) {
            merchant_->npc.sale[k] = GOODS + roll(KINDS);
        }
        for (ClientPlayer &p : clients_) {
            p.c.update();
        }
        eve_.update();
        for (size_t n = 0; n < PLAYERS; n++) {
            clients_[n].c->player.allowed_looter = clients_[(n + 1) % PLAYERS].c.nr();
        }
        game().step();
        quiet();
    }

    /* something a player could think of now */
    Action idea()
    {
        const int who = roll(PLAYERS);
        const Character me = clients_[(size_t)who].c;
        const int slot = roll(MAXINV);
        const int body = some_body();
        Action a = pick<std::function<Action()>>({
                [&] { return Action{.verb = "swap", .a = slot}; },
                [&] { return Action{.verb = "swap", .a = slot}; },
                [&] { return Action{.verb = "wear", .a = place_for(me)}; },
                [&] { return Action{.verb = "wear", .a = place_for(me)}; },
                [&] { return Action{.verb = "purse", .a = 1 + roll(std::max(1, me->gold + 1))}; },
                [&] { return Action{.verb = "drop", .a = near(me->x), .b = near(me->y)}; },
                [&] {
                    const Item it = something_on_the_ground();
                    return Action{.verb = "pickup", .a = it ? it->x : near(me->x), .b = it ? it->y : near(me->y)};
                },
                [&] { return Action{.verb = "give", .a = somebody()}; },
                [&] { return Action{.verb = "give", .a = somebody()}; },
                [&] { return Action{.verb = "buy", .a = merchant_.nr(), .b = something_of(merchant_.nr())}; },
                [&] { return Action{.verb = "sell", .a = merchant_.nr(), .b = 0}; },
                [&] { return Action{.verb = "loot", .a = body, .b = something_of(body)}; },
                [&] { return Action{.verb = "loot", .a = body, .b = something_of(body)}; },
                [&] { return Action{.verb = "depot", .a = roll(MAXDEPOT)}; },
                [&] { return Action{.verb = "depot", .a = roll(4)}; },
                [&] { return Action{.verb = "deposit", .a = roll(12)}; },
                [&] { return Action{.verb = "withdraw", .a = roll(12)}; },
                [&] { return Action{.verb = "sort"}; },
                [&] { return Action{.verb = "allow", .a = roll(PLAYERS)}; },
                [&] { return Action{.verb = "go to", .a = near(me->x, 6), .b = near(me->y, 6)}; },
                [&] { return Action{.verb = "attack", .a = somebody()}; },
                [&] { return Action{.verb = roll(2) ? "look" : "stop"}; },
                [&] { return Action{.verb = "die", .a = somebody()}; },
                [&] { return Action{.verb = "die", .a = somebody()}; },
                [&] { return Action{.verb = "fill", .a = roll(KINDS)}; },
        })();
        a.who = who;
        if (a.verb == "loot" && world.chars[a.a].corpse.owner && roll(3)) {
            for (int n = 0; n < PLAYERS; n++) { /* another one than its owner needs his leave */
                if (clients_[(size_t)n].c.nr() == Character(world.chars[a.a].corpse.owner)->player.allowed_looter) {
                    a.who = n;
                }
            }
        }
        a.ticks = pick({0, 1, 3, 12, 30});
        return a;
    }

    /* it is done; what is wrong at the first tick after which something is, "" for nothing */
    std::string play(const Action &a)
    {
        const Character me = clients_[(size_t)a.who].c;
        if (a.verb == "fill") { /* a gift of the gods: more full backpacks */
            outfit(me, MAXINV, a.a);
        }
        Wealth before(merchant_);
        const bool trade = a.verb == "buy" || a.verb == "sell";

        gave_[(size_t)a.who] = 0;
        do_it(a, me);
        for (int t = 0;; t++) {
            const Wealth now(merchant_);
            if (const std::string wrong = difference(before, now, trade && t == 0); !wrong.empty()) {
                return wrong;
            }
            if (const std::vector<std::string> broken = broken_rules(t == a.ticks); !broken.empty()) {
                return broken[0];
            }
            const std::vector<std::string> said = watch_.lines();
            if (const std::vector<std::string> repaired = repairs(said); !repaired.empty()) {
                return "the server repairs its world: " + repaired[0];
            }
            for (int n = 0; n < PLAYERS; n++) { /* who was told once to give something gives once */
                gave_[(size_t)n] += (int)std::count_if(said.begin(), said.end(), [n](const std::string &line) {
                    return has(line, std::string(": ") + NAMES[n] + " (") && has(line, ": Gives ");
                });
                if (gave_[(size_t)n] > 1) {
                    return std::string(NAMES[n]) + " gives again and again";
                }
            }
            if (t == a.ticks) {
                return "";
            }
            before = now;
            for (ClientPlayer &p : clients_) {
                p.ear.c.lasttick = p.ear.c.lasttick2 = (unsigned)globals()->ticker;
                p.ear.c.rtick = p.ear.c.ltick;
            }
            game().step();
            quiet();
        }
    }

    /* what only shows at the end */
    static std::string at_the_end()
    {
        const std::vector<std::string> broken = broken_light();
        return broken.empty() ? "" : broken[0];
    }

  private:
    BlankWorld blank_;
    LogWatch watch_;
    std::array<int, PLAYERS> gave_{}; /* how often since his last action */
    std::deque<ClientPlayer> clients_;
    Character eve_, merchant_;
    std::mt19937 dice_; /* the players' heads; the game has its own */

    int roll(int n)
    {
        return (int)(dice_() % (unsigned)n);
    }
    template <class T> T pick(const std::vector<T> &all)
    {
        return all[(size_t)roll((int)all.size())];
    }
    int pick(std::initializer_list<int> all)
    {
        return *(all.begin() + roll((int)all.size()));
    }
    int near(int at, int far = 2)
    {
        return at - far + roll(2 * far + 1);
    }
    void free_tile(int &x, int &y)
    {
        do {
            x = near(ARENA_X, 8);
            y = near(ARENA_Y, 8);
        } while (world.map[XY2M(x, y)].ch || world.map[XY2M(x, y)].flags & MF_MOVEBLOCK);
    }
    /* things in the first slots of the backpack, where nothing is */
    static void outfit(Character c, int count, int kind)
    {
        for (int n = 0; n < count; n++) {
            if (!c->item[n]) {
                const Item it = Item::create(GOODS + (kind + n) % KINDS);
                c->item[n] = (unsigned)it.nr();
                it->carried = (unsigned short)c.nr();
            }
        }
    }
    /* what is in the backpack and can be worn is put on, mostly */
    void dress(Character c)
    {
        for (int n = 0; n < MAXWORN; n++) {
            for (auto [slot, it] : c.inventory()) {
                if (!c->worn[n] && it.fits_slot(n) && !(it->placement & PL_TWOHAND) && roll(3)) {
                    c->worn[n] = (unsigned)it.nr();
                    c->item[slot] = 0;
                }
            }
        }
    }
    /* where what is in the hand can be worn, mostly */
    int place_for(Character me)
    {
        std::vector<int> all = {roll(MAXWORN)};
        for (int n = 0; n < MAXWORN; n++) {
            if (const Item it = me.hand().item(); it && it.fits_slot(n)) {
                all.insert(all.end(), 3, n);
            }
        }
        return all[(size_t)roll((int)all.size())];
    }
    int somebody()
    {
        const int n = roll(PLAYERS + 2);
        return n < PLAYERS ? clients_[(size_t)n].c.nr() : n == PLAYERS ? eve_.nr() : merchant_.nr();
    }
    Item something_on_the_ground()
    {
        std::vector<int> all;
        for (int in = 1; in < MAXITEM; in++) {
            if (world.items[in].used && is_goods(world.items[in].temp) && world.items[in].x) {
                all.push_back(in);
            }
        }
        return all.empty() ? Item() : Item(all[(size_t)roll((int)all.size())]);
    }
    static int count_things(Character c)
    {
        int n = 0;
        for ([[maybe_unused]] auto [slot, it] : c.inventory()) {
            n++;
        }
        for ([[maybe_unused]] auto [slot, it] : c.worn()) {
            n++;
        }
        return n;
    }
    /* one that has something */
    int some_body()
    {
        std::vector<int> all;
        for (const Character c : Character::all()) {
            if (c.is_body() && count_things(c)) {
                all.push_back(c.nr());
            }
        }
        return all.empty() ? eve_.nr() : all[(size_t)roll((int)all.size())];
    }
    /* a slot of the window in which it has something, mostly */
    int something_of(int body)
    {
        std::vector<int> all = {MAXSHOP - 1, roll(MAXSHOP)};
        const struct character &c = world.chars[body];
        for (int n = 0; n < MAXINV; n++) {
            if (c.item[n]) {
                all.push_back(n);
            }
        }
        for (int n = 0; n < MAXWORN; n++) {
            if (c.worn[n]) {
                all.insert(all.end(), 4, MAXINV + n);
            }
        }
        return all[(size_t)roll((int)all.size())];
    }
    /* onto a free tile next to that one, if there is one: nobody walks for minutes here */
    static void go_beside(Character me, int x, int y)
    {
        for (const auto &[dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const Tile t = Tile::at(x + dx, y + dy);
            if (t.character() == me) {
                return;
            }
            if (!t->ch && !t->to_ch && !t.has(MF_MOVEBLOCK)) {
                me.transfer_to(x + dx, y + dy);
                return;
            }
        }
    }
    void do_it(const Action &a, Character me)
    {
        const auto send = [&](const merc_Envelope &e) {
            run_envelope(clients_[(size_t)a.who].ear.c, e);
        };
        const auto say = [&](const std::string &text) {
            send(ask_say(text));
        };
        /* something in the hand, or nothing: the first slot of the backpack that helps */
        const auto hand = [&](bool full) {
            for (int n = 0; n < MAXINV && me.hand().empty() == full; n++) {
                if ((me->item[n] != 0) == full) {
                    send(ask_inv((int)InvAction::BackpackSwap, n));
                }
            }
        };
        if (me.is_body()) {
            return;
        }
        const std::map<std::string, std::function<void()>> verbs = {
                {"swap", [&] { send(ask_inv((int)InvAction::BackpackSwap, a.a)); }},
                {"wear", [&] { send(ask_inv((int)InvAction::WornSwap, a.a)); }},
                {"purse", [&] { send(ask_inv((int)InvAction::TakeMoney, a.a)); }},
                {"drop",
                 [&] {
                     hand(true);
                     send(ask_drop((unsigned)a.a, (unsigned)a.b));
                 }},
                {"pickup",
                 [&] {
                     go_beside(me, a.a, a.b);
                     hand(false);
                     send(ask_pickup((unsigned)a.a, (unsigned)a.b));
                 }},
                {"give",
                 [&] {
                     go_beside(me, world.chars[a.a].x, world.chars[a.a].y);
                     hand(true);
                     send(ask_give(a.a));
                 }},
                {"buy",
                 [&] {
                     hand(false);
                     send(ask_shop((unsigned)a.a, false, a.b));
                 }},
                {"sell",
                 [&] {
                     hand(true);
                     send(ask_shop((unsigned)a.a, false, 0));
                 }},
                {"loot",
                 [&] {
                     go_beside(me, world.chars[a.a].x, world.chars[a.a].y);
                     for (int n = a.b; n >= 0 && n > a.b - 5; n--) {
                         send(ask_shop((unsigned)a.a, false, n));
                     }
                 }},
                {"depot", [&] { send(ask_shop((unsigned)me.nr(), true, a.a)); }},
                {"deposit", [&] { say("#deposit " + std::to_string(a.a)); }},
                {"withdraw", [&] { say("#withdraw " + std::to_string(a.a)); }},
                {"sort", [&] { say("#sort"); }},
                {"allow", [&] { say(std::string("#allow ") + NAMES[a.a]); }}, /* to search his grave */
                {"go to", [&] { send(ask_move((unsigned)a.a, (unsigned)a.b)); }},
                {"attack", [&] { send(ask_attack(a.a)); }},
                {"stop", [&] { send(ask_attack(0)); }},
                {"look", [&] { send(ask_look((unsigned)me.nr())); }},
                {"fill", [] {}},
                {"die", [&] { me.die(a.a == me.nr() ? Character() : Character(a.a)); }},
        };
        verbs.at(a.verb)();
    }
    /* what the clients are sent is taken away */
    void quiet()
    {
        for (ClientPlayer &p : clients_) {
            messages(p.ear);
        }
    }
};

/* ---- playing it, and again with less ---- */

struct Played {
    std::vector<Action> actions; /* up to the one that broke something */
    std::string wrong;           /* "" for nothing */
};

/* the wrong thing without its numbers: the same mistake in a game that went a little differently */
std::string kind_of(const std::string &wrong)
{
    std::string s;

    for (const char c : wrong) {
        if (!isdigit((unsigned char)c)) {
            s += c;
        }
    }
    return s;
}

/* these actions, or as many new ideas */
template <class Play> Played play(unsigned seed, int ideas, const std::vector<Action> *again = nullptr)
{
    Played p;

    start_fresh();
    Play game(seed);
    const size_t count = again ? again->size() : (size_t)ideas;
    for (size_t n = 0; n < count && p.wrong.empty(); n++) {
        p.actions.push_back(again ? (*again)[n] : game.idea());
        p.wrong = game.play(p.actions.back());
    }
    if (p.wrong.empty()) {
        p.wrong = game.at_the_end();
    }
    return p;
}

/* fewer and fewer actions, as long as the same thing goes wrong */
template <class Play> Played shorten(unsigned seed, Played p)
{
    for (size_t part = std::max<size_t>(1, p.actions.size() / 2); part; part /= 2) {
        for (size_t from = 0; from + 1 < p.actions.size() + 1;) {
            std::vector<Action> fewer = p.actions;
            fewer.erase(fewer.begin() + (long)from, fewer.begin() + (long)std::min(from + part, fewer.size()));
            const Played less = play<Play>(seed, 0, &fewer);
            if (kind_of(less.wrong) == kind_of(p.wrong)) {
                p = less;
            } else {
                from += part;
            }
        }
    }
    return p;
}

std::string story(unsigned seed, const Played &p)
{
    std::string s = "game " + std::to_string(seed) + ": " + p.wrong + "\nafter:\n";

    for (const Action &a : p.actions) {
        s += std::string("  ") + NAMES[a.who] + ": " + a.verb + " " + std::to_string(a.a) + " " + std::to_string(a.b) +
             ", then " + std::to_string(a.ticks) + " ticks\n";
    }
    return s;
}

int setting(const char *name, int otherwise)
{
    const char *v = getenv(name);

    return v && *v ? atoi(v) : otherwise;
}

template <class Play> void games(int count, int actions)
{
    const unsigned first = (unsigned)setting("PLAY_SEED", 1);

    count = setting("PLAY_GAMES", count);
    actions = setting("PLAY_ACTIONS", actions);
    for (unsigned seed = first; seed < first + (unsigned)count; seed++) {
        const Played p = play<Play>(seed, actions);
        if (!p.wrong.empty()) {
            MESSAGE("game ", seed, ", action ", p.actions.size(), ": ", p.wrong, "; now with fewer actions");
            FAIL_CHECK(story(seed, shorten<Play>(seed, p)));
            return;
        }
    }
    CHECK(count > 0);
}

} // namespace

TEST_CASE("random play: things moved about are neither lost nor made")
{
    games<MovingThings>(12, 100);
}
