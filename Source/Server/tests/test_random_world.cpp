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
 * Random play (random_play.h) in the shipped world: nine players of all races are set down beside random people and
 * things and use, fight, cast, talk, trade and die. What happens depends on the content, so this is not in make check:
 * make play and make test-deep run it (tests/random_play.sh). In the second kind of game one of them is a god who tries
 * the commands.
 */
#include "testutil.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "Common/protocol_codes.h"
#include "client_player.h"
#include "core/helper.h"
#include "core/world.h"
#include "game/commands/chat_command.h"
#include "game/items/item_data.h"
#include "random_play.h"
#include "world_rules.h"

namespace {

using random_play::Action;

constexpr int PLAYERS = 9;
constexpr int RACES[PLAYERS] = {CT_TEMPLAR_M,  CT_HARAKIM_M,     CT_MERCENARY_F, CT_SEYANDU_M,  CT_ARCHTEMPLAR_M,
                                CT_SORCERER_M, CT_ARCHHARAKIM_M, CT_WARRIOR_M,   CT_MERCENARY_M};

/* what they say, now and then with a name */
const char *const WORDS[] = {"hello",
                             "hi",
                             "bye",
                             "thanks",
                             "yes",
                             "no",
                             "help",
                             "quest",
                             "quests",
                             "buy",
                             "shop",
                             "repair",
                             "teach",
                             "join",
                             "who",
                             "where",
                             "what",
                             "riddle",
                             "follow",
                             "stop",
                             "wait",
                             "move",
                             "guard",
                             "attack",
                             "geronimo",
                             "transfer",
                             "spellignore",
                             "time",
                             "points",
                             "quiet",
                             "enter",
                             "leave",
                             "raise 20000 gold",
                             "I want gold",
                             "tell me a riddle",
                             "where is the bank"};
constexpr int WORD_COUNT = (int)std::size(WORDS);

/* what ends the game, or needs a connection of its own; and two that leave a player as nobody else can: lower may take
   more experience than there is, and infrared lasts only until the player's values are worked out again */
const char *const NOT_PLAYED[] = {"exit", "leave", "enter", "init", "kick", "password", "save", "lower", "infrared"};

class Everything {
  public:
    static constexpr const char *NAMES[PLAYERS] = {"Ann", "Bob", "Cat", "Dan", "Eve", "Fay", "Gus", "Hal", "Ida"};

    explicit Everything(unsigned seed, bool with_god = false) : dice_(seed), god_(with_god)
    {
        srandom(seed);
        game().clock.set_mode(Clock::Mode::simulated);
        game().visibility.init();
        game().riddles.init();
        game().pathfinder.init();
        game().item_pool.init();
        game().names.load_names();
        game().names.load_words();
        globals()->flags |= GF_LOOTING | GF_CLOSEENEMY;
        globals()->mdtime = roll(MD_DAY);
        game().populator.init_lights(); /* as the server does when it starts */
        for (int n = 0; n < PLAYERS; n++) {
            ears_.emplace_back(MAXPLAYER - 1 - n);
            const Character c = Character::create(RACES[n], 1);
            REQUIRE(c);
            players_.push_back(c);
            make_player_of(c, n);
        }
        for (const Character c : Character::all()) {
            if (c->used == USE_ACTIVE && !c.is_player()) {
                people_.push_back(c.nr());
            }
        }
        for (int n = 0; n < PLAYERS; n++) {
            const Character c = players_[(size_t)n];
            for (Character beside(pick(people_)); !c.place_about(beside->x, beside->y);) {
                beside = Character(pick(people_)); /* no room beside that one */
            }
            ears_[(size_t)n].attach(c.nr());
            ears_[(size_t)n].c.state = LoginState::normal;
        }
        for (int t = 0; t < 2; t++) {
            one_tick();
        }
        watch_.lines();
        odd_ = broken_rules();
    }

    Action idea()
    {
        const int who = roll(PLAYERS);
        const Character me = players_[(size_t)who];
        const auto by_me = [&](const std::string &verb, int b = 0) {
            return Action{.verb = verb, .a = somebody_near(me), .b = b};
        };
        const auto at = [&](const char *verb, Tile t) {
            return Action{.verb = verb, .a = t.x(), .b = t.y()};
        };
        Action a = pick(std::vector<std::function<Action()>>{
                [&] { return Action{.verb = "to person", .a = pick(people_)}; },
                [&] { return Action{.verb = "to person", .a = pick(people_)}; },
                [&] { return Action{.verb = "use thing", .a = some_thing(), .b = roll(2)}; },
                [&] { return Action{.verb = "use thing", .a = some_thing(), .b = roll(2)}; },
                [&] { return Action{.verb = "use thing", .a = some_thing(), .b = roll(2)}; },
                [&] { return Action{.verb = "use thing", .a = some_thing(), .b = roll(2)}; },
                [&] { return at("crowd", where_people_arrive()); },
                [&] { return at("use", something_near(me)); },
                [&] { return at("use", something_near(me)); },
                [&] { return at("use", something_near(me)); },
                [&] { return at("pickup", something_near(me)); },
                [&] { return Action{.verb = "gift", .a = some_template()}; },
                [&] { return Action{.verb = "gift", .a = some_template()}; },
                [&] { return Action{.verb = "gift", .a = some_template()}; },
                [&] { return Action{.verb = "use pack", .a = some_slot(me)}; },
                [&] { return Action{.verb = "use pack", .a = some_slot(me)}; },
                [&] { return Action{.verb = "use pack", .a = some_slot(me)}; },
                [&] { return Action{.verb = "use worn", .a = roll(MAXWORN)}; },
                [&] { return Action{.verb = "swap", .a = some_slot(me)}; },
                [&] { return Action{.verb = "wear", .a = roll(MAXWORN)}; },
                [&] { return Action{.verb = "wear", .a = roll(MAXWORN)}; },
                [&] { return Action{.verb = "purse", .a = 1 + roll(5000)}; },
                [&] { return Action{.verb = "drop", .a = me->x + roll(3) - 1, .b = me->y + roll(3) - 1}; },
                [&] { return by_me("give"); },
                [&] { return by_me("give"); },
                [&] { return by_me("give"); },
                [&] { return by_me("attack"); },
                [&] { return by_me("attack"); },
                [&] { return by_me("attack"); },
                [&] { return by_me("skill", roll(MAXSKILL)); },
                [&] { return by_me("skill", roll(MAXSKILL)); },
                [&] { return by_me("skill", roll(MAXSKILL)); },
                [&] { return by_me("skill", roll(MAXSKILL)); },
                [&] { return by_me("say", roll(WORD_COUNT)); },
                [&] { return by_me("say", roll(WORD_COUNT)); },
                [&] { return by_me("quest", roll(5 * 40)); },
                [&] { return by_me("shop", roll(MAXSHOP)); },
                [&] { return by_me("shop", roll(MAXSHOP)); },
                [&] { return Action{.verb = "depot", .a = roll(MAXDEPOT)}; },
                [&] { return Action{.verb = "walk", .a = me->x + roll(25) - 12, .b = me->y + roll(25) - 12}; },
                [&] { return Action{.verb = "walk", .a = me->x + roll(25) - 12, .b = me->y + roll(25) - 12}; },
                [&] { return Action{.verb = "stat", .a = roll(108), .b = 1 + roll(3)}; },
                [&] { return Action{.verb = "mode", .a = roll(3)}; },
                [&] { return by_me(some_command(), roll(3)); },
                [&] { return by_me("die"); },
        })();
        a.who = who;
        a.ticks = pick(std::vector<int>{0, 1, 5, 20, 60});
        if (god_ && roll(3)) { /* the first of them is the god, and tries a command */
            a = by_me(some_command(), roll(3));
            a.who = 0;
            a.a = somebody_near(players_[0]);
            a.ticks = pick(std::vector<int>{0, 1, 5, 20});
        }
        return a;
    }

    std::string play(const Action &a)
    {
        const Character me = players_[(size_t)a.who];

        if (me->used == USE_ACTIVE && !me.is_body()) {
            me->a_hp = std::max(me->a_hp, me->hp[ST_TOTAL] * 1000);
            do_it(a, me);
        }
        for (int t = 0;; t++) {
            const std::vector<std::string> said = watch_.lines();
            if (random_play::setting("PLAY_SHOW", 0)) {
                for (const std::string &line : said) {
                    fprintf(stderr, "    %s\n", line.c_str());
                }
            }
            if (const std::vector<std::string> repaired = repairs(said); !repaired.empty()) {
                return "the server repairs its world: " + repaired[0].substr(std::min<size_t>(19, repaired[0].size()));
            }
            if (t == a.ticks || t % TICKS == 0) {
                for (const std::string &broken : broken_rules(t == a.ticks)) {
                    if (std::find(odd_.begin(), odd_.end(), broken) == odd_.end()) {
                        return broken;
                    }
                }
            }
            if (t == a.ticks) {
                return "";
            }
            one_tick();
        }
    }

    static std::string at_the_end()
    {
        const std::vector<std::string> broken = broken_light();
        return broken.empty() ? "" : broken[0];
    }

  private:
    OpenWorld world_;
    LogWatch watch_;
    std::deque<Listener> ears_;
    std::vector<Character> players_;
    std::vector<int> people_;                               /* the NPCs at the start */
    std::map<int, std::map<int, std::vector<int>>> things_; /* by their driver, then their template */
    std::vector<std::string> odd_;                          /* what was broken before anybody did anything */
    std::mt19937 dice_;                                     /* the players' heads; the game has its own */
    bool god_;

    int roll(int n)
    {
        return (int)(dice_() % (unsigned)n);
    }
    template <class T> T pick(const std::vector<T> &all)
    {
        return all[(size_t)roll((int)all.size())];
    }

    /* what a player of some experience has */
    void make_player_of(Character c, int n)
    {
        c->flags |= CF_PLAYER;
        copy_text(c->name, NAMES[n]);
        copy_text(c->reference, NAMES[n]);
        const int raised = 10 + roll(60);
        for (int a = 0; a < MAXATTRIB; a++) {
            c->attrib[a][ST_BARE] = (unsigned char)std::min<int>(raised, c->attrib[a][ST_MAX]);
        }
        for (int k = 0; k < MAXSKILL; k++) {
            if (c->skill[k][ST_MAX]) {
                c->skill[k][ST_BARE] = (unsigned char)std::min<int>(raised, c->skill[k][ST_MAX]);
            }
        }
        for (unsigned short *pool : {c->hp, c->end, c->mana}) {
            pool[ST_BARE] = std::min<unsigned short>((unsigned short)(50 + raised * 5), pool[ST_MAX]);
        }
        c->hp[ST_BARE] = 900; /* they are thrown to the lions, and should live to do something */
        c->armor_bonus = 60;
        c->points = 100000;
        c->points_tot = 60000000; /* more than what he has raised is worth: a death takes some of it */
        c->gold = 100000;
        c->player.bank = 100000;
        c->a_hp = c->a_end = c->a_mana = 60000;
        c.set_temple(TEMPLE_OF_SKUA);
        if (god_ && n == 0) {
            c->flags |= CF_GOD | CF_IMP | CF_STAFF | CF_CREATOR | CF_GREATERGOD | CF_IMMORTAL;
        }
        c.update();
    }
    int somebody_near(Character me)
    {
        std::vector<int> all = {me.nr()};
        for (int x = std::max(1, me->x - 6); x < std::min(MAPX - 1, me->x + 7); x++) {
            for (int y = std::max(1, me->y - 6); y < std::min(MAPY - 1, me->y + 7); y++) {
                if (const int cn = (int)world.map[XY2M(x, y)].ch; cn && cn != me.nr()) {
                    all.insert(all.end(), 5, cn);
                }
            }
        }
        return pick(all);
    }
    /* a tile with a thing on it */
    Tile something_near(Character me)
    {
        std::vector<int> all = {me->x + me->y * MAPX};
        for (int x = std::max(1, me->x - 5); x < std::min(MAPX - 1, me->x + 6); x++) {
            for (int y = std::max(1, me->y - 5); y < std::min(MAPY - 1, me->y + 6); y++) {
                if (const Item it = Tile::at(x, y).item(); it && it->flags & (IF_USE | IF_TAKE)) {
                    all.insert(all.end(), 5, x + y * MAPX);
                }
            }
        }
        return Tile(pick(all));
    }
    /* one that can be used or stepped on, anywhere: each driver is as likely as the others, and each template of it; the
       ways to the labyrinth's keepers count as a driver of their own among the many teleports */
    int some_thing()
    {
        if (things_.empty()) {
            for (const Item it : Item::all()) {
                if (it->used == USE_ACTIVE && it->x && it->flags & (IF_USE | IF_STEPACTION)) {
                    const bool to_keeper = it->driver == IDR_TELEPORT && TeleportData(it).lab();
                    things_[to_keeper ? -1 : it->driver][it->temp].push_back(it.nr());
                }
            }
        }
        auto kind = things_.begin();
        std::advance(kind, roll((int)things_.size()));
        auto same = kind->second.begin();
        std::advance(same, roll((int)kind->second.size()));
        return pick(same->second);
    }
    Tile where_people_arrive()
    {
        const Character other = players_[(size_t)roll(PLAYERS)];
        const Place arrival[] = {TEMPLE_OF_SKUA,
                                 TEMPLE_OF_THE_PURPLE_ONE,
                                 STAFF_ROOM,
                                 {174, 166}, /* a keeper's room */
                                 {other->x, other->y}};
        const Place p = arrival[roll((int)std::size(arrival))];
        return Tile::at(p.x, p.y);
    }
    int some_template()
    {
        for (;;) {
            const ItemTemplate t(1 + roll(MAXTITEM - 1));
            if (t->used && t->flags & IF_TAKE) {
                return t.nr();
            }
        }
    }
    std::string some_command()
    {
        const std::string word = chat_commands()[(size_t)roll((int)chat_commands().size())]->name;

        return std::find(std::begin(NOT_PLAYED), std::end(NOT_PLAYED), word) == std::end(NOT_PLAYED) ? "#" + word
                                                                                                     : "#help";
    }
    int some_slot(Character me)
    {
        std::vector<int> all = {roll(MAXINV)};
        for (int n = 0; n < MAXINV; n++) {
            if (me->item[n]) {
                all.insert(all.end(), 3, n);
            }
        }
        return pick(all);
    }
    /* onto a free tile next to that one, else somewhere about */
    static void go_beside(Character me, int x, int y)
    {
        if (!SANEXY(x - 1, y - 1) || !SANEXY(x + 1, y + 1) || abs(me->x - x) + abs(me->y - y) == 1) {
            return;
        }
        for (const auto &[dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const Tile t = Tile::at(x + dx, y + dy);
            if (!t->ch && !t->to_ch && !t.has(MF_MOVEBLOCK) && !(t.item() && t.item().has(IF_MOVEBLOCK))) {
                me.transfer_to(x + dx, y + dy);
                return;
            }
        }
    }
    void do_it(const Action &a, Character me)
    {
        const auto send = [&](const merc_Envelope &e) {
            run_envelope(ears_[(size_t)a.who].c, e);
        };
        const auto say = [&](const std::string &text) {
            send(ask_say(text));
        };
        const auto beside = [&](int cn) {
            if (Character(cn) != me && world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & CF_BODY)) {
                go_beside(me, world.chars[cn].x, world.chars[cn].y);
            }
        };
        const auto name = [&](int cn) {
            return std::string(world.chars[cn].name);
        };
        const std::map<std::string, std::function<void()>> verbs = {
                {"to person", [&] { beside(a.a); }},
                {"use thing", /* once more, too: some have to be opened or lit first */
                 [&] {
                     const struct item &it = world.items[a.a];
                     for (int again = 0; again <= a.b && it.used == USE_ACTIVE && it.x; again++) {
                         for (int t = 0; again && t < 20; t++) {
                             one_tick();
                         }
                         if (me->used != USE_ACTIVE) { /* he went on into a tavern, and is not in the game any more */
                             return;
                         }
                         go_beside(me, it.x, it.y);
                         send(ask_use(it.x, it.y));
                     }
                 }},
                {"crowd", /* no room where somebody who comes there is put (place_about); who is there already has some */
                 [&] {
                     for (int x = std::max(1, a.a - 5); x < std::min(MAPX - 1, a.a + 6); x++) {
                         for (int y = std::max(1, a.b - 5); y < std::min(MAPY - 1, a.b + 6); y++) {
                             const bool room = std::any_of(players_.begin(), players_.end(), [&](Character c) {
                                 return abs(c->x - x) <= 2 && abs(c->y - y) <= 2;
                             });
                             if (!room) {
                                 world.map[XY2M(x, y)].flags |= MF_MOVEBLOCK;
                             }
                         }
                     }
                     game().visibility.reset_go(a.a, a.b);
                 }},
                {"use",
                 [&] {
                     go_beside(me, a.a, a.b);
                     send(ask_use((unsigned)a.a, (unsigned)a.b));
                 }},
                {"pickup",
                 [&] {
                     go_beside(me, a.a, a.b);
                     send(ask_pickup((unsigned)a.a, (unsigned)a.b));
                 }},
                {"gift", /* into his hand, what was there into the backpack */
                 [&] {
                     for (int n = 0; n < MAXINV && !me.hand().empty(); n++) {
                         if (!me->item[n]) {
                             send(ask_inv((int)InvAction::BackpackSwap, n));
                         }
                     }
                     if (me.hand().empty()) {
                         if (const Item it = Item::create(a.a)) {
                             it->carried = (unsigned short)me.nr();
                             me.hand().hold(it);
                         }
                     }
                 }},
                {"use pack", [&] { send(ask_inv((int)InvAction::BackpackUse, a.a)); }},
                {"use worn", [&] { send(ask_inv((int)InvAction::WornUse, a.a)); }},
                {"swap", [&] { send(ask_inv((int)InvAction::BackpackSwap, a.a)); }},
                {"wear", [&] { send(ask_inv((int)InvAction::WornSwap, a.a)); }},
                {"purse", [&] { send(ask_inv((int)InvAction::TakeMoney, a.a)); }},
                {"drop", [&] { send(ask_drop((unsigned)a.a, (unsigned)a.b)); }},
                {"give",
                 [&] {
                     beside(a.a);
                     send(ask_give(a.a));
                 }},
                {"attack",
                 [&] {
                     beside(a.a);
                     send(ask_attack(a.a));
                 }},
                {"skill",
                 [&] {
                     me->a_mana = me->mana[ST_TOTAL] * 1000;
                     send(ask_skill(a.b, a.a));
                 }},
                {"say",
                 [&] { say(a.a % 2 ? std::string(WORDS[a.b]) + ", " + name(a.a) : name(a.a) + " " + WORDS[a.b]); }},
                {"quest", [&] { send(ask_quest(a.b % 5, a.b / 5, a.a)); }},
                {"shop",
                 [&] {
                     beside(a.a);
                     send(ask_shop((unsigned)a.a, false, a.b));
                 }},
                {"depot", [&] { send(ask_shop((unsigned)me.nr(), true, a.a)); }},
                {"walk", [&] { send(ask_move((unsigned)a.a, (unsigned)a.b)); }},
                {"stat", [&] { send(ask_stat(a.a, a.b)); }},
                {"mode", [&] { send(ask_mode(a.a)); }},
                {"die", [&] { me.die(a.a == me.nr() ? Character() : Character(a.a)); }},
        };
        if (a.verb[0] == '#') { /* alone, with a name and a number, or with a character's number */
            const std::string arguments[] = {"", " " + name(a.a) + " " + std::to_string(a.a % 50),
                                             " " + std::to_string(a.a)};
            say(a.verb + arguments[a.b]);
        } else {
            verbs.at(a.verb)();
        }
    }
    void one_tick()
    {
        for (Listener &ear : ears_) {
            ear.c.lasttick = ear.c.lasttick2 = (unsigned)globals()->ticker;
            ear.c.rtick = ear.c.ltick;
        }
        game().step();
        for (Listener &ear : ears_) {
            messages(ear);
        }
    }
};

struct WithGod : Everything {
    explicit WithGod(unsigned seed) : Everything(seed, true)
    {}
};

} // namespace

TEST_CASE("random play in the shipped world: whatever players do, the world stays whole" * doctest::skip())
{
    random_play::games<Everything>(1, 150);
}

TEST_CASE("random play in the shipped world: whatever a god commands, the world stays whole" * doctest::skip())
{
    random_play::games<WithGod>(1, 150);
}
