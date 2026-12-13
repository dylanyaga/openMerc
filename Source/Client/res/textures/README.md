# Stone textures

One repeat (90 x 102 pixels) of the frame's stone. Each tiles without a seam.
The GPU renderer (`-g`) draws the interface with these files (the build
copies them to `gfx32/`): red for the panels and the chat, navy for the
backgrounds (the side columns, the setup screen's box). The software
renderer cuts the red from the frame sprite instead and recolours it.

- `stone_red.png`: the red stone, cut from the frame sprite (sprite 1) at
  505,5.
- `stone_navy.png`: the same stone in the navy around the world view, made
  from the red the way the software renderer's navy draws it: blue level =
  the red's level less 2, between 0 and 5 of 31. The frame holds no
  unbroken piece of the navy as large as one repeat.
