# Screen replay test

`make check-screens` (part of `make test`) plays a recorded server session
through the Linux client on a canvas of two sizes (1920x1080 and 1366x768), and
compares a hash of every frame it draws with `reference-<size>.txt`. It proves that a change to the renderer or the interface
layout leaves the picture exactly as it was.

| File | What it is |
|---|---|
| `replay.cpp` | The test program. It stands in for the client's network layer (the bytes come from the capture; what the client sends is dropped) and for `game_main()`. It logs in through the normal `so_connect()`, then reads, processes one tick and draws, like `engine()`, and writes `<frame> <tick> <hash>` per frame. |
| `capture.bin` | What the server sent to the scripted player: `merc-server simulate --capture`, records `#<slot> <len>` + bytes. |
| `session.sim` | The scripted session (a new character walks, talks, runs /who and /help, leaves). |
| `make_capture.sh` | Re-creates `capture.bin` with the server in `../../../Server` from its fresh world. |
| `input.txt` | Mouse and keyboard input played through the client's real handlers at given frames: it touches every click area of the interface (inventory and skill scrolling, equipment, money, option and user buttons, stats, the shop, the world, the chat line). Positions are relative to a panel (`@inv 16 20`) or to the player (`@world`), so one script drives every layout. It holds keys (`hold`/`release`) and puts items and characters on tiles (`tile-set`/`tile-restore`) so the clicks with Shift, Ctrl and Alt find something. It also injects server packets (a full backpack, equipment, spells, points, a look, a shop), and `expect-tile` lines fail the test unless the mouse is over a tile of the world there (a click there would move the character: the replay drops what the client sends, so no frame would show a lost click). |

A line `<frame> item-info` answers the client's latest Describe with a fixed sample item (a bronze sword compared with a steel axe), so a hover that rests on an item shows its tooltip: copy input.txt, hover a worn item (`mouse @worn 18 50 move`), add `item-info` about ten frames later and look at a frame some twenty frames after that (`REPLAY_PICK`). The committed input.txt does not use it.

A line `<frame> zone-effect <zone> <kind> <percent> <first column> <end column>` does the same for any kind (5 snow falling, 6 how deep it lies, 3 rain, 4 wet ground) and keeps what the zone has. A line `<frame> spell-fx <kind>` puts that spell kind (Common/spell_visuals.h, 0 = none) on the tile the mouse is over and starts its picture on the character there; only the GPU renderer draws it, so the committed input.txt does not use it (copy input.txt, add `tile-set` and `spell-fx` lines, run with `REPLAY_GPU=1` as below). A line `<frame> zone-fog <zone> <percent> <first column> <end column>` puts those columns of the window into a weather zone with that fog strength; only the GPU renderer draws fog, so the committed input.txt does not use it: copy input.txt, add a line in frame order and run the replay with `REPLAY_GPU=1 REPLAY_FRAMES=<dir> REPLAY_EVERY=<n>` (see compare_gpu.sh for the environment) to look at the fog.
| `check.sh` | Runs the replay in a scratch folder (the login writes merc.toml there, never into the game folder) with SDL's dummy video driver and compares. `--twice` also proves two runs identical. `--stop` ends at the first frame hash or event that differs (the replay's `REPLAY_STOP`) and at the first failing layout: the mutation tool (`Source/tools/mutate.py --program client`) checks each mutant this way. |
| `reference*.txt` | The recorded hashes, one file per layout. |
| `setup-input.txt`, `setup.txt` | The setup screen before the game: the real `options()` driven by a script (typing in the three fields, tabbing, race and gender, every option toggled and put back, Save, Load, News, Help, New Account and its two questions), ending with Enter = Start, which logs in through the capture. `setup.txt` holds one hash per frame it drew (the same in every layout; the caret blinks on a fake clock of 15 ms a frame). The merc.toml and test.moa it wrote are hashed into the events. The replay works in the scratch folder (`REPLAY_WORK`): the client moves to its program's folder at start, and a leftover merc.toml would change the next run. |
| `events*.txt` | What the client did besides drawing, per layout: every 16-byte command it sent (frame -1 is the login), every sound (file, volume, pan) and every cursor change. |

## When it fails

A frame differs from the reference. If the change was not meant to alter the
picture, it is a regression: look at the frames. If it was (new layout,
graphics, the session), record a new reference with `make record-screens`
after looking at the frames.

To look at frames, run the replay by hand and keep pictures (PPM):

```sh
make build/obj/screens/replay
mkdir -p /tmp/frames/run && cd /tmp/frames/run
SDL_VIDEODRIVER=dummy REPLAY_GAME=$OLDPWD/build/linux \
  REPLAY_CAPTURE=$OLDPWD/tests/screens/capture.bin REPLAY_INPUT=$OLDPWD/tests/screens/input.txt \
  REPLAY_OUT=/tmp/frames/out.txt REPLAY_FRAMES=/tmp/frames REPLAY_EVERY=50 $OLDPWD/build/obj/screens/replay
```

Add `REPLAY_SIZE=1920x1080` (needed). A 1920x1080 frame is 6 MB as
PPM: keep `REPLAY_EVERY` large, or pick frames with `REPLAY_PICK=265,273,300`.

The capture depends on the server only when it is re-created: a server
change does not touch this test until `make_capture.sh` runs again.
