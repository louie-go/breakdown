# Breakdown BSP

A video game I always wanted to make. It's been in my head for so long now but finally development's started.
This game is about psychoanalysing and "breaking down" the main character, Reed.

This branch's description is that I'm rewriting this whole thing to use BSP scenes which is kind of
disappointing. I realized that Wolfenstein-style scenes are kind of annoying to make and manage because of their limited versatility for scenes which limits creativity.
This is why I decided to switch to a Doom-style BSP and renderer which will also support correct perspective projection still all rendered on the CPU.

I never touched on why I render only on the CPU so I am now. It's so I could learn more about multithreading, SIMD, and other general CPU optimizations
which I always under utilize in my other projects and I think it could help a lot in my other projects especially [Polaris](https://github.com/louie-go/polaris).
Though GPU acceleration will make the game run much smoother, choosing to switch to CPU-only rendering allows me to be
smarter and more creative when adding more and more features just like in the 1990s.

## Requirements
- C compiler that supports at least C11 though I think older C standards work too, just haven't tested it yet.
- SDL3 via `pkg-config` though any SDL3 works with a little modification to `Makefile` (got it running on Windows 11 with MinGW)
- `make`

## To-do
- [ ] Implement texture atlases for floor, wall, and ceiling textures.
- [ ] Make a scene editor.
- [ ] Implement Doom's BSP engine. **Still under review**
- [ ] Implement 3D models via `.obj` files.

## Acts
### Act I: Liberty
- Chapter I: Prologue
- Chapter II: Fantasy
- Chapter III: Attention
- Chapter IV: Disguise
- Chapter V: Abuse
- Chapter VI: Desperation
### Act II: Collapse
- Chapter VII: Guilt
- Chapter VIII: Isolation
- Chapter IX: Relapse
- Chapter X: Judgement
- Chapter XI: Verdict
### Act III: Change
- Chapter XII: Fear
- Chapter XIII: Society
- Chapter XIV: Epilogue
