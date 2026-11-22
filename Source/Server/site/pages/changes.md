title: Changes
description: What changed in openMerc, version by version.

# Changes-List for openMerc v2.13.13

## 2.13.13

**New stuff:**

- New Area: Staffers Corner
- New Area: Astonian Inn
- New Area: Memorial Park
- Small addition to Thieves House
- Three new drinks (beer! at last!)
- Arena scrolls
- Garbage cans
- Strong Grolms/Gargoyles/Ice Gargoyles in pentagram quest dropping Soulstones when killed
- Soulstones can be combined or used to enhance items. They're not finished, but there is enough there to make them worthwhile. Experiment a bit...

**Fixes:**

- Um, several, probably, but I don't remember.

## 2.13.12

**New stuff:**

- Added command #time (or /time).
- Re-introduced unique weapons of the Purple One.

**Fixes:**

- Ghost Companion of a player solving the end-of-labyrinth-challenge himself is now teleported out as well.
- Fixed bug which made monsters respawn multiple times.

## 2.13.11

**New stuff:**

- Made ghost companions able to solve the end-of-labyrinth-challenge for their masters.
- Added logic to prevent players from swearing.
- Made new pathfinder the default.
- Made pentagram quest depend on number of players online.

**Fixes:**

- Some Imp command is no longer broken.

## 2.13.10

**New stuff:**

- Made ghost companions see their master regardless of light/distance.
- Added logic to prevent players from spamming (might need some finetuning).
- Made exploration poles give the player an indication if he's reached it too early when looked at.

**Fixes:**

- Ghost companions should no longer be able to attack players in NOFIGHT zones.
- Ghost companions should no longer be able to attack non-purple players outside the arena.
- Final lab room clears itself after 2 minutes.
- Fixed division by zero error when a total newbie reached a pole.
- Fixed NPC looting bug which made some NPCs loot the same grave again and again.

## 2.13.09

**New stuff:**

- Exp from poles is now random and rank based - you won't get as much exp as before for a pole you couldn't have reached alone.
- Turned NPC grave looting on and added support for taking and using potions to it.
- Added a final room to all labs in which the player who wishes to solve must defeat that labs most common enemy alone.

**Fixes:**

- Finally found the bug which caused those mysterious crashes every few weeks. YAY!

## 2.13.08

**New stuff:**

- Introduced code which allows NPCs to loot graves and use the equipment in them.
- A few new god commands.

**Fixes:**

- None.

## 2.13.07

**New stuff:**

- Once again rank limits for player versus player fighting: 3 ranks for normal players, 5 ranks for officers, no limit for nobility. No attacks from one of these three classes against a member of a different class.
- Pentagram quest respawns faster.
- Random number of pentagrammas needed for a solve.

**Fixes:**

- Some spelling errors, some god commands.

## 2.13.06

**New stuff:**

- Added Armor of Defence (Soulhunter)
- Added Rainbow Belt (Soulhunter)
- Some NPC logic improvements (Soulhunter & Ishtar)

**Fixes:**

- Fixed "item under cursor vanishes and changes into something completely different"-bug (Ishtar)

## 2.13.04

**New stuff:**

- Command abbreviations: All # commands can now be abbreviated, usually to 2 characters, such as #WA for #WAVE or #T for #TELL.

## 2.13.03

**Fixes:**

- Seyan'Du Shrine bug fixed. Thanks, Warlock!
- Ghost Companions can no longer be created in the Gatekeeper's room!
- Pickaxe has been verified to indeed be an axe.
- Ghost Companions are now less chatty at creation, depending on their rank and on whether they were launched at an enemy or just created.
- Gold coins lying on the ground now have a description.

**New stuff:**

- Identified items now stay identified. #LOOK tells all.
- New skill **Warcry** for Arch Templars: Demotivates your enemies and temporarily stops them in their tracks.
- New skill **Concentrate** for Arch Harakim: Significantly reduces spell costs.
- Your own Ghost Companion now shows up in #WHO

## 2.13.00

**Fixes:**

- Librarians now ask for the right volumes

**New stuff:**

- New server! Your lag should be much better.
- GCs now know to be QUIET (it's a toggle, say it again to hear them chatter)

## 2.12.11

**Fixes:**

- Better winged boots: Thanks to Resrunu!
- NPC's GCs don't disappear after one second
- NPCs know not to curse too-immune targets
- Monsters don't spell 'stoned' players

**New stuff:**

- Lab 9 (Riddle Gorge) released
- Basement in Thief's House
- Spiders infest Kwai Clan House
- GC now has some resistance
- GCs notify their master of spells running out
- Purple PK attacks limited to +/- 3 ranks
- #LAG 0 shows the previous value
- Becoming Purple requires typing #PURPLE after killing priest

## 2.12.10

- Sense Magic now recognizes special items in the graves of your victims.
- Ghost Companions no longer try to commit suicide.
- #GTELL for talking to group members.
- Grave searching only for the authorized. Followers of the Purple One may search each others' graves, but for Followers of Skua, only the owners control access and may grant it with #ALLOW.

## 2.12.09

- Ghost Companions reintroduced.
- Quality of Seyan'Du swords adjusted.

## 2.12.08

- Speed setting bug fixed
- #SEEN <player name> tells you, roughly, when player was last online
- Guard or Priest of Purple One announce player rank increases
- #SPELLIGNORE prevents you from attacking a NPC that curses you
- #WHO shows the number of players online (can we top 21?)
- #TELL and some staff commands now take shortened player names. 'Elr' is (so far) enough to reach Elrac.
- Some rooms are now no-fight zones. No attacks possible.
- #AFK now takes an optional message telling WHY you're away.
- (Staff only) #INFO now displays more information

## 2.12.07

- Speed setting is saved when you #QUIT.
- Gold and silver nuggets can now be stepped on.
- Players in the Lizard Temple show location in #WHO.
- Ice Egg and Ice cloak melt more slowly while in backpack.
- Syleia now knows the word 'egg'.
- Emerald armor now sold in Lab 13.
- NPCs no longer answer invisible people.
- In Staff #WHO, K's for experience mean 1000, M 1000000.
- Made room for more NPCs and items (for future expansion).

## 2.12.06

- added new area Gargoyle's Nest (done by Sharra!).
- bugfix in #who.

## 2.12.05

- bugfix in merchant logic.
- reduced strength of Ice Gargoyles.

## 2.12.04

- some improvements to #who.
- some improvements to #follow.
- #withdraw and #deposit now take <gold> <silver>.
- #balance and #depot show Earth time costs.
- some internal changes.

## 2.12.03

- reduced strength of Immunity.
- made #who display more than 17 players.
- made NPCs aware of deathtraps.

## 2.12.02

- ghost-voice bugfix.
- replaced Bash by Immunity.
- added gamma correction to client.

## 2.12.00

- repair/identify are easier now on common items.
- spell-scrolls now lose value when used.
- hopefully final value for all items set.
- added ice gargolye part to the pentagram quest.
- reduced number of points needed to buy potions from the cityguards.
- better logic for random distribution of items to NPCS.
- new shop logic: added minimum/maximum prices, better distribution among bartering values.
- regeneration is now faster for low rank characters.
- added new area: underground II.
- some tweaks to NPC-decision whether to attack or not.
- added warning sign to door to gargoyle part of pentagram quest.
- made recall faster.
- added some ghosts to the former gorn clan house.
- added alternatives to becoming seyan'du (for more info, visit lab13 ;-)).
- removed another possible abuse in the arena.

## 2.11.00

- strong spells cast on a weak character will be weakened.
- activating a pentagram creates 3 enemies.
- better logic for disk flush.
- even more extensive logging of player actions.
- NPCs will now say the current time if asked.
- random distribution of useful items to NPCs.
- temple guards will now warn players with more than one unique weapon.
- luck decrease for players with more than one unique weapon.
- better logic for sorcerer grolm.
- increased strength of gatekeeper in lab13.
- better graphics for Harakim.
- added some belt.
- added some traps.
- improved fighting logic for NPCs: they turn around now if attacked from the back.
- reduced effects of unique weapons.
- some minor bug and spelling errors removed.
- added new area: Black Stronghold.

## 2.10.00

- complete rewrite of pathfinder.
- lots of bugfixes.
- reduced memory usage of server.
- keys are no longer storable in depot.
- improved luck handling, gives better messages now.

## 2.09.07

- fixed bug in pathfinder.
- added arena (almost done).
- another change to dispel (hopefully the final one): will now remove curse first, then all other spells, one at a time.
- added area effect to blast.
- improved spell logic.

## 2.09.06

- fixed bug in #depot and shops.
- changed dispel to remove curse only.
- changed "saved by the hand of god".
- fixed some bugs in shrine of seyan'du placement.

## 2.09.05

- fixed bug with former clan weapons.
- fixed bug with seyan'du shrines.
- added mana shrines to all labs.
- prevented ways to cheat in lab13

## 2.09.04

- fixed bug in lab7 water logic which caused a crash.
- changed the labyrinth logic to prevent some abuses.
- added labyrinth part 13.
- added sword of seyan'du.
- added 16 shrines of seyan'du/kwai.
- added logic for personal sword for seyan'du.
- added more ranks.
- update race change logic.

## 2.09.03

- added some ways to reward good (positive) luck.
- fixed bug in name change command.
- fixed bug in area display.
- increased basic walking speed of low rank characters.
- fixed bug in lizard temple logic.
- increased strength of pentagram quest grolms.
- fixed bug in undead part of the labyrinth which made a key NPC unkillable by harakims.
- fixed bug with shrine: no longer possible to walk through it.
- fixed another bug with shrine: will not vanish if a player donates an item.
- added part 7 of the labyrinth.

## 2.09.02

- fixed bug with lag scrolls vanishing instantly.
- fixed another bug in #gornwar.
- added a door and a note to lab6 to make the solution more obvious.
- increased the strength of the undead king in lab6 to prevent brute force solutions.
- fixed bug in pentagram and spider respawn.
- lag scrolls will vanish during teleports now.

## 2.09.01

- fixed bug in client which prevented players from loading/saving their characters in directories different than the main game directory..
- fixed bug in #gornwar, added listing to #gornwar and #kwaiwar.
- added #emote (or #me).
- fixed some bugs in new pathfinder.
- prevented drop item clan trap trick.
- fixed bug in pentagram quest exp display.
- fixed bug in NPC logic: NPCs will no longer say empty texts.
- fixed bug in requirements for crystal/titanium sword.
- added block so spiders can no longer enter the city.
- fixed bug so spiders won't attack robbers anymore.
- fixed bug in guardian which prevented loss of endurance when walking
- moved hole at steven's house.
- kills in the arena no longer give exps.
- #gold command no longer destroys current item.
- new special armor will not deteriorate anymore till the repair bug is fixed.
- fixed bug in idle detection.
- some work on strange forest (still not done, though).
- added lab6.

## 2.09.00

- added two new monster gfx.
- several bugfixes.
- added area: Strange Forest (only partially done).
- several optimizations to pathfinder algorithm (mostly untested).

## 2.08.01

- removed Ghost Companion to prevent further abuse.
- changed Stun and Curse into area spells, they will now affect all enemies fighting the caster.
- made Curse stronger.
- removed Heal from Gargoyles.
- remove HP/End./Mana effect from Rattling Eyes/Potion.
- reduced exps for pentagram quest.

## 2.08.00

- fixed bug in player vs player logic which prevented some fights wrongly.
- added logic to prevent double logins.
- fixed bug (removed wall) in pentagram quest which made a door unusable.
- fixed bug in ghost companion description.
- removed mana and heal potions from all shops.
- increased the strength of heal.
- increased the strength of blast.
- slight increase to enhance/protect/bless.
- alt-click on a free tile will now remove the magic selection .
- no mana regeneration without meditate
- removed meditate from templars.
- reduced the race max of meditate for mercenaries.
- increased the effects of regenerate, rest and meditate.
- added shrine to temples which restores mana.
- added bash (templar only skill).
- added surround hit (templar only skill - needs better name).
- added warning message to F12.
- increased visibility of yellow font.
- added even more statistics to website.
- fixed bug with clan doors.
- changed race start skills and city quests to support the new skills.
- fixed bug in spellcasters gorge which made the spellcasters attack their own ghost companions.
- fixed bug in magic maze which duplicated the graves of players.
- increased the strength of mana/healing potions.
- replaced the graphic effects for magic.

## 2.07.03

- fixed bug in clan war handling.
- removed wait and follow from clan NPCs.

## 2.07.02

- fixed bug in clan interest calculation.
- fixed bug in new connection handling.

## 2.07.01

- fixed bug in lag control (#lag).
- added clan support (two clans for now).
- added clan doors.
- added clan pentagrams.
- added clan traps.
- added clan unique weapons.
- added Purple One unique weapons.
- players will get more exps if they kill someone stronger than they are and vice versa.
- added rank limits to pentagram quest.
- added rank limits to group.
- unique weapons only usable by believers of the weapon's god.

## 2.07.00

- added lag control (#lag).
- kicked players will get a scroll of teleport to their last location.
- added pentagram quest.

## 2.06.04

- final support for deposit boxes (#depot in banks).
- added quest to get silver small ruby ring.
- added quest to get rattling fighters eye.
- added quest to get amulet from dungeon of doors.
- added dungeon of doors.
- merchants sort their inventory.
- merchants remove the cheapest items first.
- follower command attack now regarded as offensive.
- removed fee from bank (#deposit).
- newbies now get basic items (breast armor and weapon).
- another strength change of the randoms.

## 2.06.03

- added floating prices for items.
- preliminary support for deposit boxes.
- strength change of the randoms.

## 2.06.02

- removed an easy way to get free exps.

## 2.06.01

- bugfix: you can no longer open graves from a distance.
- bugfix: wall differences in mine always visible.
- golems are a bit stronger.
- gargoyles are a lot stronger.
- supporting beams age faster.
- silver rings no longer repair-able.
- some tweaks to NPC fight logic.
- basic support for followers (follow, move, wait, attack).
- added another monster.
- added labyrinth part V.

## 2.06.00

- added color to automap.
- added autohide: the walls in the background will always be visible.
- added two inventory slots for rings.
- added a bunch of rings.
- two new monsters with very nice graphics.
- fixed very minor bug in follow.
- changed ghost companion to follow the caster.
- added scroll of "teleport to tavern" (sold in the Blue Ogre).
- some tweaking to male seyan'du graphics, female counterpart to follow.
- added a second bank close to the temple.
- relocated tavern of the Blue Ogre.
- added a huge mine (follow the new street).
- added supporting beams and pick-axes for mine.
