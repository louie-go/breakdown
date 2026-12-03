# Breakdown BSP

This branch's description is that I'm rewriting this whole thing to use BSP scenes which is kind of
disappointing. I realized that Wolfenstein-style scenes are kind of annoying to make and manage because of their limited versatility for scenes which limits creativity.
This is why I decided to switch to a Doom-style BSP and renderer which will also support correct perspective projection still all rendered on the GPU.

## Requirements
- C compiler that supports at least C11 though I think older C standards work too, just haven't tested it yet.
- SDL3 via `pkg-config` though any SDL3 works with a little modification to `Makefile` (got it running on Windows 11 with MinGW)
- `make`

## Compiling

To compile the entire project, simply:
```
MODE=release make
```

## To-do
- [ ] Implement texture atlases for floor, wall, and ceiling textures.
- [ ] Make a scene editor.
- [ ] Implement Doom's BSP scenes.
- [ ] Implement 3D models via `.obj` files.
