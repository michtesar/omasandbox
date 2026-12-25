# Omasandbox

A falling-sand game for Omarchy. C++17 and Qt 6 Quick, one binary, no other dependencies.

## Commands

- `just build`, `just test`, `just check`, `just bench`. Without `just`: `bin/build` and `bin/test`.
- Don't start the app with `build/omasandbox` or `just run` from a script: it opens a window and stays there. Everything can be seen without one:
  - `build/omasandbox shot <scene> out.png --ticks 300` draws the world.
  - `build/omasandbox window <scene> out.png --keys "S" --language cs --theme catppuccin-latte --size 900x700` draws the real window. Keys go to its shortcuts.
  - `build/omasandbox run - <<< "..."` runs a script and checks its `expect` lines.
  - `build/omasandbox sound boom boom.wav` renders a sound.
- Open the pictures and look at them. Tests don't notice an ugly or clipped window.

## Where things are

| | |
| --- | --- |
| `data/elements.txt` | Every element and reaction. Most changes to the game happen here. [docs/elements.md](docs/elements.md) |
| `scenes/`, `tests/scenes/` | Scripts for the app and for the tests. [docs/scenes.md](docs/scenes.md) |
| `src/elements.*` | Parses the table. |
| `src/world.*` | The simulation: movement, heat, fire, electricity, explosions. |
| `src/behaviour.*` | What `act=` does: creatures, plants, machines. |
| `src/brush.*`, `src/script.*` | Drawing and tools; the scene language. |
| `src/cellpainter.*`, `src/renderer.*`, `src/shaders/` | Cells to textures; light and the final picture in OpenGL. |
| `src/synth.*`, `src/audio.*` | Sounds; the audio device. |
| `src/game.*`, `src/canvas.*`, `src/app.*` | The world for QML; the item it is drawn in; how it is wired together. |
| `src/cli.*` | The commands. |
| `src/*.qml` | The window. `Main.qml` has the layout and every shortcut. |
| `data/font.txt` | The pixel font and icons, turned into a TrueType font at start. |

`world`, `behaviour`, `elements`, `brush` and `script` don't use Qt. Keep it that way.

`src/theme.*` and `src/translator.*` are the same files other Omarchy apps have. Don't change them here.

## Rules

- A world at rest must cost nothing. The world is split into 16×16 chunks, and only chunks that were woken run. Code that needs another turn calls `wake(i)`. Code that calls it every tick for no reason breaks this, and `expect asleep` finds out.
- `Cell` stays at 16 bytes.
- Random numbers come from the world's `Rng`, so the same seed gives the same scene.
- Read numbers with `parseNumber()`. `strtof` and friends expect a comma in Czech.
- Colours in the window come from `theme` and `ui`, sizes are multiples of `ui.u`, and buttons are big enough for a finger.
- Text goes through `qsTr()` or `tr()`. Run `just i18n` after adding any, then fill in `cs.json` and `nl.json`.
- Nothing may flicker or move while the world is still, unless the user turned it on.
- Take nothing from Sandboxels: no code, element data, descriptions, colours or translations. Its licence reserves all rights. Playing it for ideas is fine.
- A change in how the world behaves comes with a scene in `tests/scenes/`. Tests stay few and quick.

## Skills

`.claude/skills/` has step-by-step notes for adding an element, checking how something looks, and adding a language.
