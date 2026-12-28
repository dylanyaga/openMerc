# openMerc Studio

Studio is the editor for the world of *Mercenaries of Astonia v2*. It opens the server's content files and
shows the whole map the way the game draws it, with the game's own sprites. You paint the ground, walls and
weather, place and edit items and NPCs, name areas, change crafting recipes and bring in new graphics, then
save. Studio writes the same text files the server reads, so a `git diff` of the content folder shows only what
you changed.

![Studio: the NPCs workspace: the town, the list of everybody in it, and what Jamil is and does](docs/studio.png)

## What you can edit

- **Terrain Builder**: the background (a tile's ground sprite) and the foreground (its second sprite: walls, trees, objects) and the decorations over it, with pencil, rectangle fill, fill, eyedropper and selections.
- **Decorations and tables**: scenery that does nothing (a shield on a wall, a book on a table) is a picture on the tile, moved by pixels to where it belongs; a foreground tile can be marked as a table that things can be put on, at the height of its top.
- **Move**: select background, foreground, items and NPCs by checkbox and move, copy, cut, paste or delete them, whole map sections at once.
- **Flags**: the movement, sight, indoors and other flags of tiles, one flag across many tiles at once.
- **Zones**: the weather zones painted on the map, their effects and each season's weather.
- **Areas**: the named regions the game announces ("in the Temple of Skua").
- **Items**: every placed item and every kind of item, with all fields.
- **NPCs**: every character on the map and every kind of character. Change a kind and all of its NPCs change.
- **Quests**: what NPCs ask of players and what they give for it.
- **Dialogue**: what NPCs answer when somebody talks to them, and the labyrinth's riddles.
- **Recipes**: the crafting books and the soulstone's equipment.
- **Players**: the players of a server's world, changed through the server, running or stopped.
- **How things look**: an item or NPC can have an `alpha` (0 to 255, how see-through it is drawn; 0 = not set, solid)
  and a `tint` (a colour its sprite is multiplied by). Set them in the item or NPC form: for example alpha 200 and
  a green tint make a ghost. The map in Studio shows the result. What can be seen through throws no shadow in the game.
  An item that gives light also has a `light colour` (not set = that of a flame).
- **Graphics**: bring in your own PNG files as new sprites, cut a sheet into sprites, or pick sprites out of the
  original game's packaged graphics (or another Astonia client's) with tick boxes. Every sprite has a name, which can be
  changed.

## Getting it

Studio needs the content folder of the server (`Source/Server/content`) and the game's sprites
(`Resources/Sprites`). It finds both from where it was built. If it can't find them,
because the program was copied elsewhere, it asks you for them (the top folder of openMerc leads to both) and remembers
your answer.

Linux:

    sudo apt install libsdl3-dev
    cd Source/Studio
    make run
    make install-desktop           # optional: adds Studio to the application menu

Windows (built on Linux with MinGW; the first build downloads the SDL3 files):

    sudo apt install g++-mingw-w64-x86-64 curl
    make PLATFORM=windows          # build/windows/openmerc-studio.exe, with SDL3.dll beside it

`--content DIR` and `--gfx DIR` point it at other folders. `--at X,Y --zoom Z --screenshot FILE.png` draws one picture
and quits. `make test` runs the unit tests.
`make test-deep` runs them and opens every workspace with AddressSanitizer and
UndefinedBehaviorSanitizer, then fuzzes the file readers (needs clang; about
ten minutes; without a display the screens are skipped).

## A first session

1. Start Studio. The map opens on the town. Scroll by dragging with the right or middle mouse button; zoom with
   the wheel. Press **Ctrl+F** to jump to a place, an area, an item or an NPC by name or number.
2. Pick a workspace on the left rail (Terrain Builder, Move, Flags, Zones, Areas, Items, Pentagrams, Portals, Spawners, Loot, Poles, Shrines, NPCs, Quests, Dialogue, Recipes, Art, Players). Each offers only the tools
   it needs, and the line over the map says in words what the next click does.
3. In the Terrain Builder, choose the Pencil, pick a sprite in the grid and click or drag on the map. **Ctrl+Z** undoes,
   **Ctrl+Y** redoes. A drag is one step.
4. Click an item or an NPC to edit its fields in the right panel; **Apply** makes the change (one undo step).
5. **Ctrl+S** saves. *File > Unsaved changes* lists what a save would write.
6. **Ctrl+P** (*File > Push to server*) saves and has the server load the files, also while people play. The game
   stops for about two seconds. New and changed NPCs come after ten seconds, doors and switches are as the files have
   them, and what players dropped stays. When no server runs, the changes go into its world for the next start. Which
   server that is, you set in the Players workspace; it has to be on this machine. (`merc-server load-content` in a
   terminal does the same.)

## Adding something new

Five workspaces have a "New" button at the top of their list (*New item...*, *New NPC...*). Each walks you through it: what kind, what it
starts from (an existing one of that kind), its look and name, the settings that matter for it, and a summary.
Then you click the map to place one (Esc stops). Finishing makes a new kind, unless one that is there will do: an NPC, a
spawner, an item giver or a portal that only has its own name or settings is placed from the kind it is like.

| Workspace | Kinds |
|---|---|
| Items | weapon, armor or jewellery, potion or food, skill, attribute and point scrolls, key, door, light, decoration |
| Loot | gives one item, gives one at random, gold chest, personal chest, silver candle, water pot, sword stone |
| Spawners | skull, grave, crystal, spider web, green ball, and the others |
| Portals | the recipes (hole and ladder, portal pair, one way, ...); each end an existing portal or one with its own look. Click once for the first end, again for the second |
| NPCs | monster, guard, merchant, townsperson, with a strength level that scales attributes, pools and skills |

## Keeping your work safe

- **Backups**: before a save overwrites or deletes anything, Studio copies those files to
  `content/.studio-backup/<date-time>/` (the newest 20 saves are kept; the folder ignores itself in git).
  *File > Undo last save* puts the files of the last save back, and removes the files it created.
- **Saves are all or nothing**: every file is written to a temporary name first and renamed into place only when all
  of them were written. If anything fails, nothing is changed and everything stays unsaved.
- **Checks before it changes anything**: an edit the server would refuse is refused in the form with the reason. Studio
  opens only a folder that has a map of chunk files, and tells you when it cannot write to it.
- **A running server**: if a `merc-server` is running, Studio says so when it opens and after each save, because the
  server does not see the change until you push it (Ctrl+P).
- Quitting or reloading with unsaved changes asks first.

## Adding new art

The **Art** workspace takes new pictures into the game. *Add art...* asks four things:

1. **What it is**: a still object, an object with two states (off and on), or an animation of 2, 4, 5, 8 or 64 frames; ground tiles; walls and trees; or a character.
2. **The pictures**: PNG files (several at once, taken in the order of their names), a folder, one sheet cut into
   equal cells, or another client's graphics pack and the number of the first picture.
3. **How they fit**: remove the background colour, trim the empty edges and place it on the tile, scale it to a
   height, nudge it. The preview shows it on the ground beside a character. All frames of an animation are fitted
   together, so it does not jitter. Sizes are rounded up to whole 32 pixel blocks, which the game needs.
4. **A name**, used in Studio.

**Ground tiles** (the Background) are 32 x 32, or 32 x 16 for the diamond alone; a wider picture is scaled down.
Everything outside the game's diamond is cut away. Add one or many at once (a sheet is handy); the preview covers the
ground with them so you can see where the edges meet.

**Decorations** are the Terrain Builder's third tab: any picture, put on a tile with the Pencil or Rectangle fill. Choose one with Select, then drag it or use the arrow keys (Shift: 8 pixels); the form has boxes for the pixels and buttons that hang it on a wall's left or right face or put it on a table. An item that does nothing can be turned into one from its right-click menu, staying where it is drawn. **Tables**: with foreground tiles selected, *Things on it* says whether players can put things there, and how high.

**Walls and trees** (the Foreground) each get a lowered picture, which the game and Studio draw while walls are hidden.
Studio cuts it from yours: *Height when walls are hidden*, in the *Fit* step, says how much of it stays. If you have
lowered pictures of your own, tick *Every second picture is the lowered version of the one before*. New walls keep their
placing unless you ask for the edges to be trimmed. A wall only blocks on tiles with the sight and move flags: paint
those in the Flags workspace. For a table, take the tick from *Lower it while walls are hidden*:
it then looks the same all the time. **Objects never get a lowered picture**: a lamp or a campfire looks the same, and
goes on burning, while walls are hidden.

*Paint in Terrain Builder* takes a new tile or wall into the brush.

**Light and shadow**: an object or a wall also says what it is to the light: a thing that throws its outline as a shadow,
a wall, a window, an arch (a window with its shades painted in), a shut door, a fence (which way it runs), or something
that throws no shadow. For what shines, click on the flame in the picture; if it does not stand in the middle of its tile,
click where it touches the ground, and its shadow starts there. The game goes by this, not by the look of the
picture.

**A character** is a person or monster with every animation: 392 pictures. In file names the last number says which
picture it is, counted from the character's first: 0 to 447, with gaps (`000.png`, `walk_066.png`). Names as in
the game's own folders (`walk/up.1.png`, for example a recoloured copy of a game character) work too, and so do the
numbers of the original client's sprites (`14288.png` onwards) and a graphics pack with the character's first picture
number.

| numbers | what |
|---|---|
| 0, 8, 16 ... 56 | standing, one picture for each of the 8 ways |
| 64 to 127 | walking, 8 pictures each way |
| 128 to 191 | the 16 turns, 4 pictures each |
| 192 to 447 | 8 actions (attack, pick up or drop, surround attack, other attack, bow, wave, give or use, skill), each 4 ways of 8 pictures |

After fitting, the **Check** step plays every animation at once. Missing pictures are marked red. Click an animation to
see it picture by picture: replace one, read the files again after repainting them, or nudge the animation (or a single
picture) left, right, up or down. A set may be incomplete (the spiders have only 168 pictures: they never
bow or wave); the game draws nothing where a picture is missing. To start from an existing character, choose it
and press *Open folder*: copy the folder, repaint the pictures and give the wizard your copy.

*Create NPC...* opens the NPC wizard with the new character. *Create item...* opens the item wizard with the picture (and the animation) already set. A sprite is one line of
the list, with all its pictures: one that has several, such as somebody in chains from Sprite Studio (one for each wall) or a
door with a key's star on it, has a slider beside it, and the picture you see is the one that is used. The pictures are
written to `Resources/Sprites` at once ([what is in that folder](../../Resources/Sprites/README.MD)). Start the client again to
see new pictures in the game.

**Names**: a new picture is saved under the name you type, in the folder of its kind: "Lamps/Old lantern" for an object
becomes `things/lamps/old_lantern.png`. The Art page's *Name* box renames any sprite with all its files, and what is on
the map keeps its picture. A character's name there is what Studio calls it; its folder stays.

**Other pictures**: *Replace pictures...* shows a sprite's pictures and takes new files for some or all of them. The old ones
stand beside the new until you confirm, and are then kept in `Resources/Sprites/.removed/`. The sprite keeps its name, so
everything that uses it shows the new pictures. For a character, copy what you want to change from its
folder (*Open folder*), with the folders the files lie in: `walk/up.1.png` says which picture it is. A character that
Sprite Studio draws is changed there.

**Variants**: *Create variant...* makes a sprite that looks like the chosen one, under a name of its own: a snowy wall, a
blue lamp. Then replace the pictures that are to be different. Everything else stays that of the
sprite it was made from, and changes with it. For a character the same button is called *Copy character as...*: a guard with
another cloak.

**Removing**: a sprite can be removed when nothing uses it: its files move to `Resources/Sprites/.removed/`. *Used by* lists the
map, the items, the NPCs, other sprites and the game itself, which draws some by name (coins, blood, spell icons). Tick
*Only sprites without a known use* to see what is left over. A look that a god has given somebody in a running world
with `#sprite` is not known to Studio.

## Bringing in graphics

Press *Choose...* below an item's picture and open *Import a new sprite* at the top:

- **One PNG**: give the file or press Browse, type a name such as `items/potions/blue` (without one it is called like the
  file) and press *Import and use*. Pictures can be up to 512 pixels on a side. A sprite stands on its bottom middle; a floor sprite
  is 32 x 32 with the 32 x 16 diamond in its lower half.
- **A sheet**: the same file can be cut into a grid of equal cells, one sprite each (`vase_1`, `vase_2` ...); empty cells are skipped.
- **A graphics pack**: *Import from a graphics pack* reads a folder holding `gx00.idx/.dat`, `pnglib.idx/.dat` or loose
  `NNNNN.png/.bmp` files, the original game's or another Astonia client's. Its pictures show as thumbnails; tick the
  ones you want and press *Import*. They become new sprites, `things/pack_1234`, to be renamed on the Art page. The
  original's magenta background becomes transparent.

Imported pictures are written into `Resources/Sprites` through temporary files, so a failed import leaves no half
sprite behind and never replaces an existing one.

## Changing the icons

Every icon, the tools and the workspace rail, can be replaced by a PNG of your own: put `pencil.png`, `terrain.png` and so
on in the `icons/` folder (the names are in `icons/README.MD`) and choose *View > Reload icons*. White or light grey
line art on a transparent background works best, since Studio tints it. An icon without a file keeps its drawn picture.

## Everyday keys

| | |
|---|---|
| right or middle drag | scroll (a right click that does not move opens the menu) |
| mouse wheel | zoom |
| V, B, R, F, I, X, W, M, A | Select, Pencil, Rectangle, Fill, Pick, Rectangle select, Wand, Place, New area |
| Ctrl+F | go to a place, area, item or NPC |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+S | save |
| Ctrl+P | save and push to the server |
| Ctrl+C, Ctrl+X, Ctrl+V | copy, cut, paste a selected region |
| Esc | stop what is going on, then deselect |
| H, T, O, N, C, G | hide walls, see-through walls, light, area names, NPCs, grid |
| right click | a menu for what is under the cursor |

The full list of tools, keys and forms is in the reference below.

## Reference

### Workspaces

Studio has one screen per kind of work. The rail down the left side (or Ctrl+1 to 9 and 0, or the Workspace
menu) switches between them. Each offers only its own tools, a list on the left to choose from and a
form on the right for what is chosen; the strip over the map says in words what the next click does
("Flags - Pencil - set MOVEBLOCK") and holds the toggles of what the map draws. Each workspace starts with
the overlays it needs and remembers the toggles you change in it. Undo, Redo, Save and what is unsaved
are the row at the top of the left panel, the same everywhere.

| Workspace | For | Tools | Left panel | Right panel |
|---|---|---|---|---|
| Terrain Builder | the ground and what stands on it | Pencil, Rectangle fill, Fill, Eyedropper, Select, Rectangle select | the Background / Foreground / Decoration tabs, the sprite grid, brush size, Variants | the clicked tile, a selection |
| Move | parts of the map | Select, Rectangle select | checkboxes: Background, Foreground, Decoration, Items, NPCs | the selection; right-click sends things to the Terrain Builder, Items or NPCs |
| Flags | one flag on many tiles | Select, Wand, Rectangle select, Pencil, Rectangle fill, Fill | the flags: click one to paint it, a box tints it on the map; a flag filter for selecting | the selection: flags set or clear for all of it, zone |
| Zones | the weather zone of each tile | Select, Wand, Pencil, Rectangle fill, Fill, Eyedropper | the zones | the zone's name, effects and each season's weather (editable) |
| Areas | the named areas | Select, New area | the areas, with a search box | the area's name, wording and corners |
| Items | placed items (not pentagrams) | Select, Place, Rectangle select | the kinds of item or the items on the map, filtered | the item's fields |
| Pentagrams | the pentagram items | Select, Place, Rectangle select | the level of a new pentagram, the kinds or the pentagrams on the map (number, level, place) | a pentagram's number and level, what the level calls up and what solving is worth; several at once get one level |
| Portals | holes, ladders, portals, floor traps | Select, Place, Rectangle select | every portal by kind of link (problems marked), filter; Alt+click jumps to where one leads (or back to it). The map draws the selected portal's line ("Also draw the way back" adds the return). A portal counts as leading back when the way goes round through further rooms; the form lists the steps. "New portal..." picks the recipe (hole and ladder, magic portal pair, disguised floor tile and ladder, object pair, floor trap and wall portal, one way) and each end; Place then puts them down | where it leads (type it or "Pick on the map"), the portals near there and whether they lead back. Place: click for the first end, click again for where it leads; both ends are made leading to each other in one undo step |
| Spawners | skulls, graves, crystals, spider webs, green balls, the prisoner | Select, Place, Rectangle select | the spawners by kind, what each calls up (by name), filter, only the ones with a problem; kinds | the kind's own fields: what it calls up, picked by name, group, most alive, mine walls that must stand (type or "Pick" on the map; red where none stands), the item a huge skull needs. "New spawner..." walks through type, look (existing or new sprite) and name, what it spawns and settings, then you place it. A new mine skull starts with no walls and a new crystal with a group of its own. Graves, webs, green balls and crystals can name what they spawn; webs and green balls also their guard count and pace. On the map: where a huge skull's creature appears, the mine walls of a skull |
| Loot | flowers, mushrooms and chests that give one item, chests that pick one at random, gold and personal chests, silver candles, water pots, the sword stone | Select, Place, Rectangle select | the item givers by kind, what each gives (by name), filter, only the ones with a problem; kinds | the kind's own fields: the item it gives, a treasure chest's list to pick from, gold, the item a water pot needs, mine walls that must stand for a flower or chest to come back (type or "Pick"); below it every prize with its chance |
| Poles | the experience poles | Select, Place | the poles by bit with their experience and place, filter, only the ones with a problem; New pole | name, average experience, the bit it is remembered by (and "Use free bit" when another pole shares it), what a player gets. New pole: click the map, it gets the next free bit and a name made from it |
| Shrines | the shrines of Kwai that strengthen a Seyan'Du's sword | Select, Place | the shrines by bit with name and place, filter, only the ones with a problem; New shrine | name, the bit (and "Use free bit"). New shrine: pick the side the door is on (North, East, South, West), name it, click the map: the whole room is built (floor, walls, door, two candles, the shrine, flags) and the shrine gets the next free bit, so it counts for every Seyan'Du's tally |
| NPCs | characters on the map | Select, Place | the NPCs or their kinds, filtered | the NPC's place and own values, or the kind's fields |
| Quests | what NPCs ask for and give | none: the quest's form fills the middle | the quests, New, Duplicate, Delete | what is wrong with it, its NPCs on the map |
| Dialogue | what NPCs answer, the riddles, the notes on the labyrinth's switches | none: the answers fill the middle | Words, Riddles, Switch notes; the topics, New, Delete, a search box | what is wrong with it, who knows it, a sentence to try |
| Recipes | crafting | none: a table editor fills the middle | the books and the soulstone's list | what the book is for |
| Art | pictures that have a name (see [Adding new art](#adding-new-art)) | none: the pictures fill the middle | the art, Add art, Open folder, only those without a known use | its name, what it is to the light, what uses it; use it, replace its pictures, create a variant, remove it |
| Players | the players of a server's world | none: the player's record fills the middle | which server, and its players | who it is, the login file, new login keys |

### Controls

| | |
|---|---|
| right or middle mouse drag | scroll (a right click that does not move opens the menu) |
| mouse wheel | zoom around the cursor (1/16 to 4; below 1/2 the map is shown as one picture, a pixel per tile) |
| hover over a tile for half a second | a tooltip with its place, background, foreground, flags, zone and items |
| click | with the Select tool: an item or NPC (if the workspace selects them), else a tile; press and hold on a tile (floor, wall, flags), item or NPC and it follows the cursor, let go to drop it (a selected tile moves with the whole selection; one undo step) |
| Esc | stops what is going on: a pencil stroke (taken back), a dragged rectangle, a grabbed tile, item, NPC or area edge (it stays where it was), a kind on the cursor, a paste; with nothing going on it deselects |
| hold Q | with a paint tool or the wand: the Select tool while held, to grab and move a tile, item or NPC without changing tool |
| Ctrl+F | Go to: a tile ("x,y"), or an area, item or NPC by name or number; the map centres there |
| right click (no drag) | a menu for what is under the cursor: item (edit, duplicate, delete), NPC (edit, duplicate, take off), area (edit, delete), tile (select, use as brush, clear) |
| Home | back to the town |
| H | hide all walls and trees (each drawn as its lowered picture) to see what is behind them |
| L | the Flags workspace: a coloured tint per map flag (indoors, death trap, ...), several at once |
| N | the area names, written on the map where they fit (the status bar names the areas under the cursor) |
| T | walls see-through instead of hidden |
| O | light: the tiles lit by placed items (candles, lamps, fires), worked out as the server does: tile by tile along the light's own sight, so walls stop it |
| C | NPCs: the characters on the map, drawn with their sprites |
| G | grid |

### Editing

The sprite grid has a folder menu, whose first entry is *On the map already* (what the map uses in that layer), and a box
to search all folders by name. An item's sprite fields have a chooser that works the same way. Every picker shows its sprites in cells of one size, 64 x 96
pixels at zoom 1, at the game's scale (a floor is as small next to a lamp post as in the game, both standing on the
cell's bottom middle; the few bigger sprites shrink to fit); the zoom slider enlarges them all. Tool icons can
be replaced by PNGs in `icons/`. A sprite clicked in the grid goes into the brush and never changes the
tool: pick Pencil, Rectangle or Fill to paint.

| | |
|---|---|
| V Select, X Rectangle select, B Pencil, R Rectangle, F Fill, I Pick, M Place, W Wand, A New area | the tools, in the workspaces that have them (Pick takes the clicked tile's value, then switches to the Pencil) |
| Pencil | click or drag: a square of 1x1 to 9x9 tiles |
| Rectangle | drag |
| Fill | the connected tiles that hold what the clicked one holds (refused above 250,000 tiles) |
| Flags | sets or clears one flag bit on the tiles; that flag is tinted on the map while you paint |
| "No background (erase)", "No foreground (erase)", "No decoration (erase)" | the brush then removes what is there |
| "Variants" (background) | grass, street, parquet, stone, jungle and a few more grounds put down one of their look-alikes; untick it for the exact sprite. Which grounds do, a `paint` line in the sprite's file says ([Sprites](../../Resources/Sprites/README.MD)) |
| Ctrl+Z, Ctrl+Y (Ctrl+Shift+Z) | undo, redo (a drag is one step) |
| Ctrl+S | writes every changed file into the content folder (chunks, items, NPCs, areas, quests, dialogue, recipes; a chunk that became empty loses its file) |
| Ctrl+P | saves, and has the server load the content folder (*File > Push to server*) |

#### Select by layer, the wand

The selection tools take their layers from the checkboxes Background, Foreground, Decoration, Items and NPCs (each
workspace has those it can select) and an optional flag filter (only tiles carrying the chosen flags); Shift adds, Ctrl
removes (and never adds). The wand (W) selects connected tiles. The selection panel changes all selected tiles at once: flags, background,
foreground or zone, whichever the workspace is for.

#### Areas

In the Areas workspace click an area's name (or anywhere inside it, or its entry in the list) with the
Select tool: its box appears with eight handles (corners and edges) to drag. The New area tool (A)
drags out a rectangle for a new one. The form edits the name, wording and corners; Delete removes it.
Ctrl+S writes `content/areas.toml` (then Ctrl+P brings it to the server).

#### Players
The Players workspace lists the players of a server's world. Players are not content: they live in the server's
database, so every change goes straight to the server when you press *Apply*. Undo and Save do not
affect it. The server writes every changed value to its log.

Studio runs `merc-server` for this. It passes the question on to the server that runs on that world, or opens the
database itself when none does. *Server* names both; they start as this checkout's `Source/Server/merc-server`
and its world in `Source/Server/run`. For a server on another machine, put the way there in front:
`ssh me@example.org /srv/merc/merc-server`, with a key that needs no password typed.

You can set a player's name, looks, stats, experience, gold, temple, flags and counters. Where they stand, what they
carry and whom they fight belongs to the running game. *Save login file...* writes the `.moa` file a client needs
to play the character; *New login keys...* makes the old file useless, for when it was lost or given away.

#### Quests

The Quests workspace edits `content/quests`: who gives a quest and who takes it
back, its ranks, how often it can be done, which quests come before it, what the
NPC says, what the player has to do and what they get. "New quest" starts an
empty one; it can be written bit by bit. A quest the server would refuse is red
in the list, and the right panel says why. Ctrl+S leaves such a quest out (it
stays unsaved) and writes the others; when quests contradict each other (two
that wait for each other), none is written until that is put right.

Quests that collect or deliver need a quest item: "Create quest item" makes
one that looks like an item there is. If the NPC also carries that ordinary item,
choose it under "Instead of": a player on the quest finds only the quest item, and
everyone else the ordinary one. "Check map" lists the quests whose NPC, item or area
is gone.

#### Dialogue

The Dialogue workspace edits `content/knowledge`. A topic is what NPCs know about: an
NPC answers its own topic ("What it knows about" in its form) and what everyone
knows, up to its level. An answer has the words that must be said, those that may
be said with it (`?` and `!` are the marks, `$` the NPC's name), what the NPC says
(`%s` is the name of who asks) and, for some, what it does. "Try it" on the right
shows what the chosen NPC would say to a sentence.

"Words" holds the words an NPC ignores and the synonyms,
"Riddles" what the labyrinth's riddlers ask, "Switch notes" what is written on its
switches. As with quests, Ctrl+S leaves out what the server would refuse.

#### Recipes

The Recipes workspace edits the crafting books and the soulstone's equipment as tables: a row's base,
ingredient and result are chosen from a filtered list of items, or it refuses with a text; the
miss text is told when no row fits. A change the server's reader would refuse is refused. Ctrl+S writes
only the books that changed into `content/recipes`.

#### Rectangle select, cut, copy, paste, move

Tool X: drag a rectangle (tiles, the items and the NPCs on them). Ctrl+C copies it, Ctrl+X cuts it (the
tiles are emptied, the items deleted, the NPCs taken off the map), Delete cuts without keeping it,
Ctrl+V then shows the clip under the cursor and every click stamps it (Esc stops). Dragging inside the
selection moves it. Each is one undo step. A pasted copy of an NPC is a new NPC of the same kind; a cut or a
move carries the same one to the new place.

#### Kinds, NPCs and items

What a thing is and where it stands are two records. A **kind** (`char_templates/`, `item_templates/`) says what a
guard or a torch is. Each one **placed** in the world (`npcs/`, `items/`) names its kind, its place and the few values
that are its own; everything else follows the kind, so a change of the kind changes all that are placed.

- **Own values of an NPC**: its name and texts, belongings, friends and enemies, and where it wanders. Of an item: its
  name and texts, picture, whether it is switched on, and single data slots. The form marks each with "Own value" and has
  *Reset to kind* beside it. The rest is there to read, under "From the kind (read-only)".
- **Edit kind** goes to the kind's form, which says how many are placed and where. **Create kind from it**
  splits one off, when it should be stronger or look different from the others.
- An NPC that is the only one of its kind is edited together with it, in one form.
- The NPCs list shows either "On the map" or "Kinds" (with level and how many are placed). Click a kind, then an empty
  tile, to place one. Duplicate, or copying and pasting a rectangle, makes a new NPC of the same kind; cutting and
  pasting moves the same one.
- *Remove from map* or Delete removes the NPC; its kind stays. Studio says so when the game, a spawner or another NPC
  needs that very NPC.

Drag an NPC to move it: it keeps its number, which the game may know it by.

#### Placed items

Click an item (Select or Place tool) to select it, drag it to another free tile to move it (the outline
is green where it may go, red where not). The Item panel shows its fields: edit them and press
Apply (one undo step); "Add a field..." lists every field the item files use. Delete removes the
item, Duplicate puts a copy on a free tile nearby with the next free number, and the Items workspace lists the kinds: pick one, then click a free tile to place it (Esc stops). Walls, trees and tables are not items: they are painted in the Terrain Builder ("Ready-made objects": a sprite whose file says what it blocks is painted together with its flags). A new pentagram gets the next pentagram number and the level set in the Pentagrams workspace. The list of kinds can be cut by item driver, that of NPC kinds by group (placed on the map, monsters, named people...). In the forms the attributes, skills, worn places, an NPC's phrases and data slots, and an item driver's data slots show their meaning.
A new picture becomes a sprite in the item form: *Choose...* below its picture opens the sprites, with *Import a new sprite*
at the top (see [Bringing in graphics](#bringing-in-graphics)). It is written to `Resources/Sprites` at once, can be chosen
everywhere and goes into the client's package with the others.
Ctrl+S writes the item files as `merc-server dump-content` does (`items/NNNNNN-name.toml`,
renamed when the name changes, removed when the item is deleted). One item per tile, none on
tile 0,0: the server's `load-content` refuses anything else.

Quitting or reloading with unsaved changes asks first.

### More tools

- **Zones workspace**: the chosen zone's name, always-on effects and each season's weather (chance, hours, effects) are edited in the right panel; Apply makes it the zone (one undo step, refused unless the server reads the file back), New zone adds one, Delete zone removes one nothing is painted with. A save writes the changed zone files and removes the old file of a renamed or removed zone.
- **Right-click menus** also on sprite cells (use as brush, copy the name, select all tiles that use it, replace all uses with the brush sprite), rows of item and NPC kinds (place, copy the number) and recipe rows (copy into the new row, delete).
- The minimap shows the map as the main view turned a quarter, not skewed: y across, x down (a Grid | Isometric switch in its corner chooses the drawing: the diamond is what the main view uses); the yellow box is what the main view shows.
- **File > Unsaved changes** lists the files a save would write; **Edit > Check map** lists missing pictures, unknown zones, NPCs in walls or sharing a tile and doubled area names (click one to go there); **View > Minimap** shows the whole map in a corner (click or drag to go there).
- Sprites are chosen by name: type words (`blue potion`) to search all folders, or pick a folder from the menu. The brush paints the background with sprites of `ground/` and the foreground with those of `scenery/`. *Show every stage* adds the later pictures of an animation or of wear.
- Hovering a sprite in a picker shows its name, what uses it and the picture at true size with its dimensions. The sprite chooser's import can also cut a sheet PNG into a grid of equal cells, one sprite each (empty cells skipped).

## Credit and licence

Studio is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](../Server/LICENSE.MD) asks.
