# openMerc Studio

The game's editor. This first version loads the whole world from the server's content
files (`Source/Server/content`: the 1024 map chunks, the placed items, the weather zones)
and lets you scroll around it, drawn the way the game draws it (isometric, the game's own
sprites and draw order). You can paint the tiles' flags, floor sprite, object sprite and weather
zone and save the changed chunk files back; they are written exactly as `merc-server
dump-content` writes them, so a git diff shows only your edits. Load them into a world with
`merc-server load-content` (server stopped).

Linux, SDL3 + Dear ImGui (`Source/third_party/imgui`).

    sudo apt install libsdl3-dev
    make          # builds build/linux/openmerc-studio
    make run
    make test

It finds `Source/Server/content` and `Resources/Graphics` (the sprites, one flat folder of NNNNN.png) from where it was
built; `--content DIR` and `--gfx DIR` point it elsewhere.
`--at X,Y --zoom Z --screenshot FILE.png` draws one picture and quits.

## Workspaces

Studio has one screen per kind of work. The rail down the left side (or Ctrl+1 to 7, or the Workspace
menu) switches between them. Each offers only its own tools, a list on the left to choose from and a
form on the right for what is chosen; the strip over the map says in words what the next click does
("Flags - Pencil - set MOVEBLOCK") and holds the toggles of what the map draws. Each workspace starts with
the overlays it needs and remembers the toggles you change in it. Undo, Redo, Save and what is unsaved
are the row at the top of the left panel, the same everywhere.

| Workspace | For | Tools | Left panel | Right panel |
|---|---|---|---|---|
| Terrain | the ground and what stands on it | Select, Pencil, Rectangle, Fill, Pick, Rectangle select | Floor or Wall/object, the sprite grid, brush size, Variants | the clicked tile, a selection, a clicked item or NPC |
| Flags | one flag on many tiles | Select, Wand, Rectangle select, Pencil, Rectangle, Fill | the flags: click one to paint it, a box tints it on the map; a flag filter for selecting | the selection: flags set or clear for all of it, floor, object, zone |
| Zones | the weather zone of each tile | Select, Wand, Pencil, Rectangle, Fill, Pick | the zones | the zone's name, effects and each season's weather (editable) |
| Areas | the named areas | Select, New area | the areas, with a search box | the area's name, wording and corners |
| Items | placed items | Select, Place, Rectangle select | the item templates, filtered | the item's fields |
| NPCs | characters on the map | Select, Place | the NPCs or the templates, filtered | the NPC's fields |
| Recipes | crafting | none: a table editor fills the middle | the books and the soulstone's list | what the book is for |

## Controls

| | |
|---|---|
| middle or right mouse drag, or Space + left drag | scroll |
| arrow keys or WASD (Shift: faster) | scroll |
| mouse wheel | zoom around the cursor (1/16 to 4; below 1/2 the map is shown as one picture, a pixel per tile) |
| hover a tile for half a second | a tooltip with its place, floor, object, flags, zone and items |
| click | with the Select tool: an item or NPC (if the workspace selects them), else a tile; press and hold on a tile (floor, wall, flags), item or NPC and it follows the cursor, let go to drop it (a selected tile moves with the whole selection; one undo step) |
| Esc | stops what is going on: a pencil stroke (taken back), a dragged rectangle, a grabbed tile, item, NPC or area edge (it stays where it was), a template on the cursor, a paste; with nothing going on it deselects |
| hold Q | with a paint tool or the wand: the Select tool while held, to grab and move a tile, item or NPC without changing tool |
| Ctrl+F | Go to: a tile ("x,y"), or an area, item or NPC by name or number; the map centres there |
| right click (no drag) | a menu for what is under the cursor: item (edit, duplicate, delete), NPC (edit, duplicate, take off), area (edit, delete), tile (select, use as brush, clear) |
| Home | back to the town |
| H | hide all walls (every object that blocks sight; trees stay) to see what is behind them |
| L | the Flags workspace: a coloured tint per map flag (indoors, death trap, ...), several at once |
| N | the area names, written on the map where they fit (the status bar names the areas under the cursor) |
| T | walls see-through instead of hidden |
| O | light: the tiles lit by placed items (candles, lamps, fires), worked out as the server does: tile by tile along the light's own sight, so walls stop it |
| C | NPCs: the character templates that stand on the map, drawn with their sprites |
| G | grid |

## Editing

The sprite grid offers only sprites a tile or an item uses (tick "every sprite" for all but the characters'); an
item's sprite fields have a chooser with those and the numbers kept for new sprites (tick "also the sprites nothing
uses yet" for the rest, the interface pictures too). Every picker shows its sprites in cells of one size, 64 x 96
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
| Object with sprite 0 | removes the object |
| Floor "Variants" | grass, street, parquet, stone, jungle and a few more grounds put down one of their look-alikes (the rule of the game's build mode, `Common/ground.h`); untick it for the exact sprite |
| Ctrl+Z, Ctrl+Y (Ctrl+Shift+Z) | undo, redo (a drag is one step) |
| Ctrl+S | writes every changed file into the content folder (chunks, items, NPCs, areas, recipes; a chunk that became empty loses its file) |

### Select by layer, the wand

The selection tools take their layers from the checkboxes Tiles, Items and NPCs (each workspace starts
with its own) and an optional flag filter (only tiles carrying the chosen flags); Shift adds, Ctrl
toggles. The wand (W) selects connected tiles. The selection panel sets or clears flags, floor, object
and zone for all selected tiles at once.

### Areas

In the Areas workspace click an area's name (or anywhere inside it, or its entry in the list) with the
Select tool: its box appears with eight handles (corners and edges) to drag. The New area tool (A)
drags out a rectangle for a new one. The form edits the name, wording and corners; Delete removes it.
Ctrl+S writes `content/areas.toml` (then `merc-server load-content` with the server stopped).

### Recipes

The Recipes workspace edits the crafting books and the soulstone's equipment as tables: a row's base,
ingredient and result are chosen from a filtered list of item templates, or it refuses with a text; the
miss text is told when no row fits. A change the server's reader would refuse is refused. Ctrl+S writes
only the books that changed into `content/recipes`.

### Rectangle select, cut, copy, paste, move

Tool X: drag a rectangle (tiles, the items and the NPCs on them). Ctrl+C copies it, Ctrl+X cuts it (the
tiles are emptied, the items deleted, the NPCs taken off the map), Delete cuts without keeping it,
Ctrl+V then shows the clip under the cursor and every click stamps it (Esc stops). Dragging inside the
selection moves it. Each is one undo step. An NPC is a character template, so it exists once: a copy
does not duplicate it, only a cut or a move carries it to the new place.

### NPCs and templates

The server keeps NPCs and templates in one list (`char_templates/`): an NPC is a template that respawns at
its place (the respawn flag and an x, y); the others are only templates (characters made from them by code).
The NPCs workspace's list shows either: "On the map" or "Templates". Pick a template, then click an empty tile to add a
new NPC: a copy with the next free template number that respawns there. Duplicate (or copy and paste a
rectangle) makes more of an NPC; cutting and pasting moves the same NPC. Taking an NPC off the map also
clears its respawn flag, so the server does not respawn it at 0,0. An NPC is a character template with a place (`char_templates/NNNN-name.toml` with x and y). Click one
(or pick it in the NPCs list) to edit all its fields in the right panel, flags as named checkboxes,
attributes and skills as rows of numbers; drag it to move it, Delete takes it off the map. Ctrl+S
writes its template file.

### Placed items

Click an item (Select or Items tool) to select it, drag it to another free tile to move it (the outline
is green where it may go, red where not). The Item panel shows its fields: edit them and press
Apply (one undo step); "add a field" lists every field the item files use. Delete removes the
item, Duplicate puts a copy on a free tile nearby with the next free number, and the Items workspace lists the item templates: pick one, then click a free tile to place it (Esc stops). As in the game's build mode, a template nobody can take, look at or use (a wall, a tree, a table) is not an item: it becomes the tile's object sprite and sets the tile's blocking flags; a new pentagram gets the next pentagram number and the level set in the Items workspace. The template list can be cut by group (fixtures, objects) and by item driver; NPC templates by kind (monsters, named people...). In the forms the attributes, skills, worn places, an NPC's phrases and data slots, and an item driver's data slots show their meaning.
A new picture becomes a sprite in the item form: "sprite 0..." (or the sprite button) opens the chooser, which starts with
"Import a new sprite from a PNG file": give the file's path or press Browse, check the number (the next free one from 34768;
34768 to 65535 are kept for sprites made later) and press "Import and use
it". The PNG is written as `Resources/Graphics/NNNNN.png` (8-bit RGBA, at most 512 on a side; a sprite stands on its bottom
middle, a floor sprite is 32 x 32 with the 32 x 16 diamond in its lower half), appears at once in the item chooser and the
Terrain sprite grid, and is chosen. The client's package step copies it with the others.
Ctrl+S writes the item files as `merc-server dump-content` does (`items/NNNNNN-name.toml`,
renamed when the name changes, removed when the item is deleted). One item per tile, none on
tile 0,0: the server's `load-content` refuses anything else.

Quitting or reloading with unsaved changes asks first.

## More tools

- **Zones workspace**: the chosen zone's name, always-on effects and each season's weather (chance, hours, effects) are edited in the right panel; Apply makes it the zone (one undo step, refused unless the server reads the file back), New zone adds one, Delete zone removes one nothing is painted with. A save writes the changed zone files and removes the old file of a renamed or removed zone.
- **Right-click menus** also on sprite cells (use as brush, copy the number, select every tile that uses it, replace every use with the brush sprite), item and NPC template rows (place, copy the number) and recipe rows (duplicate, move, delete).
- The minimap shows the map as the main view turned a quarter, not skewed: y across, x down (a Grid | Isometric switch in its corner chooses the drawing: the diamond is what the main view uses); the yellow box is what the main view shows.
- **File > Unsaved changes** lists the files a save would write; **Edit > Check the map** lists missing pictures, unknown zones, NPCs in walls or sharing a tile and doubled area names (click one to go there); **View > Minimap** shows the whole map in a corner (click or drag to go there).
- Hovering a sprite in a picker shows it at true size with its dimensions. The sprite chooser's import can also cut a sheet PNG into a grid of equal cells, one sprite each (empty cells skipped).
