# Todo

LLM maintained

Ideas for the next steps in this project. Remove an entry once it's done or dropped.

## Move more work into compute shaders (branch `compute`)

The cloth and the dust are done. The next candidates:

- the tail springs and the skinning
- later maybe the whole skeleton

**First step:** profile `knight-compute` with `crowd=512` in a release build, to see which of these is worth the
effort.

**When measuring:** the window must stay in front, macOS stops rendering covered windows. In some runs, the main
thread waits about 75% of the time for the next drawable, which also changes the other numbers. Only compare runs
which are in the same state.
