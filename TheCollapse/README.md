# The Collapse

The version is on the title screen. What changed in each one is in [CHANGELOG.md](CHANGELOG.md).

A 10-floor dungeon crawler RPG. You start somewhere random on a large, procedurally generated map and dig,
fight and explore your way to the exit gate before the floor caves in. Built for Unreal Engine 5.9 in C++.

## Run it

1. Install Unreal Engine 5.9 and a C++ compiler (on Windows, Visual Studio 2026, or 2022 version 17.14 or newer, with "Game development with C++"; on Mac, Xcode).
2. Open `TheCollapse.uproject` and say yes when asked to build the missing module.
3. Press Play. The level looks empty until you do: the game builds everything when it starts.

If the build fails, build from Visual Studio or Xcode instead to see the errors.

**Status:** the rules are compiled and tested without Unreal (see Tests). The Unreal layer has been
type-checked against the Unreal 5.9.0 headers, but not yet built or run in Unreal.

## Make a Windows .exe and play it through Steam

1. Double-click `Tools/PackageWindows.bat`. The first run is slow. It makes `Builds/Windows/TheCollapse.exe`.
2. In Steam: Games > Add a Non-Steam Game to My Library > Browse, and pick that .exe.

To share it, zip the whole `Builds/Windows` folder; the .exe does not work on its own. The tuning files are packed
inside, so run the script again after changing them. For a build that writes logs, run
`Tools\PackageWindows.bat Development` from a command prompt.

Selling or giving it away on Steam itself needs a Steamworks account and an App ID.

## Play

| Key | Does |
|---|---|
| W A S D | Move |
| Left mouse (hold) | Dig, swing, shoot towards the cursor |
| Space | Dodge |
| Q | Drink a potion |
| Mouse wheel | Zoom |
| P | Pause |
| Escape | Pause, or quit from the title or pause screen |
| R | Reload all tuning files and go back to the title |

- Floors 1-3 are stone, 4-6 ice (you slide), 7-10 lava (pools burn). Floor 1 gives you 3 minutes.
- An arrow points to the exit once it is in range. The range grows as time runs out.
- Red floors are boss rooms. Five seconds after you walk in, the gate seals your whole team inside until the boss dies.
  Bosses are optional loot, except on floor 10, where the exit stays locked until you win.
- If your hero falls you take over a companion, and the fallen hero gets back up after a while. If everyone falls, the run ends.
- Gold and gems buy upgrades between floors. An Hourglass costs gems and adds time to the next floor.

## Change it

Numbers, colours and names are in `Content/Tuning`, one file per area. Edit, save, press R in the game. No rebuild needed.

| Area | Tuning file | Code |
|---|---|---|
| Floors (size, time, enemies, theme) | `Floors.ini` | `MapDesign/` |
| Map design (caves, ore, boss rooms) | `MapDesign.ini` | `MapDesign/` |
| Gameplay (sealing, sight, digging, levelling) | `Gameplay.ini` | `Gameplay/Simulation.cpp`, `Combat.cpp` |
| Economy (rewards, shop) | `Economy.ini` | `Economy/` |
| Characters (heroes) | `Characters.ini` | `Characters/` |
| Enemies | `Enemies.ini` | `Characters/`, `Gameplay/Behaviour.cpp` |
| Bosses | `Bosses.ini` | `Gameplay/Behaviour.cpp` |
| Models and colours | `Models.ini` | `Models/` |
| UI | `UI.ini` | `UI/` |
| Camera | `Camera.ini` | `Camera/` |
| Controls | `Controls.ini` | `Controls/` |

Code folders are under `Source/TheCollapse`. The rules (`Rules`, `MapDesign`, `Economy`, `Characters`, `Gameplay`)
contain no Unreal code. `Game/CollapseGameMode` connects them to everything you see.

## Tests

Needs CMake and a C++20 compiler, not Unreal. Run from this folder:

    cmake -S Tests -B Tests/build
    cmake --build Tests/build --config Release
    ctest --test-dir Tests/build -C Release --output-on-failure

After changing numbers, run the built `collapse_tests` with `balance 100` to have a bot play 100 runs and
report how many clear each floor, or with `map 7 3` to print floor 7 with seed 3.

## Not in yet

Online co-op, sound, real art and animation, saving, gamepad support.
