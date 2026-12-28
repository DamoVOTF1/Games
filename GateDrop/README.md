# Gate Drop

3D motocross. Forty bikes, one gate, three laps, and a sunset to finish before. Built for Unreal Engine 5.9 in C++.

What changed in each version is in [CHANGELOG.md](CHANGELOG.md). The version is on the start screen.

**Status:** v0.001 has not been built in Unreal yet. The race, the track and the models are tested without it.

## Build it

The easy way: copy `Tools/UpdateAndBuild.bat` to a folder of its own (`Games\GateDropBuilder`, say) and double-click it there. It fetches the
newest version, builds it with your Unreal 5.9 and puts it in `Games\Gate Drop` in your user folder. In Steam, use Add a Non-Steam Game and pick
`GateDrop.exe` in that folder, once. Running it again only builds if there is something newer.

`UpdateAndBuild.bat share` does the same and then puts a zip for friends on the [releases page](https://github.com/DamoVOTF1/Games/releases).
It never becomes the "latest" release, because that link belongs to The Collapse.

To work on it in the editor, run `Tools/PackageWindows.bat` once first, because that makes the materials. Then open `GateDrop.uproject` and press Play.
The level looks empty until you do: the game builds everything when it starts.

## Ride

| | Keyboard | Controller |
|---|---|---|
| Gas, brake | Up and Down, or W and S | Triggers |
| Steer | Left and Right, or A and D | Left stick |
| Crouch before a jump | Space | A |
| Trick, in the air | Space, with Left or Right for another | A |
| Backflip, in the air | Brake + Space | Left trigger + A |
| Boost | Shift | X or right bumper |
| Camera | C | Y |
| Pause | Escape or P | Menu |

- **Landing.** In the air the gas lifts the nose and the brake drops it. Come down with the bike lying along the slope and you keep your speed, and
  get some boost. Come down flat and you lose it. Come down nose first and you go over the bars.
- **Jumps.** Too fast is as bad as too slow: you want to land on the way down the far side.
- **Corners.** There is a bank on the outside of each one, and the higher you ride it the more grip you have.
- **Tricks.** Let go before you land.
- **The gate** drops when it feels like it. Holding the gas early costs nothing.

## Change it

Numbers, colours and names are in `Content/Tuning`. Edit, save, press F5 in the game. In a finished build they are packed inside, so build again.

| Area | Tuning file | Code |
|---|---|---|
| The circuit and its jumps | `Track.ini` | `Track/` |
| How the bikes ride, landings, boost | `Bike.ini` | `Race/` |
| Rivals, levels, laps, names, kits | `Riders.ini` | `Race/`, `Riders/MotoPack.cpp` |
| Ground colours, plants, the sun and the lights | `World.ini` | `Scenery/`, `World/` |
| Cameras | `Camera.ini` | `Camera/` |
| Keys | `Controls.ini` | `Controls/` |
| Volumes | `Sounds.ini` | `Sound/Racket.cpp`, which makes every sound as it is played |
| How riders sit, stand and do tricks | | `Riders/Pose.cpp` |
| Menus and the display | | `UI/MotoHUD.cpp`, `Game/MotoGameMode.cpp` |
| Models | files in `Content/Models` | `Tools/make_models.py` and `Tools/models/` |
| Pictures and sponsors | files in `Content/Textures` | `Tools/make_textures.py` |
| Materials | | `Tools/make_material.py` |

`Rules`, `Track`, `Race`, `Scenery`, `Riders/Pose` and `Sound/Racket` contain no Unreal code, so they can be tested without it. `Tools/preview` draws the
place in a browser from the same code, for checking how it looks.

## Tests

Needs CMake and a C++20 compiler. Run from this folder:

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

`gatedrop_tests Race` runs only one of them: Track, Race, Player, Tricks, Poses, Scenery, Effects or Sound.
