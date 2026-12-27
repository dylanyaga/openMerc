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
 * Portals, teleports, scrolls, the labyrinth doors, ladders, the Seyan'Du
 * portal and explorer points (items/kinds/teleport.cpp, item_teleport.cpp),
 * each by what it does to the one who uses it, on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "Common/pictures.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int FAR_X = 600, FAR_Y = 600; /* plain ground, far from the arena */

bool said(Listener &l, const char *text)
{
    return all_told(l).find(text) != std::string::npos;
}

/* a user of the kind that can be told what happens to him */
struct Visitor {
    Listener ear{MAXPLAYER - 1};
    Character c;

    explicit Visitor(const CharSpec &spec = {}) : c(make_player(spec))
    {
        ear.attach(c.nr());
        told(ear);
    }
};

/* a portal of one driver, taken in hand-reach: used as carried, so it need not stand anywhere */
Item portal(int driver, int to_x, int to_y, unsigned long long flags = 0)
{
    Item it =
            make_item({.name = "portal", .flags = IF_USE | IF_USESPECIAL | flags, .driver = driver, .x = 10, .y = 10});

    TeleportData(it).set_x(to_x);
    TeleportData(it).set_y(to_y);
    return it;
}

void use(Character c, Item it)
{
    it.use(c, true);
}

int spell_count(Character c)
{
    int n = 0;

    for (auto [slot, it] : c.spells()) {
        (void)it;
        n++;
    }
    return n;
}

/* a scroll of the kinds a portal takes away on the way into the labyrinth */
void define_scroll(int temp)
{
    define_item_template(temp, {.name = "scroll", .flags = IF_TAKE});
}

} // namespace

TEST_CASE("teleports: using one puts the user on the destination")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT, FAR_X, FAR_Y);

    use(v.c, it);
    CHECK(v.c->x == FAR_X);
    CHECK(v.c->y == FAR_Y);
    CHECK(Tile::at(FAR_X, FAR_Y)->ch == (unsigned)v.c.nr());
}

TEST_CASE("teleports: one that is switched on by use does nothing the first time, when it is off")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT, FAR_X, FAR_Y, IF_USEACTIVATE);

    it->duration = 100;
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(it->active != 0); /* switched on instead */
    use(v.c, it);
    CHECK(v.c->x == FAR_X);
}

TEST_CASE("teleports: the labyrinth's way-out scrolls in the hand and the pack vanish, others stay, and a recall spell "
          "ends")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT, FAR_X, FAR_Y);

    define_scroll(IT_TAVERNSCROLL);
    define_scroll(IT_LAGSCROLL);
    Item in_hand = Item::create(IT_TAVERNSCROLL);
    Item in_pack = Item::create(IT_LAGSCROLL);
    Item keep = carry_item(v.c, Carried::pack, 7, {.name = "keepsake"});
    Item recall = carry_item(v.c, Carried::pack, 8, {.name = "recall"});

    recall->temp = SK_RECALL;
    v.c->item[8] = 0;
    v.c->spell[0] = (unsigned)recall.nr();
    in_hand->carried = (unsigned)v.c.nr();
    v.c.hand().hold(in_hand);
    in_pack->carried = (unsigned)v.c.nr();
    v.c->item[3] = (unsigned)in_pack.nr();
    use(v.c, it);
    CHECK(in_hand->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
    CHECK(in_pack->used == USE_EMPTY);
    CHECK(v.c->item[3] == 0);
    CHECK(keep->used == USE_ACTIVE);
    CHECK(recall->used == USE_EMPTY);
    CHECK(v.c->spell[0] == 0);
    CHECK(said(v.ear, "Your scroll vanished."));
}

TEST_CASE("magic portals: the way out of the labyrinth takes its scrolls and its items and sets home by who one is")
{
    struct Row {
        const char *who;
        unsigned int kindred;
        unsigned long long flags;
        int home_x, home_y;
    };
    const Row rows[] = {
            {"a mercenary", KIN_MERCENARY | KIN_MALE, 0, 512, 512},
            {"a purple one", KIN_MERCENARY | KIN_MALE | KIN_PURPLE, 0, 558, 542},
            {"a staff member", KIN_MERCENARY | KIN_MALE, CF_STAFF, 813, 165},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Visitor v({.flags = r.flags, .kindred = r.kindred});
        Item it = portal(IDR_TELEPORT3, FAR_X, FAR_Y);
        Item wet = carry_item(v.c, Carried::pack, 4, {.name = "labyrinth key", .flags = IF_TAKE | IF_LABYDESTROY});
        Item worn = carry_item(v.c, Carried::worn, WN_RHAND,
                               {.name = "labyrinth blade", .flags = IF_TAKE | IF_LABYDESTROY});
        Item kept = carry_item(v.c, Carried::pack, 5, {.name = "ring"});
        Item held = Item::create(carry_item(v.c, Carried::pack, 6, {.name = "held"}).nr());

        INFO(std::string(r.who));
        (void)held;
        use(v.c, it);
        CHECK(v.c->x == FAR_X);
        CHECK(wet->used == USE_EMPTY);
        CHECK(worn->used == USE_EMPTY);
        CHECK(kept->used == USE_ACTIVE);
        CHECK(v.c->temple_x == r.home_x);
        CHECK(v.c->temple_y == r.home_y);
        CHECK(v.c->tavern_x == r.home_x);
        CHECK(v.c->tavern_y == r.home_y);
    }
}

TEST_CASE("the labyrinth door: each solved part sends one on to the next, and sets home there")
{
    struct Row {
        int solved, x, y;
    };
    const Row rows[] = {{0, 300, 310}, {1, 320, 330}};

    for (const Row &r : rows) {
        BlankWorld w;
        Visitor v;
        Item it = portal(IDR_LABYRINTH, 0, 0);

        INFO(r.solved);
        game().tables.labyrinth = {{300, 310, 0}, {320, 330, 0}};
        v.c->player.gorge_solved = r.solved;
        use(v.c, it);
        CHECK(v.c->x == r.x);
        CHECK(v.c->y == r.y);
        CHECK(v.c->temple_x == r.x);
        CHECK(v.c->temple_y == r.y);
        CHECK(v.c->tavern_x == r.x);
        CHECK(v.c->tavern_y == r.y);
    }
}

TEST_CASE("the labyrinth door: one who has solved every part is turned away where he stands")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_LABYRINTH, 0, 0);

    game().tables.labyrinth = {{300, 310, 0}, {320, 330, 0}};
    v.c->player.gorge_solved = 2;
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(v.c->temple_x != ARENA_X);
    CHECK(said(v.ear, "You have already solved all existing parts of the labyrinth."));
}

TEST_CASE("the labyrinth door: the way-out scrolls vanish on the way in")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_LABYRINTH, 0, 0);

    define_scroll(IT_ARENASCROLL);
    Item scroll = Item::create(IT_ARENASCROLL);

    scroll->carried = (unsigned)v.c.nr();
    v.c->item[2] = (unsigned)scroll.nr();
    use(v.c, it);
    CHECK(scroll->used == USE_EMPTY);
    CHECK(v.c->item[2] == 0);
}

TEST_CASE("ladders: one lands at its own tile plus the offsets in its data")
{
    BlankWorld w;
    Visitor v;
    Item it = make_item({.name = "ladder",
                         .flags = IF_USE | IF_USESPECIAL,
                         .driver = IDR_LADDER,
                         .x = ARENA_X + 10,
                         .y = ARENA_Y + 10});

    LadderData(it).set_dx(7);
    LadderData(it).set_dy((unsigned)-3);
    it.use(v.c, false);
    CHECK(v.c->x == ARENA_X + 17);
    CHECK(v.c->y == ARENA_Y + 7);
}

TEST_CASE("the Seyan'Du portal: a mercenary becomes a Seyan'Du with his sword, and the labyrinth's items vanish")
{
    struct Row {
        const char *who;
        unsigned int kindred;
        int expected_template;
    };
    const Row rows[] = {
            {"a man", KIN_MERCENARY | KIN_MALE, CT_SEYANDU_M},
            {"a woman", KIN_MERCENARY | KIN_FEMALE, CT_SEYANDU_F},
    };

    for (const Row &r : rows) {
        BlankWorld w;

        define_char_template(CT_SEYANDU_M, {.name = "Seyan", .kindred = KIN_SEYAN_DU | KIN_MALE});
        define_char_template(CT_SEYANDU_F, {.name = "Seyan", .kindred = KIN_SEYAN_DU | KIN_FEMALE});
        define_item_template(IT_SEYANSWORD, {.name = "Seyan'Du sword", .flags = IF_TAKE});
        Visitor v({.name = "Hopeful", .kindred = r.kindred});
        Item it = portal(IDR_SEYANPORTAL, FAR_X, FAR_Y);

        INFO(std::string(r.who));
        use(v.c, it);
        CHECK(v.c->temp == r.expected_template);
        CHECK((v.c->kindred & KIN_SEYAN_DU) != 0u);
        CHECK(std::string(v.c->name) == "Hopeful");
        CHECK(v.c->x == FAR_X);
        CHECK(said(v.ear, "The Seyan'Du welcome you among their ranks, Hopeful!"));
        bool has_sword = false;

        for (auto [slot, item] : v.c.inventory()) {
            if (item->temp == IT_SEYANSWORD) {
                has_sword = true;
                CHECK(SeyanSwordData(item).owner() == (unsigned)v.c.nr());
            }
        }
        CHECK(has_sword);
    }
}

TEST_CASE("the Seyan'Du portal: a Seyan'Du is told so, gets no second sword, and still loses the labyrinth's items")
{
    BlankWorld w;

    define_item_template(IT_SEYANSWORD, {.name = "Seyan'Du sword", .flags = IF_TAKE});
    Visitor v({.kindred = KIN_SEYAN_DU | KIN_MALE});
    Item it = portal(IDR_SEYANPORTAL, FAR_X, FAR_Y);
    Item wet = carry_item(v.c, Carried::pack, 4, {.name = "labyrinth key", .flags = IF_TAKE | IF_LABYDESTROY});
    Item worn =
            carry_item(v.c, Carried::worn, WN_RHAND, {.name = "labyrinth blade", .flags = IF_TAKE | IF_LABYDESTROY});

    use(v.c, it);
    CHECK(said(v.ear, "You're already Seyan'Du, aren't you?"));
    CHECK(wet->used == USE_EMPTY);
    CHECK(worn->used == USE_EMPTY);
    CHECK(v.c->x == FAR_X);
    for (auto [slot, item] : v.c.inventory()) {
        CHECK(item->temp != IT_SEYANSWORD);
    }
}

TEST_CASE("explorer points: a new one gives luck and experience once, a second touch only recalls it")
{
    BlankWorld w;
    Visitor v({.name = "Explorer"});
    Item it =
            make_item({.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});

    ExploreData(it).set_flags(1, 0x10);
    ExploreData(it).set_exp(1000);
    v.c->points_tot = 100000;
    unsigned luck = (unsigned)v.c->luck;
    unsigned exp_before = v.c->points_tot;

    use(v.c, it);
    CHECK(said(v.ear, "You found a new exploration point!"));
    CHECK((v.c->player.explored[1] & 0x10) != 0u);
    CHECK((unsigned)v.c->luck == luck + 10);
    CHECK(v.c->points_tot > exp_before);
    CHECK(v.c->points_tot <= exp_before + 500 + 550); /* at most half plus the roll, then a tenth more */

    unsigned exp_after = v.c->points_tot;

    use(v.c, it);
    CHECK(said(v.ear, "Hmm. Seems somewhat familiar. You've been here before..."));
    CHECK((unsigned)v.c->luck == luck + 10);
    CHECK(v.c->points_tot == exp_after);
}

TEST_CASE("explorer points: a point that shares any bit with the explored ones is not new")
{
    BlankWorld w;
    Visitor v;
    Item it =
            make_item({.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});

    ExploreData(it).set_flags(3, 0x6);
    ExploreData(it).set_exp(1000);
    v.c->player.explored[3] = 0x2;
    use(v.c, it);
    CHECK(said(v.ear, "Hmm. Seems somewhat familiar."));
    CHECK(v.c->player.explored[3] == 0x2u);
}

TEST_CASE("explorer points: one without experience still counts, one without a number of its own does nothing")
{
    BlankWorld w;
    Visitor v;
    Item it =
            make_item({.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});
    const int luck = v.c->luck;

    use(v.c, it);
    CHECK(v.c->luck == luck);
    CHECK_FALSE(said(v.ear, "You found a new exploration point!"));

    ExploreData(it).set_flags(0, 1);
    v.c->points_tot = 100000;
    use(v.c, it);
    CHECK(said(v.ear, "You found a new exploration point!"));
    CHECK(v.c->luck == luck + 10);
    CHECK(v.c->points_tot == 100000);
}

TEST_CASE("teleport scrolls: reading one gives a recall spell to its place, for three minutes")
{
    BlankWorld w;
    Visitor v;

    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Item scroll = make_item(
            {.name = "scroll", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_TELEPORTSCROLL, .x = 10, .y = 10});

    TeleScrollData(scroll).set_x(FAR_X);
    TeleScrollData(scroll).set_y(FAR_Y);
    scroll->power = 33;
    use(v.c, scroll);
    Item spell;

    for (auto [slot, it] : v.c.spells()) {
        spell = it;
    }
    REQUIRE(spell);
    CHECK(std::string(spell->name) == "Teleport");
    CHECK(spell->temp == SK_RECALL);
    CHECK(spell->power == 33u);
    CHECK(spell->sprite[1] == game().sprites.number(Picture::recall));
    CHECK(spell->active == 180u);
    CHECK(spell->duration == 180u);
    CHECK(RecallData(spell).x() == (unsigned)FAR_X);
    CHECK(RecallData(spell).y() == (unsigned)FAR_Y);
}

TEST_CASE("teleport scrolls: where magic is forbidden the scroll is refused")
{
    BlankWorld w;
    Visitor v;

    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Item scroll = make_item(
            {.name = "scroll", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_TELEPORTSCROLL, .x = 10, .y = 10});

    Tile::at(ARENA_X, ARENA_Y)->flags |= MF_NOMAGIC;
    v.c.recompute(); /* he feels his magic fail */
    use(v.c, scroll);
    CHECK(said(v.ear, "Magical interference neutralised the Teleport's effect."));
    for (auto [slot, it] : v.c.spells()) {
        FAIL("no spell expected: " << it->name);
    }
}

TEST_CASE("lag scrolls: one older than four minutes is refused, one at four minutes is taken")
{
    BlankWorld w;
    Visitor v;

    define_item_template(IT_BLANK, {.name = "blank", .flags = IF_TAKE});
    Item scroll = make_item(
            {.name = "lag scroll", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_TELEPORTSCROLL, .x = 10, .y = 10});

    globals()->ticker = 100000;
    TeleScrollData(scroll).set_x(FAR_X);
    TeleScrollData(scroll).set_y(FAR_Y);
    TeleScrollData(scroll).set_lagtime(100000 - minutes(4) - 1);
    use(v.c, scroll);
    CHECK(said(v.ear, "this lag scroll was too old"));
    CHECK(spell_count(v.c) == 0);
    TeleScrollData(scroll).set_lagtime(100000 - minutes(4));
    use(v.c, scroll);
    CHECK(spell_count(v.c) == 1);
}

TEST_CASE("lab keepers: a part nobody guards, or one there is not, sends its user nowhere")
{
    for (int part : {1, 2}) {
        BlankWorld w;
        Visitor v;
        Item it = portal(IDR_TELEPORT, 0, 0);

        INFO(part);
        game().tables.labyrinth = {{300, 310, 0}};
        TeleportData(it).set_lab(part);
        use(v.c, it);
        CHECK(v.c->x == ARENA_X);
        CHECK(said(v.ear, "could not determine which enemy"));
    }
}

TEST_CASE("lab keepers: a portal that leads to a lab part puts one keeper in the room and the user next to it")
{
    struct Row {
        int part, tmpl;
    };
    const Row rows[] = {{1, 137}, {2, 156}};

    for (const Row &r : rows) {
        BlankWorld w;

        game().tables.labyrinth = {{300, 310, 137}, {320, 330, 156}};
        define_char_template(r.tmpl, {.name = "Keeper", .flags = CF_RESPAWN, .special = 0});
        Visitor v;
        /* what the keeper is made with: he goes for others and walks about */
        world.char_templates[r.tmpl].npc.fight_mode = 1;
        world.char_templates[r.tmpl].npc_state.frustration = 9;
        world.char_templates[r.tmpl].npc.attack_groups[0] = 5;
        world.char_templates[r.tmpl].npc_state.enemies[0] = 4000;
        world.char_templates[r.tmpl].any.group = 9;
        Item it = portal(IDR_TELEPORT, 0, 0);

        INFO(r.part);
        TeleportData(it).set_lab(r.part);
        TeleportData(it).set_labexp(777);
        use(v.c, it);
        CHECK(v.c->x == 174);
        CHECK(v.c->y == 166);
        int keeper = Tile::at(174, 172)->ch;

        REQUIRE(keeper != 0);
        Character k(keeper);

        CHECK(k->temp == r.tmpl);
        CHECK(k.has(CF_LABKEEPER));
        CHECK(k.has(CF_NOSLEEP));
        CHECK_FALSE(k.has(CF_RESPAWN));
        CHECK(k->npc_state.lab_player == v.c.nr());
        CHECK(k->npc_state.lab_number == r.part);
        CHECK(k->npc_state.lab_exp == 777);
        CHECK(k->npc.die_at == globals()->ticker + minutes(5));
        CHECK(k->npc_state.frustration == 0);
        CHECK(k->npc.attack_groups[0] == 0);
        CHECK(k->npc.fight_mode == 0);
        /* his only enemy is the one who came */
        REQUIRE(k.as_npc());
        CHECK(k.as_npc().has_enemy(v.c));
        CHECK(k->npc_state.enemies[0] != 4000);
    }
}

TEST_CASE("lab keepers: nothing happens when another player is in the room, or the part is unknown")
{
    BlankWorld w;

    game().tables.labyrinth = {{300, 310, 137}};
    define_char_template(137, {.name = "Keeper"});
    Visitor v;
    Character other = make_player({.name = "Other", .x = 170, .y = 165});
    Item it = portal(IDR_TELEPORT, 0, 0);

    TeleportData(it).set_lab(1);
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(said(v.ear, "Sorry, the area is still busy. Other is there."));

    game().map.remove(other);
    TeleportData(it).set_lab(11);
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(said(v.ear, "Sorry, could not determine which enemy to send you."));
}

TEST_CASE("lab keepers: a keeper that cannot be placed is thrown away and the user stays")
{
    BlankWorld w;

    game().tables.labyrinth = {{300, 310, 137}};
    define_char_template(137, {.name = "Keeper"});
    Visitor v;
    const Character squatter = make_npc({.name = "Squatter", .x = 174, .y = 172});
    Item it = portal(IDR_TELEPORT, 0, 0);
    TeleportData(it).set_lab(1);
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(said(v.ear, "Sorry, could not place your enemy."));
    for (Character c : Character::all()) {
        const bool was_here = c == v.c || c == squatter;

        CHECK(was_here); /* no keeper is left over */
    }
}

TEST_CASE("lab keepers: with no room for the user beside the keeper the keeper goes again and the user stays")
{
    BlankWorld w;

    game().tables.labyrinth = {{300, 310, 137}};
    define_char_template(137, {.name = "Keeper"});
    Visitor v;
    Item it = portal(IDR_TELEPORT, 0, 0);

    /* rock all around where he would appear, and not under the keeper */
    for (int y = 150; y < 171; y++) {
        for (int x = 160; x < 190; x++) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
    }
    TeleportData(it).set_lab(1);
    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(v.c->y == ARENA_Y);
    CHECK(said(v.ear, "Sorry, could not transfer you to your enemy."));
    for (Character c : Character::all()) {
        CHECK(c == v.c);
    }
    CHECK(Tile::at(174, 172)->ch == 0u);
}

TEST_CASE("lab keepers: killing the keeper finishes the part, once, and brings the killer's companion back with him")
{
    BlankWorld w;
    Visitor v;
    Character keeper = make_npc({.name = "Keeper", .x = 174, .y = 172});

    keeper->npc_state.lab_player = (unsigned short)v.c.nr();
    keeper->npc_state.lab_number = 3;
    keeper->npc_state.lab_exp = 5000;
    v.c->points_tot = 100000;
    v.c->player.gorge_solved = 2;
    v.c.use_labtransfer2(keeper);
    CHECK(v.c->player.gorge_solved == 3);
    CHECK(v.c->points_tot > 100000u);
    CHECK(v.c->x == 512);
    CHECK(v.c->temple_x == v.c->x);
    CHECK(said(v.ear, "You have solved the 3rd part of the Labyrinth."));

    /* the same part again gives nothing more */
    unsigned exp = v.c->points_tot;

    v.c.use_labtransfer2(keeper);
    CHECK(v.c->points_tot == exp);
}

TEST_CASE("lab keepers: a kill by someone else does not count")
{
    BlankWorld w;
    Visitor v;
    Character stranger = make_player({.name = "Stranger", .x = ARENA_X + 4});
    Character keeper = make_npc({.name = "Keeper", .x = 174, .y = 172});

    keeper->npc_state.lab_player = (unsigned short)v.c.nr();
    keeper->npc_state.lab_number = 3;
    stranger.use_labtransfer2(keeper);
    CHECK(stranger->player.gorge_solved == 0);
    CHECK(stranger->x == ARENA_X + 4);
}

TEST_CASE("magic portals: scrolls in the hand and the pack and a recall spell go, and a scroll in the hand is not what "
          "a labyrinth item is")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT3, FAR_X, FAR_Y);

    define_scroll(IT_INNSCROLL);
    define_scroll(IT_GORNSCROLL);
    Item in_hand = Item::create(IT_INNSCROLL);
    Item in_pack = Item::create(IT_GORNSCROLL);
    Item held_destroyable = carry_item(v.c, Carried::pack, 9, {.name = "key", .flags = IF_TAKE | IF_LABYDESTROY});
    Item recall = carry_item(v.c, Carried::pack, 8, {.name = "recall"});

    recall->temp = SK_RECALL;
    v.c->item[8] = 0;
    v.c->spell[0] = (unsigned)recall.nr();
    in_hand->carried = (unsigned)v.c.nr();
    v.c.hand().hold(in_hand);
    in_pack->carried = (unsigned)v.c.nr();
    v.c->item[3] = (unsigned)in_pack.nr();
    use(v.c, it);
    CHECK(in_hand->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
    CHECK(in_pack->used == USE_EMPTY);
    CHECK(recall->used == USE_EMPTY);
    CHECK(held_destroyable->used == USE_EMPTY);
    CHECK(said(v.ear, "Your scroll vanished."));
    CHECK(v.c->x == FAR_X);
}

TEST_CASE("magic portals: an item in the hand that the labyrinth destroys goes after the move")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT3, FAR_X, FAR_Y);
    Item key = carry_item(v.c, Carried::hand, 0, {.name = "labyrinth key", .flags = IF_TAKE | IF_LABYDESTROY});

    use(v.c, it);
    CHECK(key->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
}

TEST_CASE("magic portals: one that is switched on by use does nothing while it is off")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_TELEPORT3, FAR_X, FAR_Y, IF_USEACTIVATE);

    use(v.c, it);
    CHECK(v.c->x == ARENA_X);
    CHECK(v.c->temple_x != 512);
}

TEST_CASE("the labyrinth door: a way-out scroll in the hand vanishes on the way in")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_LABYRINTH, 0, 0);

    define_scroll(IT_FORESTSCROLL);
    Item scroll = Item::create(IT_FORESTSCROLL);

    scroll->carried = (unsigned)v.c.nr();
    v.c.hand().hold(scroll);
    use(v.c, it);
    CHECK(scroll->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
}

TEST_CASE("the Seyan'Du portal: a labyrinth item in the hand vanishes too")
{
    BlankWorld w;

    define_item_template(IT_SEYANSWORD, {.name = "Seyan'Du sword", .flags = IF_TAKE});
    Visitor v({.kindred = KIN_SEYAN_DU | KIN_MALE});
    Item it = portal(IDR_SEYANPORTAL, FAR_X, FAR_Y);
    Item key = carry_item(v.c, Carried::hand, 0, {.name = "labyrinth key", .flags = IF_TAKE | IF_LABYDESTROY});

    use(v.c, it);
    CHECK(key->used == USE_EMPTY);
    CHECK(v.c.hand().empty());
}

TEST_CASE("the labyrinth door: a recall spell ends on the way in")
{
    BlankWorld w;
    Visitor v;
    Item it = portal(IDR_LABYRINTH, 0, 0);
    Item recall = carry_item(v.c, Carried::pack, 8, {.name = "recall"});

    recall->temp = SK_RECALL;
    v.c->item[8] = 0;
    v.c->spell[0] = (unsigned)recall.nr();
    use(v.c, it);
    CHECK(recall->used == USE_EMPTY);
    CHECK(v.c->spell[0] == 0u);
}

TEST_CASE("the Seyan'Du portal: a purple one stays purple and keeps the purple home")
{
    BlankWorld w;

    define_char_template(CT_SEYANDU_M, {.name = "Seyan", .kindred = KIN_SEYAN_DU | KIN_MALE});
    define_item_template(IT_SEYANSWORD, {.name = "Seyan'Du sword", .flags = IF_TAKE});
    Visitor v({.kindred = KIN_MERCENARY | KIN_MALE | KIN_PURPLE});
    Item it = portal(IDR_SEYANPORTAL, FAR_X, FAR_Y);

    use(v.c, it);
    CHECK((v.c->kindred & KIN_PURPLE) != 0u);
    CHECK((v.c->kindred & KIN_SEYAN_DU) != 0u);
}

TEST_CASE("explorer points: each of the four flag words marks only its own explored word")
{
    for (int word = 0; word < 4; word++) {
        BlankWorld w;
        Visitor v;
        Item it = make_item(
                {.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});

        INFO(word);
        ExploreData(it).set_flags(word, 0x20);
        ExploreData(it).set_exp(100);
        v.c->points_tot = 10000;
        use(v.c, it);
        for (int n = 0; n < 4; n++) {
            CHECK(v.c->player.explored[n] == (n == word ? 0x20u : 0u));
        }
        /* and only that word counts as having been here */
        use(v.c, it);
        CHECK(said(v.ear, "You've been here before"));
    }
}

TEST_CASE("explorer points: the experience is half the point's plus a roll, at most a tenth of the finder's, and a "
          "little "
          "more")
{
    struct Row {
        unsigned exp, points, least, most;
    };
    /* half of 10 and a roll below 10 is 5 to 14, and with 10 or more another roll of up to a tenth; one who has 1000
       gets no more than 100 and up to a tenth of that */
    for (const Row &r : {Row{10, 1000000, 5, 15}, Row{1000, 1000, 100, 110}}) {
        BlankWorld w;
        Visitor v;
        Item it = make_item(
                {.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});
        unsigned least = ~0u, most = 0;

        INFO("a point of ", r.exp);
        ExploreData(it).set_flags(0, 1);
        ExploreData(it).set_exp(r.exp);
        for (unsigned seed = 1; seed <= 500; seed++) {
            v.c->player.explored[0] = 0;
            v.c->points_tot = r.points;
            srandom(seed);
            use(v.c, it);
            const unsigned gain = v.c->points_tot - r.points;

            least = std::min(least, gain);
            most = std::max(most, gain);
        }
        all_told(v.ear);
        CHECK(least == r.least);
        CHECK(most == r.most);
    }
}

TEST_CASE("explorer points: the warning is given below fifty and below seventy percent, not at them")
{
    struct Row {
        unsigned points;
        const char *warning; /* nullptr: none */
    };
    const Row rows[] = {{490, "too early in your career"},
                        {500, "a bit early in your career"},
                        {690, "a bit early in your career"},
                        {700, nullptr}};

    for (const Row &r : rows) {
        BlankWorld w;
        Visitor v;
        Item it = make_item(
                {.name = "pole", .flags = IF_USE | IF_USESPECIAL, .driver = IDR_EXPLORERPOINT, .x = 10, .y = 10});

        ExploreData(it).set_exp(99); /* 99 + 1 = 100: the percent is the tenth of the points */
        v.c->points_tot = r.points;
        it.describe_to(v.c);
        const std::string text = all_told(v.ear);

        INFO(r.points);
        if (r.warning) {
            CHECK(text.find(r.warning) != std::string::npos);
            if (std::string(r.warning).rfind("too", 0) == 0) {
                CHECK(text.find("a bit early") == std::string::npos);
            }
        } else {
            CHECK(text.find("career") == std::string::npos);
        }
    }
}

TEST_CASE("portals: what they take from the pack, the worn items and the spells goes from its slot, and a plain item "
          "in the hand stays")
{
    for (int driver : {(int)IDR_TELEPORT, (int)IDR_TELEPORT3, (int)IDR_SEYANPORTAL}) {
        BlankWorld w;

        define_item_template(IT_SEYANSWORD, {.name = "Seyan'Du sword", .flags = IF_TAKE});
        define_scroll(IT_INNSCROLL);
        Visitor v({.kindred = KIN_SEYAN_DU | KIN_MALE});
        Item it = portal(driver, FAR_X, FAR_Y);
        Item plain = carry_item(v.c, Carried::hand, 0, {.name = "plain"});
        Item scroll = Item::create(IT_INNSCROLL);
        Item doomed = carry_item(v.c, Carried::pack, 6, {.name = "doomed", .flags = IF_TAKE | IF_LABYDESTROY});
        Item worn = carry_item(v.c, Carried::worn, WN_BODY, {.name = "worn doomed", .flags = IF_TAKE | IF_LABYDESTROY});
        Item recall = carry_item(v.c, Carried::pack, 8, {.name = "recall"});

        INFO(driver);
        scroll->carried = (unsigned)v.c.nr();
        v.c->item[5] = (unsigned)scroll.nr();
        recall->temp = SK_RECALL;
        v.c->item[8] = 0;
        v.c->spell[2] = (unsigned)recall.nr();
        use(v.c, it);
        CHECK(plain->used == USE_ACTIVE);
        CHECK(v.c.hand().holds(plain));
        if (driver != IDR_SEYANPORTAL) {
            CHECK(scroll->used == USE_EMPTY);
            CHECK(v.c->item[5] == 0u);
            CHECK(v.c->spell[2] == 0u);
        }
        if (driver != IDR_TELEPORT) {
            CHECK(doomed->used == USE_EMPTY);
            CHECK(v.c->item[6] == 0u);
            CHECK(worn->used == USE_EMPTY);
            CHECK(v.c->worn[WN_BODY] == 0u);
        }
    }
}
