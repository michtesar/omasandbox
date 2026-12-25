# Omasandbox

A falling-sand toy for [Omarchy](https://omarchy.org). Pick an element, pour it into the world and see what it does to the others. There are more than 340 to try, from sand and water to termites, thermite and a black hole.

![The opening scene: the name Omasandbox built out of gold, sand, magma, wood, ice, copper, brick, water, leaves and snow](docs/images/title.png)

The idea, the layout and most of the controls come from [Sandboxels](https://sandboxels.r74n.com) by R74n, which you can also play on [neal.fun](https://neal.fun/sandboxels/). It has more elements, mods and years of work in it, so go and play it. Omasandbox is a separate project with no connection to R74n. Its code, element data, graphics, sounds and translations were written from scratch.

![Six scenes: a city at night, a storm, a foundry, a garden, an aquarium and fireworks](docs/images/scenes.png)

## What it does

- Things melt, freeze, boil, burn, rust, dissolve, conduct electricity and grow. Every element has a temperature.
- Fire, magma, lamps and hot metal light up what is around them. The light is worked out on the GPU.
- The sounds are synthesized while you play. Fire crackles more when there is more fire, and explosions come from the side they happen on.
- Colours follow your Omarchy theme and the text follows your Omarchy language. English, Czech and Dutch are done; other languages show English for now.
- A saved world is a PNG. Send somebody the picture and they can open it and carry on.
- It draws and computes only where something moves. A world that has come to rest uses next to no processor time.

## Install

There is no package yet, so build it:

```bash
sudo pacman -S --needed base-devel cmake just qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland
```

```bash
git clone https://github.com/michtesar/omasandbox && cd omasandbox && just install
```

Omasandbox is then in the launcher. `just uninstall` removes it. Without `just`, run `bin/build` and `cmake --install build --prefix ~/.local`.

## Controls

On a touchscreen you can draw with several fingers at once. Hold an element's button to read what it does.

| | |
| --- | --- |
| Left button or touch | Place |
| Right button | Erase |
| Middle button | Pick up what is under the pointer |
| Shift and drag | Straight line; makes tools stronger |
| Wheel, `+` `-` | Brush size |
| `Space` | Pause |
| `.` | One step |
| `Ctrl+Z` `Ctrl+Shift+Z` | Undo, redo |
| `←` `→` | Next group of elements |
| `E` | Find an element |
| `I` | What the chosen element does |
| `R` | Clear everything (undo brings it back) |
| `;` | Place over other things |
| `1` `2` `3` `4` | Normal, heat, plain and electric view |
| `L` | Saved worlds and scenes |
| `C` | Take a picture, into `~/Pictures/Omasandbox` |
| `S` | Settings |
| `M` | Sound on or off |
| `F` | Full screen |
| `F1` | Hide the buttons |
| `?` | Help |
| `Q` | Quit |

The settings also have a CRT look and heat shimmer. Both are off to begin with, because they move even when the world doesn't.

## Your own elements

Put a text file in `~/.config/omasandbox/elements/`:

```text
lemonade: Lemonade | liquids | liquid | f7e463 f2dc4e | dens=1030 boil=101>steam freeze=-2
lemonade + baking_soda = foam + foam : 0.3
```

Start the app again and lemonade is among the liquids. [docs/elements.md](docs/elements.md) lists everything you can write there.

## From the command line

The binary can run a scene, check it and draw it without opening a window:

```bash
omasandbox shot volcano volcano.png --ticks 500
```

Scenes are short text files, described in [docs/scenes.md](docs/scenes.md). `omasandbox help` lists the other commands.

## Working on it

`just` lists the recipes; `just test` builds the app and runs the tests. [AGENTS.md](AGENTS.md) explains how the code is laid out and is written for people as well as for coding agents.

## Licence

[MIT](LICENSE).
