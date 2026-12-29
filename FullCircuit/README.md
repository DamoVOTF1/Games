# Full Circuit

Kart racing seen from above, close up or with the whole circuit on the screen. Built for Unreal Engine 5.9 in C++.

What changed in each version is in [CHANGELOG.md](CHANGELOG.md).

**Status:** v0.011, with four circuits, three of them with a bridge, a career through three classes of kart, and multiplayer for up to eight through Steam. The physics, circuits, rivals, race, pit stops, damage, career and sound are also tested without Unreal.

## Build it

Double-click `Build Full Circuit.bat` in `Games\FullCircuitBuilder`. It compiles the game with your Unreal 5.9 and puts it in `Games\Full Circuit`
in your user folder. To work on it in the editor, build it once first, because that makes the materials. Then open `FullCircuit.uproject` and press Play.
The level looks empty until you do: the game builds everything when it starts.

This game shares nothing with any other: its code, art, folder and settings are its own.

## Drive

| | Keyboard | Controller |
|---|---|---|
| Gas, brake | W and S, or Up and Down | A and B, or the triggers |
| Steer | A and D, or Left and Right | Left stick |
| Back on the track | R | Y |
| Close view or whole circuit | V | X |
| Pause | Escape or P | Menu |

Brake in a straight line, because a tyre that is braking has less left for turning. The panel at the bottom right is your kart
from above. Parts and tyres turn orange and then red as they break and wear, and a tyre goes pale while it slides.

For new tyres and repairs, keep to the pit side after the last corner, go in behind the wall, and stop in box 1. The speed limit works by itself.

**Controllers.** Xbox controllers work as they are. A Steam Controller only does when Steam turns it into one: in Steam choose Games, Add a Non-Steam Game,
pick `FullCircuit.exe`, choose a gamepad layout for it, and start the game from Steam.

Hold too much lock and the back steps out. Ease off to gather it up. Drifting costs speed and rubber.

Sit close behind somebody on the straights: their tow is worth about 5 km/h.

**Flags.** Yellow means trouble ahead: a stopped kart, debris, or a marshal on the track. Slow down and don't pass. Blue means somebody is about to lap you. Green
means the trouble is over. Nobody penalises you for ignoring them yet.

## Karts

Every part of every kart is on one scale from 0 to 10, and so is the kart, which is the average of them. An upgrade is one tenth.

| Class | From | To | Power | Top speed |
|---|---|---|---|---|
| Basic | 0.2 | 0.8 | 14 to 22 hp | 80 to 96 km/h |
| Intermediate | 0.8 | 1.4 | 22 to 34 hp | 96 to 115 km/h |
| Racing | 1.4 | 2.0 | 34 to 47 hp | 115 to 138 km/h |

## Career

Eight races a year. The top three move up a class. Damage and wear carry over from race to race, and everybody spends what they win on their karts. It saves
by itself, to `Career.txt` in `AppData\Local\FullCircuit\Saved`. New career in Settings goes back to the beginning.

## Multiplayer

Two to eight people, each on their own PC, over the internet.

1. Everybody needs Steam running and signed in, and has to be a friend of whoever invites them. Everybody needs the same version of the game: the build puts a zip to give away in `Games`, next to the game, and then asks whether to put it on GitHub for them.
2. Everybody opens the game and chooses Multiplayer.
3. One invites the others from the list, and they pick Join. More can be invited from the garage.
4. Whoever made the room picks the class, the money, the circuit, the laps and how many karts the computer drives. Everybody fits whatever parts they like, and it starts once all of them are ready.

Steam shows you as playing Spacewar. The game has no number of its own on Steam, so it borrows the one Valve lends out for trying things. With a number of
its own, change it under `[Online]` in `Race.ini`. While Multiplayer is open Steam may use its own controller layout for Spacewar. If a Steam Controller stops
working there, give Spacewar a gamepad layout in Steam.

Each PC drives its own player's kart and tells all the others where it is thirty times a second. The host's also drives the computer's karts, and those of
anybody who has left. If the host leaves, the next in the room takes over.

## Change it

Numbers, colours and names are in `Content/Tuning`. Edit, save, and press F5 in the game when playing from the editor. In a finished build they are
packed inside, so build again.

| Area | Tuning file | Code |
|---|---|---|
| Weight, engine, tyres, suspension, wear and damage | `Karts.ini`, and `Cars.ini` for a later season | `Cars/Car.cpp` |
| The career: money, prices, seasons, parts, people, and everything anybody says | `Career.ini` | `Career/` |
| Playing with friends | `[Online]` in `Race.ini` | `Net/Together.cpp`, and `Net/SteamLine.cpp` for Steam itself |
| Hitting each other | `[Bodies]` in `Karts.ini` | `Race/Race.cpp`, `Cars/Car.cpp` |
| How the others drive, and how often they get it wrong | `[Rookie]`, `[Pro]` and `[Ace]` in `Race.ini` | `Cars/Driver.cpp` |
| Marshals, flags and debris | | `Race/Marshals.cpp`, `Look/Trackside.cpp` |
| Pit stops, and how far walls give | `Race.ini`, and `[Pits]` in each circuit's file | `Race/Race.cpp`, `Track/Barriers.cpp` |
| How damage looks | | `Look/Panels.cpp`, `World/CarModels.cpp` |
| How fast the game runs, rivals, colours | `Race.ini` | `Race/`, `Cars/Driver.cpp` |
| Where a circuit goes, how high it is and what is beside it | `AlderPark.ini`, `SaltHarbour.ini`, `CopperCanyon.ini`, `FrostHollow.ini` | `Track/`, `Look/Scenery.cpp` |
| Bridges. They are made wherever a circuit crosses itself, with the higher road on top | `[Layout]` in each circuit's file | `Track/Track.cpp`, `Look/Bridges.cpp` |
| The camera, the shots before a race, and how much karts seem to lean | `Camera.ini` | `Look/Chase.cpp`, `Look/Framing.cpp`, `Look/Arrival.cpp`, `World/CarModels.cpp` |
| Keys | `Controls.ini` | `Controls/` |
| Volumes | `Sounds.ini` | `Sound/Engines.cpp`, which makes every sound as it is played |
| Smoke, marks, sparks, wreckage | | `Look/Effects.cpp`, `World/Dirt.cpp` |
| Menus and the display | | `UI/CircuitHUD.cpp`, `Game/CircuitGameMode.cpp` |
| Models | files in `Content/Models` | `python Tools/make_models.py` (needs `pip install bpy scikit-image`) |
| Your kart in the display | `UI_Kart_*.png` in `Content/Textures` | `python Tools/make_ui.py`, after changing the kart's model |
| Painted ground | files in `Content/Textures` | `python Tools/make_ground.py` (needs numpy, scipy, Pillow, and the tests built) |
| Materials | | `Tools/make_materials.py`, run by the build |

After changing where a circuit goes or how high it is, run `make_ground.py`, or the picture will not match the grip.

`Rules`, `Track`, `Cars`, `Race`, `Career`, `Sound/Engines`, `Net/Together` and most of `Look` contain no Unreal code, so they can be tested without it.
`python Tools/preview/scene.py AlderPark 8 out.png` draws a race from the same code in Blender.

## Tests

Needs CMake and a C++20 compiler. Run from this folder:

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

`circuit_tests Upgrades` runs only one of them: Weight, Heavier, Turning, Upgrades, Drifting, Damage, Pitting, Tracks, Bridges, Surroundings, Drafting, Collisions, Manners, Flags, Screens, Following, Keys, Racing, Careers, Dirt, Sounds or Online.
