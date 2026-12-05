/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#ifndef OPENMERC_NUMBERS_H
#define OPENMERC_NUMBERS_H

#define CT_COMPANION 158

#define COMPANION_TIMEOUT (5 * 60 * TICKS)

/* character templates (tchar.dat) used by the code */
#define CT_LGUARD          15   /* guard */
#define CT_GATEKEEPER      51   /* lab 13 gatekeeper */
#define CT_PEACEKEEPER     80   /* Peacekeeper (a god-fearing NPC calls one when a player attacks it) */
#define CT_GROLMWARRIOR    137  /* lab 1 solver */
#define CT_LIZARDWARRIOR   156  /* lab 2 solver */
#define CT_PRIEST          180  /* priest (refuses the purple) */
#define CT_SPELLCASTER     278  /* lab 3 solver */
#define CT_KNIGHT          315  /* lab 4 solver */
#define CT_STATUE_GARGOYLE 325  /* the Gargoyle a gargoyle statue calls up */
#define CT_UNDEAD          328  /* lab 5 solver; also spawned by graves */
#define CT_GROLM           386  /* plain Grolm (god #grolm creates this one) */
#define CT_SKELETON        458  /* lab 6 solver */
#define CT_GOLEM_LAB7      462  /* lab 7 solver */
#define CT_GARGOYLE        495  /* god #gargoyle */
#define CT_GROLMY          498  /* Grolmy (special driver NSP_STUNRUN) */
#define CT_CANDLEGUARD     518  /* city guard who takes the black candle */
#define CT_STATUE_GROLM    577  /* the Grolm a grolm statue calls up */
#define CT_GOLEM_LAB8      845  /* lab 8 solver */
#define CT_LIBRARIAN       919  /* lab 9 solver */
#define CT_ICEGARGOYLE     1164 /* lab 10 solver */

/* item templates (titem.dat) used by the code; names from the template */
#define IT_BLANK                     1    /* Blank Template */
#define IT_REDFLOWER                 18   /* Red Flower */
#define IT_FLASK                     100  /* Flask */
#define IT_HEALPOTION                101  /* Healing Potion */
#define IT_MANAPOTION                102  /* Mana Potion */
#define IT_GREATERHEAL               127  /* Greater Healing Potion */
#define IT_GREATERMANA               131  /* Greater Mana Potion */
#define IT_GREENPOTION               143  /* Green Potion */
#define IT_YELLOWPOTION              144  /* Yellow Potion */
#define IT_BLUEPOTION                145  /* Blue Potion */
#define IT_BLACKPOTION               146  /* Black Potion */
#define IT_ORANGEPOTION              147  /* Orange Potion */
#define IT_LIFEPOTION                148  /* Potion of Life */
#define IT_TOMBSTONE                 170  /* Tombstone */
#define IT_LIZARDTOOTH               206  /* Lizard's Tooth */
#define IT_YELLOWGREENPOTION         218  /* Yellow and Green Potion */
#define IT_REDGREENPOTION            219  /* Red and Green Potion */
#define IT_BLUEGREENPOTION           220  /* Blue and Green Potion */
#define IT_BLUEYELLOWGREENPOTION     221  /* Blue, Yellow and Green Potion */
#define IT_BLUEREDGREENPOTION        222  /* Blue, Red and Green Potion */
#define IT_REDYELLOWGREENPOTION      223  /* Red, Yellow and Green Potion */
#define IT_RATLINGEYE                254  /* Ratling's Eye (the spell both eye essences cast) */
#define IT_RATLINGESSENCE            267  /* Ratling Eye Essence */
#define IT_GREATERMANA2              273  /* Greater Mana Potion */
#define IT_GREATERHEAL2              274  /* Greater Healing Potion */
#define IT_SKUA_BRONZE_DAGGER        280  /* Skua's Bronze Dagger */
#define IT_SKUA_STEEL_DAGGER         281  /* Skua's Steel Dagger */
#define IT_SKUA_GOLDEN_DAGGER        282  /* Skua's Golden Dagger */
#define IT_SKUA_CRYSTAL_DAGGER       283  /* Skua's Crystal Dagger */
#define IT_SKUA_BRONZE_SWORD         284  /* Skua's Bronze Sword */
#define IT_SKUA_STEEL_SWORD          285  /* Skua's Steel Sword */
#define IT_SKUA_GOLDEN_SWORD         286  /* Skua's Golden Sword */
#define IT_SKUA_CRYSTAL_SWORD        287  /* Skua's Crystal Sword */
#define IT_SKUA_BRONZE_TWOHANDER     288  /* Skua's Bronze Two-Handed Sword */
#define IT_SKUA_STEEL_TWOHANDER      289  /* Skua's Steel Two-Handed Sword */
#define IT_SKUA_GOLDEN_TWOHANDER     290  /* Skua's Golden Two-Handed Sword */
#define IT_SKUA_CRYSTAL_TWOHANDER    291  /* Skua's Crystal Two-Handed Sword */
#define IT_SKUA_TITANIUM_TWOHANDER   292  /* Skua's Titanium Two-Handed Sword */
#define IT_YELLOWTULIPPOTION         295  /* Yellow Tulip Potion */
#define IT_SUPPORTBEAM               453  /* Supporting Beam */
#define IT_PICKAXE                   458  /* Pick-Axe */
#define IT_SUN_AMULET                466  /* Amulet of the Sun: magic works on no-magic tiles */
#define IT_BLACKSUN_AMULET           481  /* Amulet of the Black Sun: the same */
#define IT_LAGSCROLL                 500  /* Lag Scroll */
#define IT_SKUA_TITANIUM_DAGGER      525  /* Skua's Titanium Dagger */
#define IT_SKUA_TITANIUM_SWORD       526  /* Skua's Titanium Sword */
#define IT_KWAI_BRONZE_DAGGER        527  /* Kwai's Bronze Dagger */
#define IT_KWAI_STEEL_DAGGER         528  /* Kwai's Steel Dagger */
#define IT_KWAI_GOLDEN_DAGGER        529  /* Kwai's Golden Dagger */
#define IT_KWAI_CRYSTAL_DAGGER       530  /* Kwai's Crystal Dagger */
#define IT_KWAI_TITANIUM_DAGGER      531  /* Kwai's Titanium Dagger */
#define IT_KWAI_BRONZE_SWORD         532  /* Kwai's Bronze Sword */
#define IT_KWAI_STEEL_SWORD          533  /* Kwai's Steel Sword */
#define IT_KWAI_GOLDEN_SWORD         534  /* Kwai's Golden Sword */
#define IT_KWAI_CRYSTAL_SWORD        535  /* Kwai's Crystal Sword */
#define IT_KWAI_TITANIUM_SWORD       536  /* Kwai's Titanium Sword */
#define IT_KWAI_BRONZE_TWOHANDER     537  /* Kwai's Bronze Two-Handed Sword */
#define IT_KWAI_STEEL_TWOHANDER      538  /* Kwai's Steel Two-Handed Sword */
#define IT_KWAI_GOLDEN_TWOHANDER     539  /* Kwai's Golden Two-Handed Sword */
#define IT_KWAI_CRYSTAL_TWOHANDER    540  /* Kwai's Crystal Two-Handed Sword */
#define IT_KWAI_TITANIUM_TWOHANDER   541  /* Kwai's Titanium Two-Handed Sword */
#define IT_GORN_BRONZE_DAGGER        542  /* Gorn's Bronze Dagger */
#define IT_GORN_STEEL_DAGGER         543  /* Gorn's Steel Dagger */
#define IT_GORN_GOLDEN_DAGGER        544  /* Gorn's Golden Dagger */
#define IT_GORN_CRYSTAL_DAGGER       545  /* Gorn's Crystal Dagger */
#define IT_GORN_TITANIUM_DAGGER      546  /* Gorn's Titanium Dagger */
#define IT_GORN_BRONZE_SWORD         547  /* Gorn's Bronze Sword */
#define IT_GORN_STEEL_SWORD          548  /* Gorn's Steel Sword */
#define IT_GORN_GOLDEN_SWORD         549  /* Gorn's Golden Sword */
#define IT_GORN_CRYSTAL_SWORD        550  /* Gorn's Crystal Sword */
#define IT_GORN_TITANIUM_SWORD       551  /* Gorn's Titanium Sword */
#define IT_GORN_BRONZE_TWOHANDER     552  /* Gorn's Bronze Two-Handed Sword */
#define IT_GORN_STEEL_TWOHANDER      553  /* Gorn's Steel Two-Handed Sword */
#define IT_GORN_GOLDEN_TWOHANDER     554  /* Gorn's Golden Two-Handed Sword */
#define IT_GORN_CRYSTAL_TWOHANDER    555  /* Gorn's Crystal Two-Handed Sword */
#define IT_GORN_TITANIUM_TWOHANDER   556  /* Gorn's Titanium Two-Handed Sword */
#define IT_PURPLE_BRONZE_DAGGER      572  /* Purple One's Bronze Dagger */
#define IT_PURPLE_STEEL_DAGGER       573  /* Purple One's Steel Dagger */
#define IT_PURPLE_GOLDEN_DAGGER      574  /* Purple One's Golden Dagger */
#define IT_PURPLE_CRYSTAL_DAGGER     575  /* Purple One's Crystal Dagger */
#define IT_PURPLE_TITANIUM_DAGGER    576  /* Purple One's Titanium Dagger */
#define IT_PURPLE_BRONZE_SWORD       577  /* Purple One's Bronze Sword */
#define IT_PURPLE_STEEL_SWORD        578  /* Purple One's Steel Sword */
#define IT_PURPLE_GOLDEN_SWORD       579  /* Purple One's Golden Sword */
#define IT_PURPLE_CRYSTAL_SWORD      580  /* Purple One's Crystal Sword */
#define IT_PURPLE_TITANIUM_SWORD     581  /* Purple One's Titanium Sword */
#define IT_PURPLE_BRONZE_TWOHANDER   582  /* Purple's Bronze Two-Handed Sword */
#define IT_PURPLE_STEEL_TWOHANDER    583  /* Purple One's Steel Two-Handed Sword */
#define IT_PURPLE_GOLDEN_TWOHANDER   584  /* Purple's Golden Two-Handed Sword */
#define IT_PURPLE_CRYSTAL_TWOHANDER  585  /* Purple's Crystal Two-Handed Sword */
#define IT_PURPLE_TITANIUM_TWOHANDER 586  /* Purple's Titanium Two-Handed Sword */
#define IT_INFRA_GREEN               635  /* Green Potion */
#define IT_INFRA_RED                 637  /* Red Potion */
#define IT_INFRA_BLUE                639  /* Blue Potion */
#define IT_INFRA_BROWN               641  /* Brown Potion */
#define IT_GREENPILL                 648  /* Green Pill */
#define IT_BLUEPILL                  649  /* Blue Pill */
#define IT_GORGE13KEY                664  /* Key to Gorge XIII */
#define IT_SEYANSWORD                682  /* Sword of Seyan'Du */
#define IT_SEYANSWORD_VOID           683  /* Sword of Seyan'Du */
#define IT_ARENANOTE                 687  /* Note (monster arena winner) */
#define IT_GROLMLABKEY               718  /* Key to Grolm Laboratory */
#define IT_BLACKCANDLE               740  /* Black Candle */
#define IT_BSCOIN_STAR               761  /* Black Stronghold Coin, Star Part */
#define IT_BSCOIN_CIRCLE             762  /* Black Stronghold Coin, Circle Part */
#define IT_BSCOIN_EMPTY              763  /* Black Stronghold Coin, Empty Part */
#define IT_ANKHAMULET                768  /* Amulet of Ankh */
#define IT_GREENLINGESSENCE          833  /* Greenling Eye Essence */
#define IT_SOULSTONE                 1146 /* Generic Soulstone */

/* character template ranges: base + offset */
#define CT_PENTA1ST       364  /* pentagram enemies, levels 0-17 (Grolms, Gargoyles); also the arena monsters by rank */
#define CT_PENTAGROLMLAST 374  /* 364-374 are Grolms */
#define CT_PENTAGARG1ST   375  /* 375-381 are Gargoyles */
#define CT_ARENALAST      381  /* last arena monster */
#define CT_PENTAICE1ST    538  /* pentagram enemies, levels 18-22 (Ice Gargoyles) */
#define CT_PENTATOP1ST    1094 /* pentagram enemies, level 22 and up (Sea Golems, Spider Queen) */
#define CT_SPIDER1ST      390  /* 390-392: spiders guarding a web */
#define CT_SHIVA1ST       503  /* Shiva's summons, one per unlit candle */
#define CT_GREENLING1ST   553  /* greenlings, by green ball kind */

/* player race templates (tchar.dat) */
#define CT_MERCENARY_M   2
#define CT_TEMPLAR_M     3
#define CT_HARAKIM_M     4
#define CT_SEYANDU_M     13
#define CT_MERCENARY_F   76
#define CT_TEMPLAR_F     77
#define CT_HARAKIM_F     78
#define CT_SEYANDU_F     79
#define CT_ARCHTEMPLAR_M 544 /* the classes the shrine of change makes */
#define CT_ARCHHARAKIM_M 545
#define CT_SORCERER_M    546
#define CT_WARRIOR_M     547
#define CT_ARCHTEMPLAR_F 549
#define CT_ARCHHARAKIM_F 550
#define CT_SORCERER_F    551
#define CT_WARRIOR_F     552
#define CT_SKELETON_RACE 150 /* Skeleton Template */
#define CT_GHOST_RACE    151 /* Ghost Template */

/* more character templates */
#define CT_RATLINGKING   189
#define CT_GREENLINGKING 561

/* potion ingredients and teleport scrolls (titem.dat) */
#define IT_PURPLEFLOWER   46
#define IT_YELLOWFLOWER   140
#define IT_BLUEFLOWER     141
#define IT_GREENFLOWER    142
#define IT_JUNGLEFLOWER1  197
#define IT_JUNGLEFLOWER2  198
#define IT_JUNGLEFLOWER3  199
#define IT_YELLOWTULIP    294
#define IT_AGILITYPOTION  224
#define IT_TAVERNSCROLL   331
#define IT_GORNSCROLL     592
#define IT_FORESTSCROLL   903
#define IT_STAFFERSSCROLL 1114
#define IT_INNSCROLL      1118 /* Astonian Inn */
#define IT_ARENASCROLL    1144

/* item instances (item.dat) the code refers to directly: fragile, they
   break if the world's items are renumbered */
#define IN_LAB13DOOR 15220 /* the doors the lab 13 gatekeeper waits for */

/* plain weapons and armor (titem.dat): the god uniques and special items are made from them */
#define IT_BRONZE_DAGGER      27  /* Bronze Dagger */
#define IT_STEEL_DAGGER       28  /* Steel Dagger */
#define IT_GOLDEN_DAGGER      29  /* Golden Dagger */
#define IT_CRYSTAL_DAGGER     30  /* Crystal Dagger */
#define IT_BRONZE_SWORD       31  /* Bronze Sword */
#define IT_STEEL_SWORD        32  /* Steel Sword */
#define IT_GOLDEN_SWORD       33  /* Golden Sword */
#define IT_CRYSTAL_SWORD      34  /* Crystal Sword */
#define IT_BRONZE_TWOHANDER   35  /* Bronze Two-Handed Sword */
#define IT_STEEL_TWOHANDER    36  /* Steel Two-Handed Sword */
#define IT_GOLDEN_TWOHANDER   37  /* Golden Two-Handed Sword */
#define IT_CRYSTAL_TWOHANDER  38  /* Crystal Two-Handed Sword */
#define IT_TITANIUM_TWOHANDER 125 /* Titanium Two-Handed Sword */
#define IT_TITANIUM_DAGGER    523 /* Titanium Dagger */
#define IT_TITANIUM_SWORD     524 /* Titanium Sword */
#define IT_BRONZE_HELMET      57  /* Bronze Helmet */
#define IT_BRONZE_ARMOR       59  /* Bronze Armor */
#define IT_STEEL_HELMET       63  /* Steel Helmet */
#define IT_STEEL_ARMOR        65  /* Steel Armor */
#define IT_GOLDEN_HELMET      69  /* Golden Helmet */
#define IT_GOLDEN_ARMOR       71  /* Golden Armor */
#define IT_CRYSTAL_HELMET     75  /* Crystal Helmet */
#define IT_CRYSTAL_ARMOR      76  /* Crystal Armor */
#define IT_TITANIUM_HELMET    94  /* Titanium Helmet */
#define IT_TITANIUM_ARMOR     95  /* Titanium Armor */
#define IT_EMERALD_HELMET     981 /* Emerald Helmet */
#define IT_EMERALD_ARMOR      982 /* Emerald Armor */

#endif
