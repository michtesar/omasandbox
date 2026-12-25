---
name: add-element
description: Add or change an element or reaction in Omasandbox and check that it behaves. Use for new materials, creatures, machines, or when something burns, melts or reacts wrongly.
---

1. Read docs/elements.md, then find the closest existing element in `data/elements.txt` and start from its line. The order of lines is the order of buttons.
2. Use real densities and melting points where there are any. Pick your own colours.
3. Give it at least two reactions with things people will try first: water, fire, acid, electricity.
4. `just build && build/omasandbox check && build/omasandbox element <key>`.
5. Watch it in a small scene:

   ```bash
   printf 'size 60 40\nfill dirt 0 -5 -1 -1\ncircle KEY 30 15 5\nticks 200\ncount\nascii 2\nshot /tmp/a.png 8\n' | build/omasandbox run -
   ```

   Then again with fire, water and `expect asleep` after a few thousand ticks. Only things that are alive, drifting or powered may stay awake.
6. A new `act=` needs an entry in `kActs` (`src/elements.cpp`), in `enum Act` and a case in `src/behaviour.cpp`. Try existing properties first.
7. `just i18n`, then put the name in `cs.json` and `nl.json`.
8. If it does something new, add a scene to `tests/scenes/`. Finish with `just test`.
