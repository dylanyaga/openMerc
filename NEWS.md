# openMerc Update News

## 2026.11.22
The big modernization: the game plays the same, but client, server and website are rebuilt.
* **Client:** builds natively for 64-bit Windows and Linux (SDL3 instead of DirectDraw), so the
  DirectDraw DLL workarounds are no longer needed (tested under Wine; speed on real Windows
  still to be confirmed). New in-game setup screen; it
  starts in a window and goes fullscreen after login (Alt+Enter switches). On Linux,
  `make PLATFORM=linux install` adds it to the application menu.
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
