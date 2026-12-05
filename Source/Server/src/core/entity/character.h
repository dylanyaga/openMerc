/*
 * Character: a handle on a character record (game_world().chars, struct
 * character in data.h). See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHARACTER_H
#define OPENMERC_ENTITY_CHARACTER_H

#include "core/data.h"
#include "core/numbers.h"
#include "core/entity/ids.h"
#include "core/entity/templates.h"
#include "core/ranks.h"
#include "core/entity/ranges.h"

class Item;
class Player;
class Npc;
class Corpse;
struct Connection;

class Character;
/* the item arrays a character's slot ranges go over (ranges.h) */
struct InventoryArray {
    static constexpr int size = MAXINV;
    static unsigned int get(const struct character &r, int n)
    {
        return r.item[n];
    }
};
struct WornArray {
    static constexpr int size = MAXWORN;
    static unsigned int get(const struct character &r, int n)
    {
        return r.worn[n];
    }
};
struct DepotArray {
    static constexpr int size = MAXDEPOT;
    static unsigned int get(const struct character &r, int n)
    {
        return r.depot[n];
    }
};
struct SpellArray {
    static constexpr int size = MAXSPELL;
    static unsigned int get(const struct character &r, int n)
    {
        return r.spell[n];
    }
};

class Character {
  public:
    /* every character in use (used != USE_EMPTY), from 1 in index order */
    static UsedRange<Character, MAXCHARS> all()
    {
        return {};
    }
    /* the filled slots, as {slot, Item} (core/entity/item.h) */
    SlotRange<Character, Item, InventoryArray> inventory() const;
    SlotRange<Character, Item, WornArray> worn() const;
    SlotRange<Character, Item, SpellArray> spells() const;
    SlotRange<Character, Item, DepotArray> depot() const;

    constexpr Character() = default;
    constexpr explicit Character(CharId id) : id_(id)
    {}
    constexpr explicit Character(int cn) : id_(cn)
    {}

    constexpr CharId id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    } /* someone (not checked: sane()) */

    /* the record (unchecked: test sane() first where the number may be bad) */
    struct character &rec() const
    {
        return game_world().chars[id_.value];
    }
    struct character *operator->() const
    {
        return &game_world().chars[id_.value];
    }

    /* number and state */
    constexpr bool sane() const
    {
        return id_.sane();
    }
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool active() const
    {
        return sane() && rec().used == USE_ACTIVE;
    } /* IS_ACTIVECHAR */
    bool living() const
    {
        return sane() && rec().used != USE_EMPTY;
    } /* IS_LIVINGCHAR */
    bool sane_used() const
    {
        return sane() && used();
    }

    /* flags */
    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    bool is_player() const
    {
        return has(CF_PLAYER);
    }
    bool is_staff() const
    {
        return has(CF_STAFF);
    }
    bool is_god() const
    {
        return has(CF_GOD);
    }
    bool is_imp() const
    {
        return has(CF_IMP);
    }
    bool is_usurp() const
    {
        return has(CF_USURP);
    }
    bool is_qm() const
    {
        return has(CF_IMP | CF_USURP);
    }
    bool is_ccp() const
    {
        return has(CF_CCP);
    }
    bool is_building() const
    {
        return has(CF_BUILDMODE);
    }
    bool is_invisible() const
    {
        return has(CF_INVISIBLE);
    }
    bool is_ignoring_spells() const
    {
        return has(CF_SPELLIGNORE);
    }
    bool is_body() const
    {
        return has(CF_BODY);
    }

    /* kind: an empty handle unless it is one (core/entity/player.h) */
    Player as_player() const;
    Npc as_npc() const;
    Corpse as_corpse() const;

    /* kindred */
    bool is_purple() const
    {
        return (rec().kindred & KIN_PURPLE) != 0;
    }
    bool is_female() const
    {
        return (rec().kindred & KIN_FEMALE) != 0;
    }
    bool is_companion() const
    {
        return sane() && rec().temp == CT_COMPANION;
    } /* checks the number */
    CharTemplate tmpl() const
    {
        return CharTemplate((int)rec().temp);
    } /* the template it was made from */

    /* data[] slots (chardata.h names); the records are packed, so no references */
    int data(int slot) const
    {
        return rec().data[slot];
    }
    void set_data(int slot, int v) const
    {
        rec().data[slot] = v;
    }
    int group() const
    {
        return rec().data[CHD_GROUP];
    }
    Character master() const
    {
        return Character(rec().data[CHD_MASTER]);
    } /* NPCs */
    Character companion() const
    {
        return Character(rec().data[CHD_COMPANION]);
    } /* players */

    /* the item in the hand (citem): none when empty or when it is money
       (bit 31 set, the amount below it); core/entity/item.h */
    Item held_item() const;

    /* place */
    int x() const
    {
        return rec().x;
    }
    int y() const
    {
        return rec().y;
    }
    int pos() const
    {
        return rec().x + rec().y * MAPX;
    } /* CHPOSM */

    /* rank (core/ranks.h) */
    int rank() const
    {
        return Ranks::rank_of(rec().points_tot);
    } /* from points_tot */
    int rank_diff(Character co) const
    {
        return co.rank() - rank();
    } /* how many ranks co is above (negative: below) */
    int abs_rank_diff(Character co) const
    {
        int rd = rank_diff(co);
        return rd < 0 ? -rd : rd;
    }
    bool in_attack_range(Character co) const
    {
        return abs_rank_diff(co) <= ATTACK_RANGE;
    }
    bool in_group_range(Character co) const
    {
        return abs_rank_diff(co) <= GROUP_RANGE;
    }
    /* <exp> scaled for this character earning it from someone of rank
	   <other_rank> / from co (was scale_exps2 / scale_exps) */
    int scale_exp(int other_rank, int exp) const
    {
        return Ranks::scale_exp(rank(), other_rank, exp);
    }
    int scale_exp(Character co, int exp) const
    {
        return scale_exp(co.rank(), exp);
    }

    /* a number that tells this character from one that later gets the same
	   number: its name and passwords folded (the map's ch_id, NPCs' enemy
	   lists; was char_id; core/helper.cpp) */
    int identity() const;
    /* kills of monster class val, counted (val > 0) or asked (was killed_class; game/combat.cpp) */
    int killed_class(int val) const;
    /* a Labyrinth part's gatekeeper is fought: one at a time (was use_labtransfer / use_labtransfer2;
       game/items/item_teleport.cpp) */
    int use_labtransfer(int nr, int exp) const;
    void use_labtransfer2(Character co) const;
    /* a player's line checked for bad words: warning, then shut up (was player_analyser; game/do.cpp) */
    void player_analyser(char *text) const;
    /* #time: the game's date and time of day (was show_time; game/commands.cpp) */
    void show_time() const;
    /* #effect: the world's effects listed (was effectlist; game/commands.cpp) */
    void effectlist() const;
    /* out of build mode, if in it: the build inventory emptied, the god's own
       items back from the holder, the holder removed (was god_build_stop;
       game/build.cpp) */
    void leave_build_mode() const;
    /* a god's slap (by: the god, or none): -5000 hp/end/mana above 10000,
       the messages and the chlog line (was the end of god_slap; game/combat.cpp) */
    void slap(Character by) const;
    /* where it is: "In the ..., at ..." (verbose) or the area names, from
       game/area.cpp's table; a static buffer (was get_area) */
    char *area_name(int verbose) const;
    /* remember a login address: its net (the first three bytes) moves to
       the front of the net list (data 80-88, CHD_NET1ST first; one already
       there leaves its place, else the last drops off) (game/login_flow.cpp;
       was char_add_net) */
    void add_net(unsigned int net) const;

    /* messages (game/messages.cpp) */
    /* tell this character: printf-formatted text in a font (0 red, 1
	   yellow, 2 green, 3 blue); only players (and lord guards, who have no
	   connection) are told (was do_char_log) */
    void log(int font, const char *format, ...) const __attribute__((format(printf, 3, 4)));
    /* send <text> to its connection as SV_LOG packets of 15 bytes, the last
	   one padded with zeros; a link to a connection that belongs to someone
	   else is dropped (was do_log) */
    void log_text(int font, const char *text) const;
    /* a # command it typed (the line after the #): looked up in game/commands.cpp's
       table (was do_command) */
    void command(char *line) const;
    /* whether other ignores it (its ignore lists; flag set: only the
       ignore-everything list) (was do_is_ignore) */
    int ignored_by(Character other, int flag) const;
    /* an NT_ note: a stunned character hears nothing, an NPC's brain
       reacts, else it fights back when hit or missed (was do_notify_char
       and driver_msg) */
    void notify(int type, int dat1, int dat2, int dat3, int dat4) const;
    /* the notes by type (NpcBrain's on_* handlers say what each means) */
    void notice_got_hit(Character attacker, int damage) const
    {
        notify(NT_GOTHIT, attacker.nr(), damage, 0, 0);
    }
    void notice_got_miss(Character attacker) const
    {
        notify(NT_GOTMISS, attacker.nr(), 0, 0, 0);
    }
    void notice_did_hit(Character victim, int damage) const
    {
        notify(NT_DIDHIT, victim.nr(), damage, 0, 0);
    }
    void notice_did_miss(Character victim) const
    {
        notify(NT_DIDMISS, victim.nr(), 0, 0, 0);
    }
    void notice_did_kill(Character victim) const
    {
        notify(NT_DIDKILL, victim.nr(), 0, 0, 0);
    }
    void notice_got_exp(int exp) const
    {
        notify(NT_GOTEXP, exp, 0, 0, 0);
    }
    void notice_give(Character giver, int in, int money) const
    {
        notify(NT_GIVE, giver.nr(), in, money, 0);
    }
    void notice_died(Character killer) const
    {
        notify(NT_DIED, killer.nr(), 0, 0, 0);
    }
    /* an NPC hears speaker say text and may answer (game/npc/conversation.cpp,
       class Conversation; was npc_hear) */
    void hear(Character speaker, const char *text) const;
    /* an NPC calls for help with its NPD_SHOUTCODE (an NT_SHOUT note with
	   the code and where it stands): to the three nearest NPCs with that
	   NPD_HELPCODE when the code is 3, else to all of them (was
	   do_npc_shout; costly: it looks at every character) */
    void call_for_help() const;
    /* a player (or a usurper) leaves the game, from connection nr (0: any),
       for reason LO_*: an F12 exit is punished, it leaves the map, gets a lag
       scroll where that applies, its state is reset and it is saved
       (game/login_flow.cpp; the connection's part is LoginFlow::log_out).
       Nothing for character 0 or one that isn't a player there. */
    void log_out(int nr, int reason) const;

    /* saying and other things players do by command (game/do.cpp) */
    /* say text aloud: the say count, the creator password, Skua!/Purple!,
       |client log lines, # and / commands, under water "Blub!", faked
       "Name: \"" lines slapped, lab 9 riddles (was do_say) */
    void say(char *text) const;
    /* shout text to every player and lord guard who doesn't ignore it
       (costs 50 endurance; was do_shout) */
    void shout(char *text) const;
    /* an NPC's line: printf-formatted, a leading "#<n>#" plays sound n to
       those near (was do_sayx) */
    void speak(const char *format, ...) const __attribute__((format(printf, 2, 3)));
    /* #afk: away with an optional message, or back (was do_afk) */
    void toggle_afk(char *msg) const;
    /* #spellignore: whether it fights back when spelled (was do_spellignore) */
    void toggle_spellignore() const;
    /* #seen: when the player named last logged on or off (was do_seen) */
    void tell_last_seen(char *name) const;
    /* whether co is in its group list (data 1-9; was isgroup) */
    bool has_in_group(Character co) const;
    /* a character number from a command argument: digits are the number,
       a name the character so named ("self" itself), none itself (was
       dbatoi_self) */
    int char_from_arg(const char *text) const;

    /* the tick's parts for one character (game/tick.cpp) */
    /* play sound nr to its connection at a volume and pan (was char_play_sound) */
    void play_sound(int sound, int vol, int pan) const;
    /* play sound nr to its connection at the usual volume (-150) and pan (0) */
    void hear_sound(int sound) const
    {
        play_sound(sound, -150, 0);
    }
    /* the number of its sound `which` (SND_*: data.h) */
    int sound_of(int which) const
    {
        return rec().sound + which;
    }
    /* a magic effect FX_* of no duration where it stands (game/effect_kind.h;
       was fx_add_effect(type, 0, c->x, c->y, 0)) */
    void show_effect(int type) const;
    /* a player's companion is stoned (mode 1) or freed (0) with it, for lag
       (was stone_gc) */
    void stone_companion(int mode) const;
    /* the tick's sanity checks: off the map = killed (0), the map's link
       and its items' links repaired, a stoned NPC without an active master
       freed; 1 = fine (was check_valid) */
    int check_sanity() const;
    /* logs a player who would be erased for not logging in (erasing is
       disabled) (was check_expire) */
    void check_expiry() const;
    /* whether it keeps its NPC group awake: an active player, usurper or
       no-sleeper, or CHD_AWAKE (was group_active) */
    int group_active() const;

    /* sight (game/sight.cpp) */
    /* how far up its invisibility reaches: 15 greater invisible, 10 god, 5
	   imp or usurping, 2 staff, else 1; an invisible character is seen
	   only by those whose level is at least its own (was invis_level) */
    int invis_level() const
    {
        if (has(CF_GREATERINV)) {
            return 15;
        }
        if (has(CF_GOD)) {
            return 10;
        }
        if (has(CF_IMP | CF_USURP)) {
            return 5;
        }
        if (has(CF_STAFF)) {
            return 2;
        }
        return 1;
    }
    /* whether this character sees co: 0 not, else how hard (1 clearly, up
	   to 200; stealth, perception, light, line of sight); itself always 1
	   (was do_char_can_see) */
    int sees(Character co) const;
    /* the same for an item on the ground; hidden items are harder (was
	   do_char_can_see_item) */
    int sees(Item it) const;
    /* the light this character makes out of <light> (perception; at least
	   5 with infrared sight; was do_char_calc_light) */
    int light_seen(int light) const;

    /* lookup (game/lookup.cpp) */
    /* the character called <name> (2 letters at least, any case): an exact
	   name at once, else the first whose name starts with it, a player
	   online before one logged out before an NPC; none if no one (was
	   do_lookup_char) */
    static Character find(const char *name);
    /* the same, and "self" is this character (was do_lookup_char_self) */
    Character find_named(const char *name) const;

    /* combat (game/combat.cpp) */
    /* attack co once: hit or miss by fight skills, damage, surround hits on
	   the neighbours attacking this one (was do_attack) */
    void attack(Character co, int surround) const;
    /* this character takes <dam> from attacker (maybe none): type 0 a blow,
	   1 a blast, 2 holy (no experience), 3 hitting back; armor, magic
	   shields, the attacker's experience, being saved by the gods, death;
	   returns the damage done in hitpoints (was do_hurt) */
    int hurt(Character attacker, int dam, int type) const;
    /* this character dies, killed by killer (maybe none): statistics, a
	   player's body with what is lost, an NPC's body, the death mist (was
	   do_char_killed) */
    void die(Character killer) const;
    /* the cry it dies with (was death_cry) */
    int death_cry() const;
    /* experience points: with gflag shared with the group (players) or the
	   follower's master's share; scaled by the rank <rank> of who it came
	   from when 0..24 (was do_give_exp) */
    void give_exp(int p, int gflag, int rank) const;
    /* a player who reached a new rank gets hitpoints, endurance and mana,
	   and a guard or priest announces it (was do_check_new_level) */
    void check_new_level() const;
    /* a part of the Labyrinth solved: experience the first time, its
       items vanish (game/items/item_teleport.cpp; was finish_laby_teleport) */
    void finish_labyrinth(int nr, int exp) const;

    /* skills and spells (game/skills/skill_driver.cpp) */
    /* use skill or spell nr on its skill target (ability(nr); was skill_driver) */
    void use_skill(int nr) const;
    /* whether its spell may reach co: an NPC's always, a player's only
       other players and its own followers (was player_or_ghost) */
    int player_or_ghost(Character co) const;
    /* a spell's roll: d20 * skill / power against RANDOM(20), luck for a
       player; -1 = "You lost your focus!" (was chance_base) */
    int chance_base(int skill, int d20, int power) const;
    /* the spell item in joins its spells: a stronger one of the same kind
       stays, else the weakest gives way; 1 = added (was add_spell) */
    int add_spell(Item in) const;
    /* cast the spell an item holds on itself (was spell_from_item) */
    void spell_from_item(Item in2) const;
    /* tell viewer what Identify shows about it: its spells and the skills
       it is best and worst at (game/skills/skill_driver.cpp; was char_info) */
    void identify_to(Character viewer) const;
    /* all its spells end (was remove_spells) */
    void remove_spells() const;
    /* it has a spell of kind sk (a spell item with temp sk) */
    bool has_spell(int sk) const;
    /* whether it faces co / stands behind co (was is_facing / is_back) */
    int is_facing(Character co) const;
    int is_back(Character co) const;
    /* the skill it fights with: the weapon's, else hand to hand (was
	   get_fight_skill) */
    int fight_skill() const;
    /* what killing it is worth (was do_char_score) */
    int score() const;
    /* whether it may attack co; with msg it is told why not (was
	   may_attack_msg) */
    bool may_attack(Character co, bool msg) const;
    /* a purple player remembers attacking another player (was
	   remember_pvp) */
    void remember_pvp(Character co) const;
    /* whether it gets away from its enemies (was do_char_can_flee) */
    bool can_flee() const;
    /* no one has it as an enemy any more (was remove_enemy) */
    void forget_as_enemy() const;
    /* sense magic: notice rare things on a corpse; msg is a format with one
	   %s (was do_ransack_corpse) */
    void sense_corpse(Character corpse, const char *msg) const;

    /* actions (game/act.cpp): starting one sets cerrno (ERR_NONE while
       it runs, ERR_FAILED if it can't) and a status the tick counts up */
    /* walk one tile in direction dir (DX_), which it must face: not off
       the map's edge, not while held by enemies, onto a tile it can enter
       (a diagonal also needs both tiles beside it); was act_move_up ... */
    void act_move(int dir) const;
    /* turn one eighth towards dir (DX_ 1..8), from any facing, even dir
       itself (was act_turn_up ...) */
    void act_turn_step(int dir) const;
    /* turn towards dir: done at once if it faces it already, a failure
       for no direction (was act_turn) */
    void act_turn(int dir) const;
    /* the misc actions towards the tile in front (straight facings only) */
    void act_attack() const;
    void act_give() const;
    void act_bow() const;
    void act_wave() const;
    void act_skill() const;
    void act_pickup() const;
    void act_use() const;
    void act_drop() const;
    /* doing nothing: others notice it now and then (was act_idle) */
    void act_idle() const;
    /* the status for standing still the way it faces (was
       plr_reset_status) */
    void reset_status() const;
    /* one tick of its current action; at the action's last step the move,
       turn or misc action happens and it decides what next (was plr_act) */
    void act() const;
    /* start the next action from its orders; an NPC's brain adds orders
       first (game/npc/driver_generic.cpp, was driver) */
    void follow_orders() const;
    /* a step after co (#follow, NPD_FOLLOW): to the tile behind it, or a
       turn its way when already there; 0 = co can't be followed (was
       follow_driver; game/npc/driver_generic.cpp) */
    int follow_step(Character co) const;

    /* NPC helpers (game/npc/driver.cpp) */
    /* the larger of the x and y distances to co (was npc_dist) */
    int distance_to(Character co) const;
    /* co becomes an enemy (never one of its own group; unless always, not a
       ghost companion for group 1 nor someone far stronger); the nearest
       enemy is attacked (was npc_add_enemy); 1 = newly listed */
    int make_enemy(Character co, int always) const;
    /* whether co (as it is now: number and identity) is on its enemy list
       (was npc_is_enemy) */
    int has_enemy(Character co) const;
    /* tell cn its enemy list (#enemy; was npc_list_enemies) */
    int tell_enemies(Character cn) const;
    /* take character number enemy off its enemy list (was npc_remove_enemy) */
    int remove_enemy(int enemy) const;
    /* say its canned text n with an optional name (a companion only when
       talkative; was npc_saytext_n) */
    void say_text(int n, char *name) const;
    /* the unique items it has (in hand, carried, worn, in the depot; was
       count_uniques) */
    int count_uniques() const;
    /* the mana an NPC's spell costs it (was get_spellcost) */
    int spell_cost(int spell) const;
    /* an NPC casts spell at co if worth it and affordable: 1 = queued (was
       npc_try_spell) */
    int try_spell(Character co, int spell) const;
    /* a companion vanishes: its items and gold go, it dies (was die_companion) */
    void die_as_companion() const;
    /* a merchant's stock: what's missing of its wares made, space cleared,
       worn goods junked or repaired (was update_shop) */
    void restock_shop() const;

    /* NPC actions toward a place or someone (game/npc/npc_actions.cpp): each
       starts one step (an act_* or a turn) and returns 1 done, 0 under way,
       -1 failed */
    /* a step toward (x, y) by the pathfinder (flag: its mode; x2, y2: the
       place to face for modes 2 and 3) (was char_moveto) */
    int go_to(int x, int y, int flag, int x2, int y2) const;
    /* drop what it holds onto (x, y), from next to it, going there first
       (was char_dropto) */
    int go_drop(int x, int y) const;
    /* pick up / use the item on the tile (x, y) next to it (was char_pickup /
       char_use) */
    int pick_up_from(int x, int y) const;
    int use_at(int x, int y) const;
    /* the same, going there first (was char_pickupto / char_useto) */
    int go_pick_up(int x, int y) const;
    int go_use(int x, int y) const;
    /* go to co and attack it / give it what it holds (was char_attack_char /
       char_give_char) */
    int go_attack(Character co) const;
    int go_give(Character co) const;
    /* whether it wears an item made from template temp (was
       char_wears_item) */
    bool wears(int temp) const;

    /* creating (game/creation.cpp) */
    /* a new character from template temp, with a made-up name; with
       withitems its items are made too (else it has none); none if the
       table or the item pool is full (was god_create_char) */
    static Character create(int temp, int withitems);
    /* everything it carries, wears, holds and casts goes (and a player's
       depot) (was god_destroy_items) */
    void destroy_items() const;

    /* placing (game/placement.cpp) */
    /* onto tile x, y if no one is there or arriving, nothing blocks it
       and it is no tavern or deathtrap; with its step actions (was
       god_drop_char) */
    bool place_at(int x, int y) const;
    /* onto x, y or the first free tile around it it could walk to (was
       god_drop_char_fuzzy) */
    bool place_near(int x, int y) const;
    /* the same, the tiles (x, y included) as reached from xs, ys (was
       god_drop_char_fuzzy_large) */
    bool place_near(int x, int y, int xs, int ys) const;
    /* off the map and onto a free tile near x, y (or 3 tiles off), its
       action stopped; back where it was if there is none (was
       god_transfer_char) */
    bool transfer_to(int x, int y) const;
    /* the item into the first free inventory slot; false for no item, a
       free character slot, a full inventory or a character in build mode
       (was god_give_char) */
    bool take(Item it) const;
    /* the item out of its hand, inventory or worn slots; false if it has
       not got it (was god_take_from_char) */
    bool release(Item it) const;
    /* worn slot <slot> emptied: the item that was there, or 0 (was
       god_remove_item) */
    int take_off(int slot) const;

    /* items in hand (game/inventory.cpp) */
    /* give what it holds (money or an item) to co: holy water hurts the
       undead, an item goes into a full hand's inventory (was do_give) */
    void give_held_to(Character co) const;
    /* put the held item into the first free inventory slot: the slot, or
       -1 for money or a full inventory (was do_store_item) */
    int store_held() const;
    /* swap the held item (maybe none) with worn slot n if it may wear it
       there (requirements, placement, two-handers, personal items): n, or
       -1 (was do_swap_item) */
    int swap_worn(int n) const;
    /* sort the 40 inventory slots by the letters of order: w weapons, a
       armor, p usable, h e m hitpoints, endurance, mana, v value; then by
       value and template (was do_sort) */
    void sort_inventory(const char *order) const;

    /* looking (game/look.cpp) */
    /* look at an item it carries, wears or sees: its description, or
       its own look text (was do_look_item) */
    void look_at(Item it) const;
    /* look at co: godflag (#look) sees it anyway, autoflag a look the
       client asked for by itself, lootflag a body may be looked at; the
       look packets go to this character's connection (was do_look_char) */
    void look_at(Character co, int godflag, int autoflag, int lootflag) const;
    /* tell viewer what it sees looking at it, who sees it this well (p:
       Character::sees(); 1 for a god or a body), with look_at's flags */
    void describe_to(Character viewer, int p, int godflag, int autoflag, int lootflag) const;

    /* values (game/stats.cpp) */
    /* have the tick recompute its values before it acts next, and save it
	   with the next snapshot (was do_update_char) */
    void update() const
    {
        rec().flags |= (CF_UPDATE | CF_SAVEME);
    }
    /* the values in use ([5], armor, weapon, light, speed, ...) from the
	   base values, worn items and spells; magic fails on a no-magic tile
	   (unless an amulet of the (black) sun is worn); called by the tick for
	   CF_UPDATE (was really_update_char) */
    void recompute() const;
    /* one tick of regenerating hitpoints, endurance and mana (or using up
	   endurance), spells running out, drowning, item ageing for players
	   (was do_regenerate; may kill the character) */
    void regenerate() const;
    /* raise a value by one, paid from the unspent experience points; false
	   if it is at its maximum or the points don't reach (were do_raise_*;
	   by the client's stat packet, also for an NPC an imp usurps) */
    bool raise_attrib(int a) const;
    bool raise_hp() const;
    bool raise_end() const;
    bool raise_mana() const;
    bool raise_skill(int sk) const;
    /* lower hitpoints / mana by one (not below 10) and take the cost from
	   the total experience: a player's loss on death (were do_lower_*) */
    bool lower_hp() const;
    bool lower_mana() const;

    /* wear from fighting (game/items/item_tick.cpp): the worn item in slot
       n, the item in hand, a random piece of armour, the weapon take dam
       (was item_damage_worn / _citem / _armor / _weapon) */
    void damage_worn(int n, int dam) const;
    void damage_held(int dam) const;
    void damage_armor(int dam) const;
    void damage_weapon(int dam) const;

    const char *he_she() const
    {
        return is_female() ? "she" : "he";
    }
    const char *he_she_capital() const
    {
        return is_female() ? "She" : "He";
    }
    const char *his_her() const
    {
        return is_female() ? "her" : "his";
    }
    const char *him_her() const
    {
        return is_female() ? "her" : "him";
    }

    constexpr bool operator==(const Character &o) const
    {
        return id_ == o.id_;
    }

  private:
    CharId id_;
};

#endif
