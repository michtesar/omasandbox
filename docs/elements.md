# Elements

Every element is one line of text. The ones that come with the app are in [data/elements.txt](../data/elements.txt). Yours go into any `.txt` file in `~/.config/omasandbox/elements/`, and a line with a key that already exists replaces that element.

```text
key: Name | category | phase | colours | properties
```

- **key** is lower case with underscores. Scenes, saves and reactions use it.
- **category** is one of `land`, `liquids`, `life`, `powders`, `solids`, `energy`, `weapons`, `gases`, `food`, `machines`, `special`.
- **phase** is `solid` (stays put), `powder` (falls and piles up), `liquid`, `gas` or `energy` (short-lived, like fire).
- **colours** are one or more RRGGBB values, mixed grain by grain.

`omasandbox check` reports mistakes with the file and line. `omasandbox element wood` shows how the app understood one.

## Properties

Temperatures are in °C and times in ticks, 60 to a second at normal speed. Where a property ends in `>key`, that is what the element turns into.

| Property | Meaning |
| --- | --- |
| `dens=997` | Density in kg/m³. Heavier things sink through lighter liquids. |
| `visc=0.8` | 0 runs like water, 1 doesn't move. |
| `temp=1250` | Temperature it is placed at. |
| `flow=0.2` | How well it passes heat on, 0 to 1. |
| `melt=1085` | Melts at this temperature. Without `>key` the app makes a `molten_` element. |
| `boil=100>steam` | Boils. Without `>key` it makes a `_vapor` one. `hot=` is the same thing. |
| `freeze=-1>ice` | Freezes. Without `>key` it makes a `frozen_` one. `cold=` is the same thing. |
| `burn=0.02,520>charcoal` | Chance of catching fire from a neighbour each tick, how long it burns, what is left. |
| `flame=greek_fire` | What its flames are, if not ordinary fire. |
| `life=20,60>smoke` | Lasts this long, picked at random between the two. |
| `glow=0.9,ff7a1f` | Gives off light, with an optional colour. |
| `boom=12,fc>fire` | Explodes with this radius, filling the hole. The letters say when: `f` fire, `t` touch, `c` charge, `l` end of life. |
| `cond=1` | How well it conducts electricity, 0 to 1. |
| `zap=glass_shard` | What a charge turns it into. |
| `hard=0.5` | Resistance to explosions, acid and smashing, 0 to 1. |
| `break=gravel` | What it breaks into. |
| `tags=wet,metal` | Groups, for reactions. |
| `pat=wood` | How the colours are laid out: `wood`, `brick`, `bands`, `check` and others. |
| `alpha=0.75` | Opacity. |
| `act=walk,11` | Behaviour written in C++. Copy one from an element that does what you want. |
| `hidden` | Has no button. |

## Reactions

```text
magma + #water = basalt + steam : 0.5
```

When the two on the left touch, they become the two on the right. `#water` means everything tagged `water`, `_` leaves that side as it was and `.` removes it. After the colon come the conditions, in any order:

- `0.5` is the chance each tick (1 if left out)
- `>100` and `<0` limit the temperature
- `+50` or `-50` heats or cools both
- `charged` needs electricity in one of them
