# Scenes

A scene is a script that builds a world and can check what became of it. The same scenes serve as the ones in the app ([scenes/](../scenes)), as tests ([tests/scenes/](../tests/scenes)) and as a way to look at any situation without playing up to it.

```text
size 60 40
fill water 0 30 -1 -1
fill magma 28 20 32 24
ticks 200
expect count basalt > 5
```

```bash
omasandbox run pool.box
```

`run` exits with 1 if a command makes no sense or an `expect` isn't met. `shot pool.box pool.png` draws the result, and the picture opens in the app as a saved world. `window pool.box window.png` draws the whole window. A `-` instead of a file reads the scene from standard input.

There is one command a line and `#` starts a comment. Coordinates count from the top left. Negative ones count from the right or the bottom, so `-1` is the last column or row. With the same `seed`, a scene comes out the same every time.

## Building

| Command | |
| --- | --- |
| `size 240 120` | New empty world. The app widens it to fit the window. |
| `clear` | Empty the world. |
| `seed 7` | Start the random numbers from here. |
| `air 20` | Air temperature. |
| `gravity 1` | 1 down, 0 none, -1 up. |
| `edge wall` | What the border does: `wall`, `void` or `loop`. |
| `fill sand 0 -10 -1 -1` | Rectangle between two corners. `empty` clears. |
| `scatter seeds 0 0 -1 20 0.1` | Fill empty cells of a rectangle with this chance. |
| `circle gold 50 40 8` | Middle and radius. |
| `line wire 5 10 24 10 1` | From, to, and optionally how thick. |
| `dot fish 14 20` | One cell. |
| `hills dirt 20 6 60` | Rolling ground: mean height, swing, length of a wave. |
| `mound rock 120 50 40 5` | Mountain: middle, half its width, height, half its width on top. |
| `text gold center 20 2 HELLO` | Letters: x or `center`, y, scale. |

## Making things happen

| Command | |
| --- | --- |
| `ticks 200` | Let time run. |
| `settle 5000` | Run until nothing moves, for this long at most. |
| `temp 0 0 10 10 500` | Set the temperature of a rectangle. |
| `ignite 5 5` | Set fire to a cell. |
| `charge 5 5` | Put electricity into a cell. |
| `explode 50 40 12` | Explosion with this radius. |
| `tool smash 50 40 7 10` | Use a tool: where, brush size, how many times. Add `intense` for the stronger version. |

## Looking and checking

| Command | |
| --- | --- |
| `shot before.png 4 heat` | Draw it now: scale and view (`normal`, `heat`, `plain`, `charge`). |
| `count` | Print how many cells there are of everything. |
| `probe 10 10` | Print one cell. |
| `ascii 2` | Print the world as letters, one for each 2×2 block. |
| `print text` | Print the text. |
| `expect count sand = 400` | Also `<` and `>`, and `all` for every element. |
| `expect at 10 10 gold` | What is in a cell. |
| `expect temp 10 10 > 100` | Its temperature. |
| `expect lit 10 10` | Whether a lamp is on. The opposite is `dark`. |
| `expect asleep` | Nothing is moving. The opposite is `awake`. |
