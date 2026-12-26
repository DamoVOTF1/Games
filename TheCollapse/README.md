# The Collapse

The version is on the start screen. What changed in each one is in [CHANGELOG.md](CHANGELOG.md).

A 10-floor dungeon crawler RPG. You start somewhere random on a large, procedurally generated map and dig,
fight and explore your way to the exit gate before the floor caves in. Built for Unreal Engine 5.9 in C++.

## Run it

1. Install Unreal Engine 5.9 and a C++ compiler (on Windows, Visual Studio 2026, or 2022 version 17.14 or newer, with "Game development with C++"; on Mac, Xcode).
2. Open `TheCollapse.uproject` and say yes when asked to build the missing module.
3. Press Play. The level looks empty until you do: the game builds everything when it starts.

If the build fails, build from Visual Studio or Xcode instead to see the errors.

**Status:** v0.003 was built and played in Unreal 5.9. Later versions are checked against the Unreal 5.9 headers before release.

The people in the game are clothes and armour hung on the animated bodies that come with Unreal. The build script copies them from your own
install, so they are not in this repository. Playing from the editor without running the script first shows simple shapes.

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
| E (hold) | Dig towards the cursor |
| Q | Use your weapon towards the cursor: one press, one attack |
| Left Shift | Sprint |
| Space | Jump: clears lava and slams |
| 1 to 4 | Choose a weapon |
| 5 to 0 | Cast a spell you are clever enough for |
| F | Drink a potion |
| M | The big map |
| Tab | Your character: spend points, choose a class |
| Mouse wheel | Zoom |
| P | Pause |
| Escape | Pause, or go back a page in the menus |
| F5 | Reload all tuning files and go back to the start screen |

You can change the keys, screen, graphics and more in the options.

- You start as a man (Strength 3, Constitution 3, Intelligence 2, Dexterity 2) or a woman (2, 3, 3, 3), alone, with a pickaxe
  that does 1 damage. Everything else you have to find.
- One monster in ten drops an item, and every boss does. Items come in four tiers: common, rare, unique and legendary.
  Each tier has a melee weapon, a ranged weapon, a staff and two charms.
- Strength digs faster, Constitution is health, Intelligence is mana and spells, Dexterity is sprint and jumping.
- Killing things gives XP, at least 350 on floor 1 and 1000 for a boss, and each block you dig gives 1. Level 2 takes 1000 XP and each
  level after costs twice the last. A level is 2 points. At level 3 you become a miner, archer or mage, and get
  a basic weapon of that kind.
- With 3 Strength a stone tile takes 3 hits to break. Each point more takes one hit off. Ice and lava rock are harder.
- Floors 1-3 are stone, 4-6 ice (you slide), 7-10 lava (pools burn). Floor 1 gives you 3 minutes.
- An arrow points to the exit once it is in range. The range grows as time runs out.
- There is more to fighting than pressing the button. The game leaves you to find out what.
- There is a shop near the start of floor 1, and one in the rest area after every floor. What is on the table is rolled from the
  things that can drop. Stand at something and press E to buy it, or talk to the shopkeeper for upgrades and potions.
- In the rest area there is no clock and nothing to fight, and the fire gives you your health back. The gate leads down.
- Some caves have a boss in them. Nothing tells you which. Five seconds after you walk in, you are sealed inside until it
  dies. There are seven bosses, in a new order every run, each with its own way of fighting. Each drops an item and a map of the floor.
  On floor 10 the exit is locked until you win.
- If you die, or time runs out, the run is over.
- Gold and gems buy upgrades between floors. An Hourglass costs gems and adds time to the next floor.

## Change it

Numbers, colours and names are in `Content/Tuning`, one file per area. Edit, save, press F5 in the game. No rebuild needed.

| Area | Tuning file | Code |
|---|---|---|
| Floors (size, time, enemies, theme) | `Floors.ini` | `MapDesign/` |
| Map design (caves, ore, boss rooms) | `MapDesign.ini` | `MapDesign/` |
| Gameplay (sealing, sight, sprint, jump) | `Gameplay.ini` | `Gameplay/Simulation.cpp`, `Combat.cpp` |
| Economy (rewards, upgrades) | `Economy.ini` | `Economy/` |
| Shop tables (how many items, prices) | `Items.ini` | `Gameplay/Simulation.cpp` |
| Characters (start, stats, XP) | `Characters.ini` | `Characters/HeroSheet.cpp` |
| Classes | `Classes.ini` | `Characters/HeroSheet.cpp` |
| Weapons | `Weapons.ini` | `Characters/Gear.cpp` |
| Items and their tiers | `Items.ini` | `Characters/Gear.cpp` |
| Spells | `Spells.ini` | `Gameplay/Combat.cpp` |
| Enemies | `Enemies.ini` | `Characters/`, `Gameplay/Behaviour.cpp` |
| Skills learnt by fighting | `Skills.ini` | `Characters/Skills` |
| Bosses | `Bosses.ini` | `Gameplay/Bosses.cpp` |
| Colours, light and effects | `Models.ini` | `Models/` |
| Models | files in `Content/Models` | `Tools/make_models.py` and `Tools/models/` |
| Rock and floor textures | pictures in `Content/Textures` | `Tools/make_textures.py` |
| Sounds and music | `Sounds.ini`, files in `Content/Sounds` | `Sound/Soundscape.cpp`, `Tools/make_sounds.py` and `Tools/sounds/` |
| UI | `UI.ini` | `UI/` |
| Start screen and options | keys start from `Controls.ini` | `Options/`, `UI/CollapseMenu.cpp`, `Gameplay/Stage.cpp` |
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

The models and textures are made by scripts in `Tools`, which need Python with numpy, scipy, scikit-image,
fast-simplification, embreex and Pillow. You only need them to change how something is shaped or drawn.

## Not in yet

Online co-op, sound, saving, gamepad support.
