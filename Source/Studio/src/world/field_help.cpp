/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/field_help.h"

#include <cstring>
#include <map>

namespace {

using Table = std::map<std::string, FieldHelp>;

const Table &item_help()
{
    static const Table t = {
            {"used", {"In use", "1 = this record exists. Leave it at 1: a 0 makes the server treat it as deleted."}},
            {"name", {"Name", "The name shown when you look at it."}},
            {"reference",
             {"Name in sentences", "How the game's messages name it, such as \"a pair of boots\" (\"You take a pair of "
                                   "boots.\")."}},
            {"description", {"Description", "The text you read when you look at it."}},
            {"flags",
             {"Properties", "Ticked boxes switch properties on: can be picked up, blocks walking, is a weapon, is "
                            "worn, and so on."}},
            {"value", {"Value in gold", "What it is worth; shops base their prices on it."}},
            {"placement", {"Worn on", "The place on the body it is worn on (head, body, feet, ...)."}},
            {"temp",
             {"Kind",
              "What it is: the kind of item it is placed from. It follows its kind in everything but the values "
              "that are its own."}},
            {"damage_state",
             {"Damage level", "How damaged it looks. The game raises it as the item wears; 0 = undamaged."}},
            {"max_age",
             {"Lifetime", "How long it lasts before it crumbles away, in game ticks; 0 = for ever. The first number "
                          "counts while it is not in use, the second while it is active (a burning torch, for "
                          "example)."}},
            {"current_age", {"Age now", "How old it is at the moment; the game counts it up towards its lifetime."}},
            {"max_damage",
             {"Durability", "How much damage it can take before it breaks. 0 usually means it never wears out."}},
            {"current_damage", {"Damage taken", "The damage it has taken so far; the game raises it with use."}},
            {"attrib",
             {"Attribute bonuses", "For each attribute: worn = added while it is worn, active = added while it is "
                                   "active (spells, potions), needed = the least the wearer must have of it."}},
            {"hp",
             {"Hitpoint bonus", "worn = added while worn, active = added while active, needed = the least the "
                                "wearer must have."}},
            {"endurance",
             {"Endurance bonus", "worn = added while worn, active = added while active, needed = the "
                                 "least the wearer must have."}},
            {"mana",
             {"Mana bonus", "worn = added while worn, active = added while active, needed = the least the "
                            "wearer must have."}},
            {"skill",
             {"Skill bonuses", "For each skill: worn = added while it is worn, active = added while it is active, "
                               "needed = the least the wearer must have of it."}},
            {"armor",
             {"Armour", "How much protection it adds: the first number while it is worn, the second while it is "
                        "active."}},
            {"weapon",
             {"Weapon strength", "How much damage it adds: the first number while it is worn or wielded, the second "
                                 "while it is active."}},
            {"light",
             {"Light", "How brightly it shines: the first number while it is not in use, the second while "
                       "it is active (a torch)."}},
            {"duration", {"Active for", "How long it stays active once it is used, in game ticks."}},
            {"cost", {"Use cost", "A number its behaviour uses, such as what using it costs; see its driver."}},
            {"power", {"Power", "How strong its effect is (a potion's or a spell item's power)."}},
            {"active", {"Active time left", "How many ticks are left while it is active. The game sets it."}},
            {"x", {"Map x", "Where it stands on the map."}},
            {"y", {"Map y", "Where it stands on the map."}},
            {"carried", {"Carried by", "The number of the character carrying it; 0 = it is on the ground."}},
            {"sprite_override",
             {"Changes the wearer's look", "A sprite number the wearer is drawn with while it is worn or active (used "
                                           "by potions and spells that change the look)."}},
            {"sprite",
             {"Picture", "The sprites it is drawn with: the first while it is not in use, the second while "
                         "it is active."}},
            {"status",
             {"Animation", "Which animation the picture plays: the first number while it is not in use, "
                           "the second while it is active (0 = a still picture)."}},
            {"gethit_dam",
             {"Damage to attackers", "Damage dealt to anyone who hits the bearer: the first number while it is worn, "
                                     "the second while it is active."}},
            {"min_rank", {"Lowest rank", "The least rank a player must have to wear or use it."}},
            {"alpha", {"See-through", "How opaque it is drawn, 1 to 255; 0 = not set, drawn solid."}},
            {"tint", {"Colour tint", "A colour the picture is multiplied by; none = unchanged."}},
            {"light_colour", {"Colour of its light", "The colour of the light it gives off; none = warm, as a flame."}},
            {"driver",
             {"Built-in behaviour", "A code for what the server does with it: a door, a chest, a portal, a lamp, and "
                                    "so on. Its own settings are the driver settings below."}},
            {"data",
             {"Driver settings", "Ten numbers whose meaning depends on the driver (for a chest: what it holds; for a "
                                 "portal: where it leads). The special workspaces name them."}},
    };
    return t;
}

const Table &character_help()
{
    static const Table t = {
            {"used", {"In use", "1 = this record exists. Leave it at 1."}},
            {"name", {"Name", "The name shown above it and in messages."}},
            {"reference", {"Name in sentences", "How the game's messages name it."}},
            {"description", {"Description", "What you read when you look at it."}},
            {"kindred",
             {"Race and class", "The bits that say which race and class it is (Mercenary, Seyan'Du, "
                                "monster ...). Players' abilities depend on it."}},
            {"monster_class",
             {"Kind of monster", "The sort of monster for the \"first kill\" message and the players' kill lists; "
                                 "0 = none."}},
            {"alignment",
             {"Alignment", "Good or evil, from -10000 (evil) to 10000 (good). Guards use it to decide "
                           "whom to defend."}},
            {"temp", {"Kind", "The kind it is of. It follows its kind in everything but the values of its own."}},
            {"group",
             {"Group", "The group number other characters name in their attack and help lists. Members of one group "
                       "do not attack each other."}},
            {"sprite", {"Look", "The set of pictures it is drawn with. The Art workspace adds and names them."}},
            {"sprite_override",
             {"Look while changed", "Replaces the picture while a spell or potion changes how it "
                                    "looks."}},
            {"sound", {"Sound set", "Which set of sounds it makes."}},
            {"alpha", {"See-through", "How opaque it is drawn, 1 to 255; 0 = not set, drawn solid."}},
            {"tint", {"Colour tint", "A colour the picture is multiplied by; none = unchanged."}},
            {"light", {"Light it carries", "Light it gives off (a torch it holds, for example)."}},
            {"dir",
             {"Facing",
              "Which way it looks: 1 to 8, turning round the compass. The server overwrites this when the character is "
              "made (it starts facing down), so it changes nothing in the game; see Facing at home."}},
            {"x", {"Map x", "Where it stands on the map."}},
            {"y", {"Map y", "Where it stands on the map."}},
            {"temple_x", {"Temple x", "Where it returns when it dies (the temple)."}},
            {"temple_y", {"Temple y", "Where it returns when it dies (the temple)."}},
            {"tavern_x", {"Tavern x", "Where it wakes up after leaving the game (the tavern)."}},
            {"tavern_y", {"Tavern y", "Where it wakes up after leaving the game (the tavern)."}},
            {"attrib",
             {"Attributes", "Its five attributes. Columns: bare = the value it has raised to, preset = the "
                            "modifier of its race or kind of NPC, max = the most its race allows, diff. = "
                            "how hard it is to raise (0 = cannot, 1 easy to 10 hard), total = the value "
                            "that counts."}},
            {"hp",
             {"Hitpoints", "How much damage it can take. Columns: bare, preset, max, diff., total, as for the "
                           "attributes."}},
            {"endurance",
             {"Endurance", "How long it can run and fight before it tires. Columns as for the "
                           "attributes."}},
            {"mana", {"Mana", "The pool its spells draw from. Columns as for the attributes."}},
            {"skill",
             {"Skills", "Every skill and spell it knows. Columns: bare = its level, preset = the modifier "
                        "of its race or kind of NPC, max = the most its race allows, diff. = how hard it "
                        "is to raise (0 = cannot), total = the value that counts."}},
            {"a_hp", {"Hitpoints now", "Its current hitpoints (in thousandths)."}},
            {"a_end", {"Endurance now", "Its current endurance (in thousandths)."}},
            {"a_mana", {"Mana now", "Its current mana (in thousandths)."}},
            {"weapon_bonus",
             {"Extra weapon strength", "Damage added on top of what its weapon gives, so a monster "
                                       "can hit hard without one."}},
            {"armor_bonus",
             {"Extra armour", "Protection added on top of what it wears, so a monster is tough "
                              "without armour."}},
            {"armor", {"Armour now", "Its current protection; the game works it out from what it wears."}},
            {"weapon", {"Weapon now", "Its current damage; the game works it out from its weapon."}},
            {"speed", {"Speed", "How fast it moves and acts; the game works it out."}},
            {"speed_mod",
             {"Speed adjustment", "Added to its speed for its race: positive = faster, negative = "
                                  "slower."}},
            {"mode", {"Fight speed", "0, 1 or 2: the slow, normal or fast switch of the fight buttons."}},
            {"points", {"Experience to spend", "Experience points not yet spent on raising skills."}},
            {"points_tot",
             {"Total experience", "All the experience it has earned; it sets what killing it gives and "
                                  "its rank."}},
            {"luck", {"Luck", "Luck bonus or penalty."}},
            {"gethit_dam", {"Damage to attackers", "Damage dealt to anyone who hits it."}},
            {"gethit_bonus", {"Extra damage to attackers", "More damage dealt to attackers, from its race."}},
            {"light_bonus", {"Glows", "Light it gives off all the time."}},
            {"gold", {"Gold", "The gold it carries (in coins, 100 = 1 gold piece)."}},
            {"item", {"Carried items", "What is in its backpack; they are made when it is created."}},
            {"worn", {"Worn items", "What it wears or wields, one per place on the body."}},
            {"spell", {"Active spells", "Spells on it right now. The game fills it."}},
            {"citem", {"Item on the cursor", "The item it holds with the mouse."}},
            {"depot", {"Depot", "Items kept in its depot (the bank's vault)."}},
            {"depot_cost", {"Depot cost", "What the depot costs it."}},
            {"depot_sold", {"Depot sold", "Set when depot items were sold to pay the rent."}},
            {"flags",
             {"Properties", "Ticked boxes switch properties on: is a player, is a god, may be hit, respawns, and so "
                            "on."}},
            {"following", {"Following", "The number of the character it follows."}},
            {"follow_suspend", {"Follow pause", "How long it stops following, in ticks."}},
            {"npc_sale", {"Sells", "What it offers for sale."}},
            {"npc_garbage", {"Tidies up", "If set, it picks up litter on the ground and gets rid of it."}},
            {"npc_want_item", {"Wants this item", "The item it accepts when given."}},
            {"npc_give_item", {"Gives this item", "The item it hands over in return for what it wants."}},
            {"npc_talkative", {"Talks", "0 = silent. Otherwise it answers players who speak to it."}},
            {"npc_keyword",
             {"Reacts to players", "How it reacts to a player nearby: 1 = greets, 2 = attacks from a "
                                   "distance (with its attack distance)."}},
            {"npc_stop_keyword", {"Stop word", "A word a player can say to make it stop."}},
            {"npc_stop_reply", {"Stop answer", "What it says when it hears the stop word."}},
            {"npc_knowledge",
             {"Knows how much", "It gives the answers of its topic (and of what everyone knows) up "
                                "to this level: Talk shows each answer's."}},
            {"npc_know_area",
             {"What it knows about", "The topic it answers questions about, besides what everyone knows. The answers "
                                     "are under Talk. Topics 21 to 25 make it a riddler of the labyrinth."}},
            {"npc_death_talk", {"Last words chance", "Percent chance that it says its last words when killed."}},
            {"npc_say_greeting", {"Says on greeting", "What it says when it greets a player."}},
            {"npc_say_enemy", {"Says on seeing an enemy", "What it shouts when it takes someone as an enemy."}},
            {"npc_say_kill", {"Says after a kill", "What it says after killing someone."}},
            {"npc_say_death", {"Says when it dies", "What it says as it dies."}},
            {"npc_say_rescue", {"Says on rescuing", "What it says when it comes to help one of its group."}},
            {"npc_say_guard_shout", {"Guard's shout", "What a guard shouts when it spots trouble."}},
            {"npc_say_warning", {"Warning", "What it says to warn someone."}},
            {"npc_rest_pos",
             {"Home post", "Where it stands when it has nothing to do (the map position, x plus y "
                           "times 1024)."}},
            {"npc_rest_dir",
             {"Facing at home",
              "Which way it looks at its post, 1 to 8. An idle character turns to this when it is back at its post, so "
              "this is how it is seen in the game; the map in Studio draws it this way."}},
            {"npc_respawn_minutes",
             {"Comes back after",
              "How many minutes after its death it appears again: that many and up to a quarter more. "
              "0 = as most do, after one to five minutes."}},
            {"npc_rest_time", {"Rest until", "The game's clock time until which it rests."}},
            {"npc_patrol_stops",
             {"Patrol route", "The places it walks between, in order (map positions, x plus y "
                              "times 1024)."}},
            {"npc_patrol_rest", {"Wait at each stop", "How many ticks it waits at each patrol stop."}},
            {"npc_random_walk", {"Wanders", "If set, it wanders about at random."}},
            {"npc_random_walk_distance", {"Wander range", "How far from its home it wanders."}},
            {"npc_doors_to_close", {"Doors it closes", "Map positions of the doors it closes behind it."}},
            {"npc_lights_to_keep",
             {"Lamps it tends", "Map positions of the lamps it lights at dusk and puts out "
                                "at dawn (with \"Tends lamps by daylight\")."}},
            {"npc_make_light", {"Lights its own torch", "If set, it lights up when it is dark where it stands."}},
            {"npc_daylight", {"Tends lamps by daylight", "If set, it switches its lamps on and off with the day."}},
            {"npc_attack_groups",
             {"Attacks groups", "The groups of characters it attacks on sight. 65536 means "
                                "every player and companion."}},
            {"npc_help_group",
             {"Defends group", "Defends every member of this group: whoever attacks one of them "
                               "becomes its enemy."}},
            {"npc_help_code", {"Answers calls", "The call-for-help code it answers (3 = only the nearest three)."}},
            {"npc_shout_code",
             {"Calls for help", "The code it shouts when it is hurt, so others that answer it come "
                                "running."}},
            {"npc_protect_template",
             {"Protects this one", "Defends this NPC against attackers, or everyone that is called up of "
                                   "this kind."}},
            {"npc_fight_mode",
             {"Joins fights", "0 = stays out of fights it sees; above 0 = steps in against "
                              "attackers of lower alignment."}},
            {"npc_attack_distance",
             {"Ranged attack from", "How far away it begins a ranged attack (with \"Reacts to "
                                    "players\" at 2)."}},
            {"npc_special",
             {"Special behaviour", "A code for a hand-written brain (city attack, stun-and-run, "
                                   "Malte)."}},
            {"npc_special_sub",
             {"Special sight", "A code for what it looks for specially (an outpost guard, a "
                               "flame, a unique-item warden)."}},
            {"npc_die_at", {"Dies at", "The game's clock time at which it dies by itself (summoned creatures)."}},
    };
    return t;
}

const char *skip_prefix(const std::string &key)
{
    for (const char *p : {"npc_", "state_", "stunrun_", "malte_", "cityattack_", "player_", "corpse_"}) {
        if (key.compare(0, strlen(p), p) == 0) {
            return key.c_str() + strlen(p);
        }
    }
    return key.c_str();
}

} // namespace

const char *column_help(RecordKind kind, const std::string &heading)
{
    if (kind == RecordKind::Item) {
        if (heading == "worn") {
            return "Added while the item is worn (or wielded).";
        }
        if (heading == "active") {
            return "Added (or used) while the item is active: a lit torch, a drunk potion, a spell on you.";
        }
        if (heading == "needed") {
            return "The least the wearer must have of it to wear or use the item.";
        }
        if (heading == "inactive") {
            return "Used while the item is not in use: lying about, unlit, closed.";
        }
        return nullptr;
    }
    if (heading == "bare") {
        return "The value it has been raised to, before anything is added.";
    }
    if (heading == "preset") {
        return "A modifier set by its race or kind of NPC.";
    }
    if (heading == "max") {
        return "The most its race allows.";
    }
    if (heading == "diff.") {
        return "How hard it is to raise: 0 = cannot be raised, 1 = easy ... 10 = hard.";
    }
    if (heading == "total") {
        return "The value that counts in play: bare plus modifiers.";
    }
    return nullptr;
}

const FieldHelp *field_help(RecordKind kind, const std::string &key)
{
    const Table &t = kind == RecordKind::Item ? item_help() : character_help();
    const auto it = t.find(key);

    return it == t.end() ? nullptr : &it->second;
}

std::string field_title(RecordKind kind, const std::string &key)
{
    if (const FieldHelp *h = field_help(kind, key)) {
        return h->label;
    }
    std::string s = skip_prefix(key);

    for (char &c : s) {
        if (c == '_') {
            c = ' ';
        }
    }
    if (!s.empty()) {
        s[0] = (char)toupper((unsigned char)s[0]);
    }
    return s;
}

std::string field_tooltip(RecordKind kind, const std::string &key)
{
    const FieldHelp *h = field_help(kind, key);
    std::string s = h ? h->help : "The engine's own name for this field; nothing more is written about it yet.";

    if (key.compare(0, 6, "state_") == 0) {
        s = "Remembered by the character while it plays (who it talked to, what spawned it). Not content: leave it "
            "alone unless you know why.";
    }
    return s + "\n\nIn the files: " + key;
}
