# Changelog

## 1.1.0 - 2026-12-05
- GOG support: the same `version.dll` now also works with the GOG release (`KKNDgame.exe`, English and the German fan patch `KKNDgame_deutsch.exe`). The patch detects the game version at start and writes it to the log.

## 1.0.0 - 2026-12-05
Tested in the Survivor and Mutant campaigns.
- Rally points: units the game sends elsewhere right after leaving the building (e.g. beasts from the Beast Enclosure) are sent to the rally point again.
- Tankers: on every trip they choose the nearest free drill rig / power station (path length plus a penalty per tanker already waiting there) instead of the one fixed at the start; a tanker waiting more than ~600 ticks in a queue looks for another one; when two tankers block each other, one steps aside and continues its shuttle (`Tankers` in the ini).
- Game speed control: Numpad + / - switches between 50 %, 75 %, 100 %, 150 %, 200 % and 300 % (single player only, `GameSpeed` in the ini).

## 0.4.0 - 2026-12-05
First public release (beta).
- Rally points for production buildings (Ctrl + left-click with the building selected).
- Attack-move (Ctrl + left-click with combat units selected).
- Defend a spot (Ctrl + D + left-click) or a building (Ctrl + left-click on your building); point defend chases half as far.
- Formations: group moves spread over free tiles around the target.
- Pathfinding: A* over the tile map, smoothed into straight legs; re-plans when units get stuck.
- Group camera: double-tap a group key to centre the camera on that group.
- `kknd-patch.ini` to switch features off and tune defend distances.
- Only active in `kknd.exe` v2.1.2 and in single player.
