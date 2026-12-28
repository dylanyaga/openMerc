# openMerc Sprite Studio

Sprite Studio makes new characters for *Mercenaries of Astonia v2*, for people who cannot draw sprites. You shape a
figure with sliders, dress it, watch it move, and export it to the game. The program draws all 392 pictures a character
needs: standing, walking and turning on eight sides, and eight actions on four sides, at the game's size and in its
style.

![Sprite Studio: a skeleton with a torn cape and the Helm of Shadows, and the presets](docs/sprite-studio.png)

## What you can change

- **Shape**: size, build, head, shoulders, chest, belly, hips, the length and width of arms and legs. A dwarf is a few
  sliders away from a mercenary. A tail tucks in by itself when the body grows wide, to stay inside the picture.
- **Limbs**: head, trunk, each arm and each leg can be flesh, rotten flesh with the bones showing through, half eaten,
  or bare bones. So a skeleton is a body with six bare limbs, and a zombie is anything in between.
- **Clothes**: weapons, hats and helmets, hair, beards, tops, tunics and tabards to wear over them, shoulders, arms,
  legs, feet and cloaks. They fit every body shape automatically, even a skeleton. The **Torn** slider adds holes
  and a ragged edge to anything the character wears. The blade of an axe always faces the opponent.
- **Lizards**: open `lizard.toml` to start with one. Its head, claws, tail, shoulder spikes and the frill down its back are for
  lizards only, and so is the Lizardman preset. A lizard wears no hair, clothes or armor of people, but it wields every
  weapon they do, and an emblem on its scales is war paint.
- **Emblems**: a star, a cross or a skull on the chest, the back or a sleeve, at the size and in the colour you like. It
  lies on the clothes there and moves with them; on bare skin it is war paint.
  **Draw your own...** opens a small grid where you paint one yourself, with a preview on the character beside it.
- **Presets**: whole looks in one click (Knight, Wizard, Seyan'Du, Harakim, Dwarf, Dwarf Templar, Lizardman, Skeleton,
  Zombie and more). Apply all of a preset, or only its body shape, its clothes and colours, or its flesh and bones.
  **Save as preset...** keeps your own.
- **Colours**: click a colour on the right to change it, with ready-made ones for skin, hair, fur, cloth and
  metal. **Material** sets how the surface reflects light, and **Pattern** adds stripes, spots, scales or fur, which has
  tufts and a ragged lower edge. **Advanced** has the details, such as **Grain**, the speckles of worn or hammered metal.
  Next to each colour you see what uses it.

## Spiders

Open `spider.toml` or `black_widow.toml`. A spider has its own sliders (size, head, body, abdomen, leg length and
width), and a **Markings** tab: a picture on the back of its abdomen (hourglass, back stripe, cross, chevrons, wasp
bands, spot rows, ladybird, or one you draw) and rings on its legs (red knees, banded legs). Its presets are Black
widow, Redback, Red widow, Garden cross spider, Wasp spider, Wolf spider, Ladybird spider and Red-knee tarantula.
People's clothes do not go on a spider, nor its markings on people. The file of a spider, and of a lizard, says its `kind`.

## In chains

The last button below the character, **In chains**, shows it as a prisoner: arms and legs spread, with irons around the
head, wrists and ankles. This works for every character except spiders, whatever they wear; the hat and the weapon are
hidden. **File > Export to game in chains...** adds the prisoner to the game as an object, with one picture for a wall to
the north and one for a wall to the east. In Studio you find it on the Art page: *Create item...* creates the
item to put on the map.

## Getting it

The quickest way is a package from the [releases page](https://github.com/dylanyaga/openMerc/releases), for Windows or
Linux: unpack it, and its `README.txt` says how to start. To build the program yourself on Linux:

    sudo apt install libsdl3-dev
    cd Source/SpriteStudio
    make run

Windows (built on Linux with MinGW; the first build downloads the SDL3 files):

    sudo apt install g++-mingw-w64-x86-64 curl
    make PLATFORM=windows          # build/windows/openmerc-sprite-studio.exe, with SDL3.dll beside it

The program is `build/linux/openmerc-sprite-studio`. It finds the characters and the game's pictures
(`Resources/Figures`, `Resources/Sprites`) in a folder `Resources` beside it, or from where it was built, so it can be
started from any folder. If it cannot find them, because the program was copied elsewhere, it asks you for the
`Resources` folder and remembers it. Add the
file of a character to open that one: `build/linux/openmerc-sprite-studio ../../Resources/Figures/skeleton.toml`.

## A package for others

    make dist                      # dist/openMerc-Sprite-Studio-VERSION-linux.tar.gz
    make PLATFORM=windows dist     # dist/openMerc-Sprite-Studio-VERSION-windows.zip

Each is a folder with everything in it: the program, SDL3, the characters, presets and clothes, the game's characters
to compare with, a `README.txt` for whoever tries it, and the licences. The program in it runs on 64-bit Windows from
version 10 (1903) and on Linux with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36). The Linux one is built
in a container with an older Linux, so `make dist` needs Docker; the first time takes a few minutes. `VERSION` is at the
top of the Makefile, the texts are in `res/`. The packages hold the characters as they are in `Resources` at that
moment, also ones you have not committed.

## Your first character

1. **File > Open...** and choose the mercenary, the Templar, the Seyan'Du, the Harakim, the Warrior, the Sorcerer, the
   Arch-Templar or the Arch-Harakim (each as a man or a woman), the skeleton or the Lizardman: whichever comes closest.
2. **File > Save as new character...** and enter a name, so the original stays as it is.
3. Try the presets, then change what you like on the other tabs. The buttons below the character show every motion, and
   the small pictures every side: click one to turn the character there. **Ctrl+Z** undoes, **Ctrl+Y** redoes.
4. **Choose a game character...** on the right shows one of the originals beside yours, with the same motion.
5. **Ctrl+S** saves the character. It is a text file in `Resources/Figures`.
6. **File > Export to game...** (Ctrl+E) draws all its pictures and adds it to the game's characters. Studio then offers
   it as a look for NPCs. If you change the character later, export it again: its pictures are replaced, and every
   character that uses them changes.

**File > Export pictures to folder...** saves the 392 pictures somewhere else instead. If something is cut off at the
edge of a picture (a long spear, for example), the program tells you in which motion and by how much.

## Adding clothes of your own

Each piece of clothing is a text file in `Resources/Figures/wardrobe`, and each preset is one in
`Resources/Figures/presets`; no programming is needed. Copy one that comes close and change its numbers. Every file explains its rows at the top.
Emblems are such files too (`star.toml`, for example): the picture is drawn in the file with dots and numbers.

## Without the window

    openmerc-sprite-studio draw FIGURE.toml FOLDER            exports the 392 pictures to a folder
    openmerc-sprite-studio put FIGURE.toml                    exports the character to the game
    openmerc-sprite-studio put FIGURE.toml --in-chains        exports it as a prisoner on a wall
    openmerc-sprite-studio compare FIGURE.toml CHARACTER      shows how similar it is to one of the game's characters
    openmerc-sprite-studio fit FIGURE.toml CHARACTER WHAT     changes the figure to make it more similar
    openmerc-sprite-studio --help                             lists all commands and options

`CHARACTER` is the name of the character's folder in `Resources/Sprites/characters`, for example `templar_m`.

The same file gives the same pictures on every Linux machine; on Windows a few pixels can be a shade different. `make test` runs the unit tests, `make test-deep` runs them with
AddressSanitizer and UndefinedBehaviorSanitizer.

## Credit and licence

Sprite Studio is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](../Server/LICENSE.MD) asks.
