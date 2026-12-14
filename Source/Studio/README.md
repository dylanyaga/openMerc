# openMerc Studio

The game's editor. This first version loads the whole world from the server's content
files (`Source/Server/content`: the 1024 map chunks, the placed items, the weather zones)
and lets you scroll around it, drawn the way the game draws it (isometric, the game's own
sprites and draw order). Nothing can be edited yet; it only reads.

Linux, SDL3 + Dear ImGui (`Source/third_party/imgui`).

    sudo apt install libsdl3-dev
    make          # builds build/linux/openmerc-studio
    make run
    make test

It finds `Source/Server/content` and `Resources/Graphics/Converted` from where it was
built; `--content DIR` and `--gfx DIR` point it elsewhere.
`--at X,Y --zoom Z --screenshot FILE.png` draws one picture and quits.

## Controls

| | |
|---|---|
| middle or right mouse drag, or Space + left drag | scroll |
| arrow keys or WASD (Shift: faster) | scroll |
| mouse wheel | zoom around the cursor (1/16 to 4; below 1/2 the map is shown as one picture, a pixel per tile) |
| click | select a tile; the Tile panel shows its sprites, flags, zone and items |
| Home | back to the town |
| View menu | grid, zones, a flag tinted over the map |
