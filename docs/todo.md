# Todo

LLM maintained

Ideas for the next steps in this project. Remove an entry once it's done or dropped.

## Move more work into compute shaders (branch `compute`)

The cloth, the dust and the tails are done. The next candidate is the skeleton. From a profile of
`crowd_update()` before the tails were moved, with 512 characters in a release build on an M1 Pro:

- 28%: IK and bone frames
- 15%: pose blending

**To solve first:** the CPU also needs the bones, for the capsules of the cloth, the weapon trail and the tails.

The skinning of the vertices stays in the vertex shader, see `decisions.md`.

**When measuring:** the window must stay in front, macOS stops rendering covered windows. In some runs, the main
thread waits about 75% of the time for the next drawable, which also changes the other numbers. Only compare runs
which are in the same state.
