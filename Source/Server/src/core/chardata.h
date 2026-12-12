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
 * Names for the character data[] slots (struct character, data.h).
 *
 * The 100 int slots are overloaded: the same slot means one thing on a
 * player and another on an NPC (and a third on a corpse), so there are
 * separate names for each use. CHD_ = players (and slots shared by every
 * character), NPD_ = NPCs (the list at the top of driver.cpp), CHD_BODY_ =
 * corpses. Slots 0-9 of an NPC belong to its exclusive driver (merchant,
 * lab solver, ...) and are not named here.
 *
 * The values are part of the world (world.db, content/): never renumber.
 */
#ifndef OPENMERC_CHARDATA_H
#define OPENMERC_CHARDATA_H

/* players (Source/Server/README.MD) and shared slots */
enum {
    CHD_AFK = 0,      /* away from keyboard (text[0] = message) */
    CHD_MINGROUP = 1, /* 1-9: group members */
    CHD_MAXGROUP = 9,
    CHD_FOLLOWING = 10,     /* following this character */
    CHD_FIGHTBACK = 11,     /* set: don't fight back */
    CHD_FOLLOWSUSPEND = 12, /* tick of the last own move command (suspends following) */
    CHD_BANK = 13,          /* money in the bank */
    CHD_DEATHS = 14,        /* number of deaths */
    CHD_KILLEDBY = 15,      /* last killer: cn|0x10000 for a character, else a template */
    CHD_DEATHDATE = 16,     /* date of the last death (mdday + mdyear*300) */
    CHD_DEATHAREA = 17,     /* place of the last death (x + y*MAPX) */
    CHD_PENTEXP = 18,       /* experience from the current pentagram quest */
    CHD_LAG = 19,           /* lag control threshold in ticks, 0 = off */
    CHD_GORGE = 20,         /* highest gorge solved */
    CHD_SEYANSHRINES = 21,  /* Seyan'du sword: bits of the shrines already used */
    CHD_ARENAMONSTER = 22,  /* current monster in the arena */
    CHD_KILLS_BELOW = 23,   /* kills below / at / above own rank */
    CHD_KILLS_AT = 24,
    CHD_KILLS_ABOVE = 25,
    CHD_BSKILLS_BELOW = 26, /* the same, in the Black Stronghold */
    CHD_BSKILLS_AT = 27,
    CHD_BSKILLS_ABOVE = 28,
    CHD_PLAYERKILLS = 29, /* players killed outside the arena */
    CHD_IGNORE1ST = 30,   /* 30-39: soft ignore list */
    CHD_IGNORELAST = 39,
    CHD_SHOPKILLS = 40,  /* shopkeepers etc. killed */
    CHD_BSPOINTS = 41,   /* Black Stronghold points already spent */
    CHD_GROUP = 42,      /* group (players and NPCs) */
    CHD_CANDLES = 43,    /* black candles returned */
    CHD_SAVED = 44,      /* times saved by the gods */
    CHD_RANKBONUS = 45,  /* rank the hp/end/mana bonus was last given for */
    CHD_EXPLORE1ST = 46, /* 46-49: explorer points visited (bit flags) */
    CHD_EXPLORELAST = 49,
    CHD_HARDIGNORE1ST = 50, /* 50-59: hard ignore list */
    CHD_HARDIGNORELAST = 59,
    CHD_KILLFLAGS1ST = 60, /* 60-63: bit flags of NPC classes killed */
    CHD_KILLFLAGSLAST = 63,
    CHD_MASTER = 63,      /* NPC: obey and protect this character (ghost companion's owner) */
    CHD_COMPANION = 64,   /* player: current ghost companion */
    CHD_ALLOW = 65,       /* player #ALLOWed to search our corpse */
    CHD_CORPSEOWNER = 66, /* corpse: whose body this is */
    CHD_RIDDLER = 67,     /* Lab 9: the riddle giver who asked us */
    CHD_PURPLEASKED = 67, /* tick #purple was first typed (shares the slot with CHD_RIDDLER) */
    CHD_ATTACKTIME = 68,  /* tick of the last attack on a player */
    CHD_ATTACKVICT = 69,  /* last player attacked */
    CHD_FIREPOINTS = 70,  /* number of fire points */
    CHD_TALKATIVE = 71,   /* NPC: talkativity */
    CHD_SAYCOUNT = 71,    /* player: says/tells/looks/lights recently (spam limit) */
    CHD_BADWORDS = 72,    /* player: bad word score */
    CHD_ENEMY1ST = 80,    /* NPC: 80-91 characters on the kill list */
    CHD_ENEMYZZZ = 91,
    CHD_NET1ST = 80, /* player: 80-89 class C nets seen logging in from */
    CHD_NETLAST = 89,
    CHD_DBNUMBER = 90,     /* number in the database */
    CHD_AWAKE = 92,        /* single awake: ticks left keeping the area active */
    CHD_QUEUEDSPELLS = 96, /* queued spells */
    CHD_USURP = 97,        /* being usurped by (god #usurp) */
    CHD_SAVEINDEX = 99,    /* save-chars/load-chars: own number */
    CHD_BODY_AGE = 98,     /* corpse: ticks lying around */
    CHD_BODY_PLAYER = 99,  /* corpse: was a player */
};

/* NPCs (driver.cpp) */
enum {
    NPD_PATROL1ST = 10, /* 10-18: patrol stops (x + y*MAPX) */
    NPD_PATROLLAST = 18,
    NPD_NEXTSTOP = 19, /* next patrol stop */
    NPD_DOOR1ST = 20,  /* 20-23: doors to close */
    NPD_DOORLAST = 23,
    NPD_FIGHTMODE = 24,   /* -1 = defend evil, 0 = no interference, 1 = defend good */
    NPD_SPECIAL = 25,     /* special driver */
    NPD_SPECIALSUB = 26,  /* special sub-driver */
    NPD_STOPTIME = 27,    /* last time we got the stop command (password logic) */
    NPD_EXP = 28,         /* experience earned since creation (ghost companion et al.) */
    NPD_RESTPOS = 29,     /* resting position (x + y*MAPX) */
    NPD_RESTDIR = 30,     /* resting direction */
    NPD_PROTECTTEMP = 31, /* protect characters created from this template */
    NPD_LIGHT1ST = 32,    /* 32-35: lights to keep burning */
    NPD_LIGHTLAST = 35,
    NPD_FRUST = 36,   /* frustration; above 100 the NPC uses magic (teleport etc.) */
    NPD_TALK1ST = 37, /* 37-40: last characters talked to; 37 != 0 turns talking on */
    NPD_TALKLAST = 40,
    NPD_DAYLIGHT = 41,       /* turn this template's lights on/off with daylight */
    NPD_ATTACKGROUP1ST = 43, /* 43-46: if 43 is set, attack everyone not in one of these groups */
    NPD_ATTACKGROUPLAST = 46,
    NPD_GARBAGE = 47,      /* get and destroy/donate garbage */
    NPD_DEATHTALK = 48,    /* say something on death with this probability (%) */
    NPD_WANTITEM = 49,     /* wants item X */
    NPD_TEACHSKILL = 50,   /* teaches skill X for the item (raises it to 1) */
    NPD_TEACHEXP = 51,     /* gives X experience for the item */
    NPD_SHOUTCODE = 52,    /* shout for help with code X when attacked */
    NPD_HELPCODE = 53,     /* come to help when called with code X */
    NPD_SHOUTPOS = 54,     /* place of the shout */
    NPD_SHOUTTIME = 55,    /* shout timeout; 54 == 0 and 55 set: WE shouted */
    NPD_GREETTIME2 = 56,   /* second greeting timeout */
    NPD_RESTTIME = 57,     /* rest time between patrol stops (driver) */
    NPD_JOBPRIO = 58,      /* importance of the current job: 0 low, 1 medium, 2 high */
    NPD_HELPGROUP = 59,    /* help all members of group X */
    NPD_RANDWALK = 60,     /* random walk: time between walks */
    NPD_ELAPSED = 61,      /* time elapsed */
    NPD_MAKELIGHT = 62,    /* 0 never, 1 when dark, 2 when dark and not resting, 3 when dark and fighting */
    NPD_DIEAT = 64,        /* self-destruct at this tick (companions), 0 = never */
    NPD_FRIENDHURT = 65,   /* a friend is under attack: help by magic */
    NPD_GIVEITEM = 66,     /* gives item X for the item in NPD_WANTITEM */
    NPD_GREETTIME = 67,    /* greeting timeout */
    NPD_KNOWLEDGE = 68,    /* value of knowledge */
    NPD_FOLLOW = 69,       /* follow character X */
    NPD_GODCALL = 70,      /* last time we called our god for help */
    NPD_KNOWAREA = 72,     /* area of knowledge */
    NPD_RANDWALKDIST = 73, /* random walk: max distance from the origin */
    NPD_GHOSTTIME = 74,    /* last time we created a ghost */
    NPD_STUNTIME = 75,     /* last time we stunned someone */
    NPD_ENEMYPOS = 76,     /* last known position of an enemy */
    NPD_ENEMYPOSTIME = 77, /* timeout for NPD_ENEMYPOS */
    NPD_INVISATTACK = 78,  /* attacked by someone invisible */
    NPD_PATROLREST = 79,   /* rest time between patrol stops (set in the editor) */
    NPD_NOSLEEP = 92,      /* no-sleep bonus (= CHD_AWAKE) */
    NPD_ATTACKDIST = 93,   /* attack distance (warns first) */
    NPD_WARNTIME = 94,     /* last warning time */
    NPD_KEYWORD =
            95, /* 1 = wait for the password, attack if not given; 2 = don't attack beyond NPD_ATTACKDIST from the rest position */
    NPD_NOSEEMASTER = 98, /* ghost companion: timeout for not seeing the master */
};

/* slots private to special NPC drivers (documented at the top of each file) */
enum {
    /* stunrun.cpp (Grolmy, template 498; also read by god_creatures.cpp) */
    SR_SEEN1ST = 0,      /* 0-19: whom we saw last turn */
    SR_ATTACKER = 20,    /* the last one who attacked us */
    SR_ATTACKTIME = 21,  /* timer for SR_ATTACKER */
    SR_STATE = 22,       /* 0 at home, 1 moving towards the entry, 2 moving home */
    SR_HOMETIME = 23,    /* timer for staying at home (state 0) */
    SR_SLOWTIME = 24,    /* timer for moving slowly */
    SR_HURT1ST = 30,     /* 30-34: group members attacked last turn */
    SR_HURTTIME1ST = 35, /* 35-39: timers for SR_HURT1ST */
    SR_RUNS = 40,        /* number of runs survived */
    SR_SEENTIME1ST = 50, /* 50-69: timers for SR_SEEN1ST */

    /* npc_malte.cpp */
    MALTE_SAVER = 0, /* the player who saved us */
    MALTE_STATE = 1,
    MALTE_TIMER = 2, /* tick the next state starts */

    /* cityattack.cpp */
    CA_STATE = 0,
    CA_FAILEDMOVES = 1, /* failed movetos */
};

/* values of NPD_SPECIAL: special drivers that replace the generic NPC AI */
enum {
    NSP_NONE = 0,
    NSP_STUNRUN = 1,    /* stunrun.cpp: Grolmy */
    NSP_CITYATTACK = 2, /* cityattack.cpp: the monsters attacking the city */
    NSP_MALTE = 3,      /* npc_malte.cpp */
};

/* values of NPD_SPECIALSUB: extra behaviour on top of the generic NPC AI */
enum {
    NSS_NONE = 0,
    NSS_OUTPOSTGUARD = 1, /* city guard: shouts "monsters approaching the outpost" */
    NSS_SHIVA = 2,        /* Shiva */
    NSS_CITYGUARD = 3,    /* city guard: shouts "monsters approaching the city" */
    NSS_FLAME = 4,        /* flames: generic attack on sight */
    NSS_UNIQUEWARN = 5,   /* guard that warns about unique items */
};

#endif
