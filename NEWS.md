# openMerc Update News

## 2026.11.29
Fixes found while moving the server into classes and testing it more thoroughly.
* **Game:**
  * Three NPC conversation keywords work as written: the Magic Maze guide no longer brings up
    Jane for any "tell ...?" question, a "how powerful?" answer ("Very.") no longer replies to
    questions like "how do I get there?", and Jamil's question about wanting the amulet counts
    the word "want" as it should.
* **Server stability:**
  * A player dying with money in the hand, or using a ring part with money in the hand, no
    longer crashes the server.
  * The map view no longer reads past the top and bottom edge of the map.
* **For server admins:**
  * Build mode: dying, giving or swapping worn items while building no longer crashes the
    server, and build markers are no longer taken for items.
  * `#create` answers "Bad item number" for numbers that aren't item templates; `#shutup` with
    a number that names no character stops there.
  * Special items' names always fit their fields.
* **For developers:**
  * The whole server is built from classes now (`game()`/`app()`, entity handles, behaviour
    classes) with the game's behaviour unchanged, checked by a second golden scenario: a god running
    the god commands, every item kind and every spell, and a player shopping, banking and dying.
  * Unit tests run one process per test case, side by side, and in shuffled order.
  * Memory-safety builds: AddressSanitizer and UndefinedBehaviorSanitizer with array bounds, a
    checked build and pattern-filled locals (`make san-bin`, `make pattern-bin`).
  * Tools that extract the original sprites and convert them to RGBA PNGs (`Source/Graphics/`).

## 2026.11.23
Fixes and polish after the modernization.
* **Game:**
  * Town guards and townspeople calling for help now reach all three nearest helpers (the
    third was often missed).
  * Every Grolm and Gargoyle now gives its own death cry; before, only the pentagram and
    arena ones did.
  * "Experience until next rank" is exact.
  * Guardian Angel's description now says what the spell does: no permanent HP/mana loss at
    death, a chance to keep your items, and no regeneration while it lasts.
* **For server admins:**
  * `merc-server remove` works: it clears the NPCs and loose items and keeps the players and
    everything they carry (then `populate` brings the NPCs back).
  * The `#sprite` god command refuses set 14, which is world graphics, not a character.
  * The admin app picks gender and race with radio buttons.
  * `make install WEB_PORT=8090` sets both Caddy and a new `server.conf` to that port.
* **Client:**
  * Saving `merc.dat` can no longer lose your login key on a full disk.
  * Failed `.moa` saves and unreadable files are reported instead of passing silently, and a
    missing graphics file is caught.
  * Builds without warnings; Linux is the default build, and `build/linux/` and
    `build/windows/` are the runnable games.
* **For developers:**
  * A clean server build takes about 20 seconds instead of 3.5 minutes.
  * The server and client sources are sorted into folders with clearer file names.
  * One code style everywhere (clang-format), checked by `make check` and `make test`.

## 2026.11.22
The big modernization: the game plays the same, but client, server and website are rebuilt.
* **Client:** builds natively for 64-bit Windows and Linux (SDL3 instead of DirectDraw), so the
  DirectDraw DLL workarounds are no longer needed (tested under Wine; speed on real Windows
  still to be confirmed). New in-game setup screen; it
  starts in a window and goes fullscreen after login (Alt+Enter switches). On Linux,
  `make install` adds it to the application menu.
* **Server:** rewritten step by step in modern C++, proven against the original by a
  recorded ten-minute play session that has to come out identical after every step. One
  `merc-server` command replaces the old programs and scripts. The server runs with a console
  (`help`), as a systemd service, or in the background with `merc-server attach` to reach it.
* **Saving:** the world is now kept in a database and saved every few seconds, and at once
  after logins, trades and edits. After a crash the server simply starts again from the last
  save, with nothing half done. Checkpoints still let you go back further on purpose.
  Existing worlds are brought over automatically on the next `make install`.
* **World content as text:** the templates, the map and the placed items are in `content/`,
  readable and editable files; a new world is made from them.
* **New website:** status, who's online, rankings and character pages are now live from the
  game; it works on phones and is served with HTTPS (Caddy).
* **New admin app** (replaces the web World Builder): logins with roles (admin, builder,
  moderator), every change in an audit log; edits character and item templates and players
  through the running server, including the `.moa` download.

## 2017.08.25
* Have updated web based World Builder to include Player Editor, allows for saving of .moa files from the web and editing of every aspect of a player character.
* Updated the Barkeeper of the Tavern of the Blue Ogre to sell Forest Scrolls - something that is long overdue.
* Updated Forest Scrolls to no longer be destroyed upon Shopkeeper Purchase.

## 2017.08.09
Working on having everything easily set up (e.g., 1-click build & deploy).
Working on more webpages, going to pull from original source via Wayback machine.

## 2013.03.22
Initial upload of source code.
