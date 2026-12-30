# Fifth Point

A space story told from the cockpit, for Unreal Engine 5.9. You are Alpha Four, on your first posting. In the first mission you cross into
Sol at Saturn, form up with Alpha wing, and land on your first ship, the cruiser UTA Warthog.

An original game in the spirit of the big-ship space sims of the 1990s. The story, ships, places, pictures and music are its own.

![The crossing](Docs/Crossing.jpg)

![In formation, with Saturn ahead, and passing the Warthog](Docs/Mission.jpg)

![The two carriers](Docs/Carriers.jpg)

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
| Match the leader's speed | M | Press the right stick |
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
| UTA Warthog | `Content/Models` | `Tools/models/warthog.py` |
| Carriers | `Content/Models` | `Tools/models/carriers.py` |
| The crossing | `Content/Models`, `Content/Textures` | `Flight/Gate.cpp`, `Tools/models/passage.py` |
| The star map, and the stars in the sky | `Content/Stars` | `Map/`, `Tools/make_stars.py` |
| Light cruiser, destroyer, dreadnought | `Content/Models` | `Tools/models/capitals.py` |
| The small ships, freighter and station | `Content/Models` | `Tools/models/ships.py` |
| Guns, tanks, rockets, bays and frames they share | | `Tools/models/parts.py` |
| The Milky Way, Saturn and Titan | `Content/Textures` | `Tools/make_sky.py` |
| Hull surface and lights | `Content/Textures` | `Tools/make_textures.py` |
| Materials | | `Tools/make_material.py` |

`Rules`, `Flight`, `Mission`, `Map` and `Sound/Synth` contain no Unreal code, so they can be tested without it. `Tools/preview/look.py` takes pictures of
the ships and the mission without Unreal, from the same files.

## Tests

Needs CMake and a C++20 compiler. They fly the whole mission, at three frame rates.

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

## Not made here

Stars: the HYG catalogue 4.1 by David Nash, CC BY-SA 4.0, and so are the files in `Content/Stars`. Known planets: the Open Exoplanet Catalogue, MIT.
Fonts: Big Shoulders and Smooch Sans, under the licences beside them in `Content/Fonts`. Voices: Kokoro (Apache 2.0).
