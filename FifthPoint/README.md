# Fifth Point

A space story told from the cockpit, for Unreal Engine 5.9. You are a trainee pilot. In the first mission you cross into a new system at its fifth
Lagrange point and report aboard your first ship, the cruiser UTA Wharthog.

An original game in the spirit of the big-ship space sims of the 1990s. The story, ships, places, pictures and music are its own.

![The fleet, to the same scale](Docs/Fleet.jpg)

![The small ships](Docs/SmallShips.jpg)

## Play

Run `Tools/PackageWindows.bat`. It finds Unreal, makes the materials, builds the game and puts it in `Games\Fifth Point` in your user folder.
`Tools/PackageWindows.bat share` also zips it for friends and puts the zip on GitHub, as a release that never becomes the "latest" one, because that
link belongs to The Collapse.

To work on it in the editor, run `Tools/PackageWindows.bat` once first, because that makes the materials. Then open `FifthPoint.uproject` and press
Play. The level looks empty until you do: the game builds everything when it starts.

| | Keyboard and mouse | Controller |
|---|---|---|
| Steer | Mouse | Left stick |
| Roll | A and D | Bumpers, or right stick |
| Throttle | W and S | Triggers |
| Full throttle, stop | F, X | D-pad up, down |
| Burner | Shift | A |
| Drift: engines off, keep going | Space | B |
| Look at where you are going next | Tab | X |
| Cockpit or behind the ship | V | Y |
| Pause | Escape or P | Menu |

## Change the story

`Content/Tuning/Mission01.ini` is the whole mission: the briefing, who is there and what they do, each thing the player is asked to do, and every
word on the radio. The top of the file says how it works. After changing what somebody says, run `Tools/make_voices.py` to record it again.

| Area | File | Code |
|---|---|---|
| The mission and what is said | `Mission01.ini` | `Mission/` |
| How ships fly, the harbour limit, landing | `Flight.ini` | `Flight/` |
| Ship facts and descriptions | `Ships.ini` | |
| The sun, the sky, brightness, the camera | `World.ini` | `World/` |
| Keys | `Controls.ini` | `Controls/` |
| Volumes | `Sounds.ini` | `Sound/Synth.cpp`, which makes every sound but the voices |
| Menus and the display | | `UI/PilotHUD.cpp`, `Game/PointGameMode.cpp` |
| UTA Wharthog | `Content/Models` | `Tools/models/wharthog.py` |
| Light cruiser, destroyer, dreadnought | `Content/Models` | `Tools/models/capitals.py` |
| The small ships, freighter and station | `Content/Models` | `Tools/models/ships.py` |
| Guns, tanks, rockets, bays and frames they share | | `Tools/models/parts.py` |
| Nebula, giant and moon | `Content/Textures` | `Tools/make_sky.py` |
| Hull surface and lights | `Content/Textures` | `Tools/make_textures.py` |
| Materials | | `Tools/make_material.py` |

`Rules`, `Flight`, `Mission` and `Sound/Synth` contain no Unreal code, so they can be tested without it. `Tools/preview/look.py` takes pictures of
the ships and the mission without Unreal, from the same files.

## Tests

Needs CMake and a C++20 compiler. They fly the whole mission, at three frame rates.

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

## Not made here

Fonts: Big Shoulders and Smooch Sans, under the licences beside them in `Content/Fonts`. Voices: Kokoro (Apache 2.0).
