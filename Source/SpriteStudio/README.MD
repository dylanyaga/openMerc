# openMerc Sprite Studio

Sprite Studio makes new characters for *Mercenaries of Astonia v2*, for people who can't draw sprites. You shape a
figure with sliders, dress it, watch it move, and put it into the game. The program draws all 392 pictures a character
needs: standing, walking and turning on eight sides, and eight actions on four sides, at the game's size and in its
style.

![Sprite Studio: a skeleton with a torn cape and the Helm of Shadows, and the ready-made looks](docs/sprite-studio.png)

## What you can change

- **Shape**: size, build, head, shoulders, chest, belly, hips, the length and width of arms and legs. A dwarf is a few
  sliders away from a mercenary. A tail tucks in by itself when the body grows wide, to stay inside the picture.
- **Limbs**: head, trunk, each arm and each leg can be flesh, rotten flesh with the bones showing through, half eaten,
  or bare bones. So a skeleton is a body with six bare limbs, and a zombie is anything in between.
- **Clothes**: weapons, hats and helmets, hair, beards, tops, tunics and tabards to wear over them, shoulders, arms,
  legs, feet and cloaks. They fit every shape by themselves, and a skeleton too. The **torn** slider puts holes into
  anything he wears and leaves its edge in rags. The blade of an axe always faces his opponent.
- **Lizards**: open `lizard.toml` for one. Its head, claws, tail, shoulder spikes and the frill down its back are for
  lizards only, and so is the Lizardman preset. A lizard wears no hair, clothes or armour of people, but it wields every
  weapon they do, and an emblem on its scales is war paint.
- **Emblems**: a star, a cross or a skull on the chest, the back or a sleeve, at the size and in the colour you like. It
  lies on whatever he wears there and moves along with it; on bare skin it is war paint.
  **Draw your own...** opens a small grid to paint one yourself, with the character wearing it beside the grid.
- **Presets**: whole looks in one click (Knight, Wizard, Seyan'Du, Harakim, Dwarf, Dwarf Templar, Lizardman, Skeleton, Zombie and more). Take all of one, or only its
  body shape, its clothes and colours, or its flesh and bones. *Save this look as a preset* keeps your own.
- **Colours**: click a colour on the right to change it, with ready ones for skin, hair, fur, cloth and metal, and to
  choose how it shines, and how much **grain** it has, the speckle of hammered or worn metal. **Marks** paints it with stripes, spots or
  scales, or makes it **fur**, with tufts and a ragged lower edge. Next to each stands what it is on.

## Spiders

Open `spider.toml` or `black_widow.toml`. A spider has its own sliders (size, head, body, abdomen, leg length and
width), and a **Markings** tab: a picture on the back of its abdomen (hourglass, back stripe, cross, chevrons, wasp
bands, spot rows, ladybird, or one you draw) and rings on its legs (red knees, banded legs). Its presets are Black
widow, Redback, Red widow, Garden cross spider, Wasp spider, Wolf spider, Ladybird spider and Red-knee tarantula.
People's clothes do not go on a spider, nor its markings on people. The file of a spider, and of a lizard, says its `kind`.

## In chains

The last button below the character, **In chains**, shows him as a prisoner: arms and legs spread, with irons around his
head, wrists and ankles. Everybody but a spider can be shown so, whatever he wears; his hat and his weapon are gone while
he hangs there. **File > Put in the game in chains...** makes him one of the game's objects, with one picture for a wall to the
north and one for a wall to the east. In Studio he is on the Art page: *Use it in a new item...* makes the thing to put on the
map.

## Getting it

Linux:

    sudo apt install libsdl3-dev
    cd Source/SpriteStudio
    make run

Windows (built on Linux with MinGW; the first build downloads the SDL3 files):

    sudo apt install g++-mingw-w64-x86-64 curl
    make PLATFORM=windows          # build/windows/openmerc-sprite-studio.exe, with SDL3.dll beside it

The program is `build/linux/openmerc-sprite-studio`. It finds the characters and the game's pictures
(`Resources/Figures`, `Resources/Graphics`) from where it was built, so it can be started from any folder. If it can't
find them, because the program was copied elsewhere, it asks you for the `Resources` folder and remembers it. Give it a
character's file to open that one: `build/linux/openmerc-sprite-studio ../../Resources/Figures/skeleton.toml`.

## Your first character

1. **File > Open...** and choose the mercenary, the Templar, the Seyan'Du, the Harakim, the Warrior, the Sorcerer, the
   Arch-Templar or the Arch-Harakim (each as a man or a woman), the skeleton or the Lizardman: whoever comes closest.
2. **File > New from this one...** and give it a name, so the original stays as it is.
3. Try the presets, then change what you like on the other pages. The buttons below him show every motion, the small
   pictures every side; a click on one turns him there. **Ctrl+Z** undoes, **Ctrl+Y** redoes.
4. **A character of the game...** on the right puts one of the originals beside yours, moving along with it.
5. **Ctrl+S** saves the character. The file is a text file in `Resources/Figures`.
6. **File > Put in the game...** (Ctrl+E) draws all its pictures and gives it a place among the game's characters. Studio
   then offers it as a look for NPCs. Change the character later and do the same again: the pictures are drawn anew, and
   everybody who has that look changes along.

*File > Save pictures to a folder...* writes the 392 pictures somewhere else instead. If something sticks out of the
picture's edge (a long spear, say), the program tells you in which motion and by how much.

## Adding clothes of your own

A piece of clothing is a text file in `Resources/Figures/wardrobe`, a whole look one in `Resources/Figures/presets`; no
programming is needed. Copy one that comes close and change its numbers. Every file explains its rows at the top.
An emblem is such a file too (`star.toml`, for example): its picture is drawn in it with dots and numbers.

## Without the window

    openmerc-sprite-studio draw FIGURE.toml FOLDER            the 392 pictures into a folder
    openmerc-sprite-studio put FIGURE.toml                    into the game
    openmerc-sprite-studio compare FIGURE.toml FIRST          how close it comes to one of the game's characters
    openmerc-sprite-studio fit FIGURE.toml FIRST WHAT         changes the figure to come closer to it
    openmerc-sprite-studio --help                             everything there is

The same file gives the same pictures on every machine. `make test` runs the unit tests, `make test-deep` runs them with
AddressSanitizer and UndefinedBehaviorSanitizer.

## Credit and licence

Sprite Studio is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](../Server/LICENSE.MD) asks.
