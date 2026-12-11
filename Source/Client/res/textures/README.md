# Stone textures

One repeat (90 x 102 pixels) of the frame's stone, for reference; the
build does not use these files. Each tiles without a seam.

- `stone_red.png`: the red stone of the panels and the chat, cut from the
  frame sprite (sprite 1) at 505,5.
- `stone_navy.png`: the same stone in the navy around the classic world
  view, made from the red the way `render_sprite_rect_navy` (render.cpp)
  draws it: blue level = the red's level less 2, between 0 and 5 of 31.
  The frame holds no unbroken piece of the navy as large as one repeat.
