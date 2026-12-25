---
name: look
description: See and hear Omasandbox without opening it. Use after any change to QML, shaders, rendering, scenes or sounds, and to reproduce a reported state.
---

- World only: `build/omasandbox shot <scene> /tmp/a.png --ticks 300 --view heat`.
- Whole window: `build/omasandbox window <scene> /tmp/w.png --ticks 300 --keys "S"`. Panels open with `S` settings, `L` saves, `E` search, `I` info, `?` help.
- Any state: write a scene (docs/scenes.md) and pass the file, or `-` for standard input.

After a change to the window look at it in each of these, and open the pictures:

```bash
for a in "a --size 1280x860" "b --size 520x760 --language nl" "c --theme catppuccin-latte --language cs" "d --language ar"; do set -- $a; o=$1; shift; build/omasandbox window garden /tmp/look-$o.png "$@" & done; wait
```

Sounds: `build/omasandbox sound` lists them. Render one and check the level with `ffmpeg -i a.wav -af volumedetect -f null -`. A mean near -91 dB is silence.

Speed: `just bench`. A tick of a busy scene should stay well under 1 ms.
