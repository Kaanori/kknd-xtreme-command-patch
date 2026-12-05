# KKnD Xtreme Command Patch

An unofficial patch for **Krush Kill 'N Destroy Xtreme** (Steam 2026 edition v2.1.2 and the GOG release) that adds modern RTS commands to the 1997 game:

- **Rally points** for production buildings
- **Attack-move** - walk somewhere and fight everything on the way
- **Defend** a spot or a building - attack enemies nearby, then return to the post
- **Formations** - group moves spread out instead of piling onto one tile
- **Pathfinding** - units plan a path around cliffs, water and buildings instead of hugging the first edge they hit
- **Group camera** - double-tap a group key to jump the camera to that group
- **Game speed** - Numpad + / - (50 % to 300 %)
- **Smarter tankers** - oil tankers pick the nearest free drill rig and power station (by real path length and queue) on every trip, and step aside when two of them block each other

It is a single `version.dll` dropped into the game folder. The game files are not modified; delete the DLL and the game is back to normal.

> **Single player only.** The patch switches itself off in multiplayer (multiplayer runs in lockstep; changing orders on one machine would desync the game).
>
> **Supported versions:** Steam v2.1.2 (`kknd.exe`) and GOG (`KKNDgame.exe`, also the German fan patch `KKNDgame_deutsch.exe`). On any other exe the patch detects the mismatch, writes a note to `kknd-patch.log` and does nothing. A game update may need a new patch release.

## Controls

| Command | How |
|---|---|
| Set rally point | Select a production building (Outpost / Clanhall, Machine Shop, Blacksmith, Beast Enclosure), then **Ctrl + left-click** on the ground. New units from that building walk there. |
| Clear rally point | Select the building, **Ctrl + left-click** on the building itself |
| Attack-move | Select combat units, **Ctrl + left-click** on the ground |
| Defend a spot | Select combat units, **Ctrl + D + left-click** on the ground (shorter chase distance) |
| Defend a building | Select combat units, **Ctrl + left-click** on one of your buildings |
| Stop attack-move / defend | Give the units any normal order (click without Ctrl) |
| Jump to group | Press a group key (**1-9, 0**) twice quickly. Groups are assigned with Ctrl + number as usual. |
| Game speed | **Numpad +** / **Numpad -**: 50 %, 75 %, 100 %, 150 %, 200 %, 300 % |

Formations and pathfinding work automatically on every normal move order of ground units. Aircraft and tankers keep the game's own behaviour.

Rally points are not drawn on the map; the next unit built shows where it is.

## Installation

1. Download `kknd-xtreme-command-patch-<version>.zip` from the [Releases](../../releases) page.
2. Open the game folder:
   - **Steam:** right-click **Krush Kill 'N Destroy Xtreme** → *Manage* → *Browse local files* (folder with `kknd.exe`)
   - **GOG:** the install folder of KKnD Xtreme (folder with `KKNDgame.exe`)
3. Copy `version.dll` and `kknd-patch.ini` from the zip into that folder.

**Windows (10/11):** done - start the game.

**Linux / Steam Deck (Proton):** Proton prefers its own `version.dll`, so tell it to load the one from the game folder. In Steam: right-click the game → *Properties* → *General* → *Launch options*:

```
WINEDLLOVERRIDES="version=n,b" %command%
```

GOG on Linux (Heroic, Lutris, umu-run, plain Wine): set the same environment variable `WINEDLLOVERRIDES=version=n,b` for the game (Heroic: game settings → *Advanced* → *Environment variables*; Lutris: *System options* → *Environment variables*).

GOG notes: the GOG release does not contain the fixes that the 2026 Steam edition added to the game itself (e.g. around mission victory). The KKnD HiRes mod has not been tested together with the patch yet.

**Check that it works:** after starting the game there is a `kknd-patch.log` in the game folder whose first line says `KKnD Xtreme Command Patch ... active`.

### Uninstall

Delete `version.dll`, `kknd-patch.ini` and `kknd-patch.log` from the game folder (and remove the launch option on Linux).

## Settings

`kknd-patch.ini` (next to the DLL) switches each feature on or off and holds a few numbers:

| Key | Default | Meaning |
|---|---|---|
| `RallyPoints`, `AttackMove`, `Defend`, `Formation`, `Pathfinding`, `GroupCamera`, `GameSpeed`, `Tankers` | 1 | 1 = on, 0 = off |
| `DefendRadius` | 288 | Pixels around the defended spot in which enemies are attacked (32 px = 1 tile) |
| `DefendChase` | 416 | Units never chase further than this from their post |
| `PointDefendChasePercent` | 50 | Ctrl+D point defend uses this percentage of `DefendChase` |
| `DoubleTapMs` | 400 | Max time between the two presses for the group camera |
| `Log` | 1 | Write `kknd-patch.log` |

## Known limitations

- Rally points have no marker on the map.
- Pathfinding plans around terrain and buildings; units of your own army still bump into each other in very narrow passages, but they re-plan when stuck (up to four times per order).
- The group camera centres on the average position of the group; a group spread across the map puts the camera between its parts.
- Rally points, attack-move and defend orders are not stored in savegames.
- Game speed has no on-screen indicator; it starts at 100 % and is kept between missions until the game is restarted. Above about 200 % the speed depends on how fast your PC can run the game.

## Bug reports

Please open an issue and attach `kknd-patch.log` from the game folder. If the game crashed, the Steam version writes a `kknd-<date>-crash.zip` into the game folder. It contains a memory dump that may hold personal data (player names, chat, saves), so check with the maintainer before sharing it publicly.

## How it works

`version.dll` is a proxy: the game imports three functions from Windows' `version.dll`; this DLL forwards all of them to the real system DLL and, when loaded into `kknd.exe`, hooks one function that the game calls once per mission tick. Everything else (reading the selection and mouse, sending move/attack orders through the game's own event system, reading the tile map for pathfinding) happens from that hook. The game's code and the map data are only read, never changed - apart from that single 7-byte hook.

The reverse-engineering notes (German) with every address and the evidence for it are in [`docs/research-notes-de.md`](docs/research-notes-de.md). The decompilation by [wdigger/OpenKKND](https://github.com/wdigger/OpenKKND) of the original Windows release was a big help in recognising the game's structures.

## Building

Needs the 32-bit MinGW-w64 cross compiler (`i686-w64-mingw32-gcc`, package `mingw-w64-gcc` on Arch, `gcc-mingw-w64-i686` on Debian/Ubuntu).

```
./package.sh        # builds src/version.dll and dist/kknd-xtreme-command-patch-<version>.zip
```

## Support

If you enjoy the patch, you can buy me a coffee: [![Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/lowbuget)

## Disclaimer

This is a fan project. It is not affiliated with or endorsed by the publishers or developers of KKnD. You need to own the game (Steam or GOG). No game files are included or distributed.

Licence: MIT (see `LICENSE`).
