# The world as text

The repo world's built content, written by `merc-server dump-content` from
the `.dat` snapshot (`.dat/`): every character and item template in use,
every placed item (in use, not carried, on the map: doors, chests, torches,
signs), and the map's built layers per 32x32 chunk (`map/CC-RR.toml`:
sprite, fsprite, flag bits 0-31). Format and rules: `content.h`, `toml.h`.

- Files are TOML; only fields that aren't zero are written. A file's number
  counts; the name after it is for people. `<field>_tail` holds the old
  bytes a string carries after its end (some packets send them).
- To change the world: edit the files, then `merc-server load-content`
  (server stopped) on a world, or the other way round: change the world and
  run `merc-server dump-content` to update these files.
- `make test` checks that these files are exactly the dump of `.dat/`
  (tests/test_content.cpp), so after changing one, update the other.
