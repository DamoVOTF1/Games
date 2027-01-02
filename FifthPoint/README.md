# Fifth Point

A space story told from the cockpit, for Unreal Engine 5.9. You are Alpha Four, on your first posting. In the first mission you cross into
Sol at Saturn, form up with Alpha wing, and land on your first ship, the cruiser UTA Warthog. In the second she takes you to a system with
two suns, and you launch from her bay with the 53rd Crows for a training fight: Alpha wing against Beta wing. In the third you learn what
torpedoes do to a cruiser, and what fighters are for. In the fourth the Warthog is home with the 5th Fleet, and you take the captain across to the flagship.

An original game in the spirit of the big-ship space sims of the 1990s. The story, ships, places, pictures and music are its own.

![The captain's transport goes aboard the flagship](Docs/FifthFleet.jpg)

![Three corvettes, two frigates, a liner and a tanker](Docs/Corvettes.jpg)

![The crossing](Docs/Crossing.jpg)

![In formation, with Saturn ahead, and passing the Warthog](Docs/Mission.jpg)


![UTA Warthog, after fifteen years](Docs/Warthog.jpg)

![Her launch bay: ten stalls](Docs/LaunchBay.jpg)

![Two carriers, a destroyer and a dreadnought](Docs/Fleet.jpg)

![UTA Owl, and Kronos Yard](Docs/OwlAndYard.jpg)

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
| Roll | Q and E | Bumpers |
| Sideways | A and D | Right stick, left and right |
| Throttle | W and S | Right stick, up and down |
| Lasers | Left mouse | Right trigger |
| Missiles | Right mouse | Left trigger |
| Full throttle, stop | F, X | D-pad up, down |
| Burner | Shift | A |
| Drift: engines off, keep going | Space | B |
| Join the formation, and hold it | N | Press the left stick |
| Match the leader's speed | M | Press the right stick |
| Nearest target, the next one, whoever is on you | T, Y, G | D-pad left, D-pad right |
| Look round the cockpit | Hold Ctrl and move the mouse | |
| Look at where you are going next | Tab | X |
| Cockpit or behind the ship | V | Y |
| Pause | Escape or P | Menu |

## Change the story

`Content/Tuning/Mission01.ini` to `Mission04.ini` are the missions: what is said on the mission board and what is shown on it, who is there and
what they do, each thing the player is asked to do, and every word on the radio. The top of each file says how it works. After changing what
somebody says, run `Tools/make_voices.py` to record it again.

| Area | File | Code |
|---|---|---|
| The missions and what is said | `Mission01.ini` to `Mission04.ini` | `Mission/` |
| Taking somebody from ship to ship | `Mission04.ini` | `Carry` in `Mission/Mission.cpp` |
| Landing gear | `Content/Models` | `Tools/models/gear.py`, and `MoveLegs` in `World/SpaceWorld.cpp` |
| Torpedoes and point defence | `Flight.ini`, `Mission03.ini` | `Strike`, `Run`, `Chase` and `Defend` in `Mission/Mission.cpp` |
| The ten stalls in the launch bay | | `Mission/Stalls.h`, and `stall` in `Tools/models/warthog.py` |
| Faces on the radio | `Content/Textures/Face_*.jpg` | `Tools/make_faces.py` |
| Who holds which system, and their planets | `Content/Stars/Story.csv` | `Map/Chart.cpp` |
| Collisions, damage and repairs | `Flight.ini`, and `Shapes.ini` for weights and shapes | `Mission/Crash.cpp`, `Mission/Damage.cpp`, `Tools/make_shapes.py` |
| Wreckage | `Content/Models` | `Tools/models/wreck.py` |
| Lasers and missiles | `Flight.ini` | `Mission/Arms.cpp` |
| How the other pilots fight, and the score | `Mission02.ini` | `Dog`, `Score` and `Judge` in `Mission/Mission.cpp` |
| The jets that ships turn with | `Content/Models/*.jets` | `Flight/Jets.cpp`, and `corners` and `outrigger` in `Tools/models` |
| Battle damage and wear | `Content/Models` | `Tools/models/wear.py` |
| Rocks and missiles | `Content/Models` | `Tools/models/targets.py` |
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
| Light and heavy cruisers, destroyer, dreadnought, and names | `Content/Models` | `Tools/models/capitals.py` |
| Corvettes, frigates, the liner and the tanker | `Content/Models` | `Tools/models/small.py` |
| Ulysses, Odysseus, Hermes and the torpedo | `Content/Models` | `Tools/models/fighters.py` |
| UTA Owl, Kronos Yard and Stand Fast | `Content/Models` | `Tools/models/works.py` |
| The trainer, heavy bomber, shuttle, freighter, station and cockpits | `Content/Models` | `Tools/models/ships.py` |
| Guns, tanks, rockets, bays and frames they share | | `Tools/models/parts.py` |
| The Milky Way, Saturn, Titan and Deianira | `Content/Textures` | `Tools/make_sky.py` |
| Hull surface and lights | `Content/Textures` | `Tools/make_textures.py` |
| Materials | | `Tools/make_material.py` |

`Rules`, `Flight`, `Mission`, `Map` and `Sound/Synth` contain no Unreal code, so they can be tested without it. `Tools/preview/look.py` takes pictures of
the ships and the mission without Unreal, from the same files.

## Tests

`Tools/Tour.bat` has the finished game show itself round, every screen and both missions, and leaves pictures of it in the game's `Saved/Tour`.

The others need CMake and a C++20 compiler. They fly both missions, at three frame rates, and check that every ship has the jets it needs to turn
and slide any way it is asked to.

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

## Not made here

Stars: the HYG catalogue 4.1 by David Nash, CC BY-SA 4.0, and so are the files in `Content/Stars`. Known planets: the Open Exoplanet Catalogue, MIT.
Fonts: Big Shoulders and Smooch Sans, under the licences beside them in `Content/Fonts`. Voices: Kokoro (Apache 2.0).
