# Known issues

LLM maintained

Problems in this project which aren't fixed yet. Remove an entry once it's fixed.

## Linux: arrow keys don't quite work for diagonals and jumping

- **Problem:** running diagonally with two arrow keys, and jumping while running with the arrow keys,
  doesn't work reliably.
- **Status:** reported, not reproduced yet. The cause is unknown. Nothing suspicious was found by reading
  the code in `src/app/input.c` and the X11 key events in `sokol_app.h`.
- **To check:** does it also happen with WASD, and with another keyboard? Many keyboards can't report
  some combinations of three keys, often with the arrow keys and Space.

## Low priority

Found in a code review by reading the code, not reproduced in the running game. Not worth fixing for now.

### The winner of a fight in the crowd rarely cheers

- **Problem:** the opponent falls while the winner is still in its attack. `fight()` in `src/game/ai.c`
  then skips the cheer, and never tries it again.
- **Fix:** wait until the attack has ended, then cheer.

### The camera keeps the wrong pitch when the character designer is opened or closed

- **Problem:** `camera_update()` in `src/app/camera.c` ends the automatic move when the distance matches,
  without checking the pitch. The arena and the designer have the same default distance, so the pitch
  hardly changes.
- **Fix:** also check the pitch.

### Capes and banners are wrong after a switch while the cloth simulation is stopped

- **Problem:** with `freeze=`, or with the cloth simulation switched off in the renderer window,
  `cloth_update()` in `src/cloth/cloth.c` returns before it handles a pending reset. After switching to
  another character or to the crowd, the new pieces of cloth never get their rest pose.
- **Fix:** when a reset is pending, run the update anyway with a small time step.
