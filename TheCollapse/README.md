# The Collapse

The version is on the start screen. What changed in each one is in [CHANGELOG.md](CHANGELOG.md).

A 10-floor dungeon crawler RPG. You start somewhere random on a large, procedurally generated map and dig,
fight and explore your way to the exit gate before the floor caves in. Built for Unreal Engine 5.9 in C++.

## Run it

1. Install Unreal Engine 5.9 and a C++ compiler (on Windows, Visual Studio 2026, or 2022 version 17.14 or newer, with "Game development with C++"; on Mac, Xcode).
2. Open `TheCollapse.uproject` and say yes when asked to build the missing module.
3. Press Play. The level looks empty until you do: the game builds everything when it starts.

If the build fails, build from Visual Studio or Xcode instead to see the errors.

**Status:** built in Unreal 5.9 up to v0.031. Later versions are checked against the Unreal 5.9 headers before release.

The people in the game are clothes and armour hung on the animated bodies that come with Unreal. The build script copies them from your own
install, so they are not in this repository. Playing from the editor without running the script first shows simple shapes.

## Make a Windows .exe and play it through Steam

1. Double-click `Tools/PackageWindows.bat`. The first run is slow. It makes the game in `Builds/Windows`, then
   copies it to `Games\The Collapse` in your user folder. Every version goes to that same folder. After that it puts a copy on
   GitHub for your friends: see below.
2. In Steam: Games > Add a Non-Steam Game to My Library > Browse, and pick `TheCollapse.exe` in that folder. You only do this once.

The tuning files are packed inside, so run it again after changing them. For a build that writes logs, run
`Tools\PackageWindows.bat Development` from a command prompt.

Selling or giving it away on Steam itself needs a Steamworks account and an App ID.

## Share it with friends

`Tools/PackageWindows.bat` does this as well. When the game is built, it zips it as `TheCollapse-for-Friends-v` and the number, and puts it
on the [releases page](https://github.com/DamoVOTF1/Games/releases), where anyone can download it. Every version you build gets a release of
its own, with what is new in it, and the old ones stay. [This link](https://github.com/DamoVOTF1/Games/releases/latest) always leads to the
latest. Building the same version again swaps its file. The first time, it installs GitHub's uploader and asks you to sign in to GitHub, before it starts building. If either of
those does not work, it opens the page for you to drop the zip on.

`Tools/UpdateAndBuild.bat` does everything in one go. Copy it to a folder of its own (`Games\TheCollapseBuilder`, say) and double-click it there: it
fetches the newest version from here, builds it and puts the playable game on the Releases page. It keeps what Unreal compiled, so the next
build is quicker, and does nothing when the newest version is built already.

To build without uploading, run `Tools\PackageWindows.bat local`.

## Play

| Key | Does |
|---|---|
| W A S D | Move |
| Left mouse (hold) | Swing your pickaxe towards the cursor: it digs, and hits whatever is in the way |
| Right mouse | Use your weapon towards the cursor: one press, one attack |
| Left Ctrl (hold) | Stand still while you aim |
| E | In a shop: buy, or talk |
| Mouse, on the Tab screen | Click a thing in your bag to use it, or drag it where you want it. Point at anything to see what it does |
| Left Shift | Sprint |
| Space | Jump: clears lava and slams, and takes stamina |
| 1, 2, 3, 4, Q, E | Whatever you have put there on the Tab screen: a weapon goes in your hand for the right mouse button, a spell is cast and a potion is drunk |
| 7 to 0 | More spells |
| R, F | Drink a potion of health, or of mana: the smallest that will fill you up |
| M | The big map |
| Tab or I | Everything about you: stats and skills on the left, you in the middle, your bag on the right, weapons and spells below |
| Mouse wheel | Zoom |
| P | Playing together: ask whoever is beside you to join you, or say yes |
| T | Playing together: say something |
| Y, N | Yes or no to a friend on Steam who has invited you |
| Pause | Pause |
| Escape | The menu, wherever you are, or back a page in it |
| F5 | Reload all tuning files and go back to the start screen |

You can change the keys, screen, graphics and more in the options.

- New here? The tutorial on the start screen goes through everything in a room with no clock, where nobody can die. It does not tell you
  about the bosses, or how to learn skills.
- The leaderboard keeps the ten best runs on your PC: whoever got out, then how far down, bosses, and gold. Giving up counts.
- You are called by your Steam name. You start as a man (Strength 3, Constitution 3, Intelligence 2, Dexterity 2) or a woman
  (2, 3, 3, 3), alone, with nothing but a pickaxe. It is ethereal: it takes up no slot, and does 0.5 damage to monsters. With no
  weapon in your hand, you punch for 1. Two boxes at the bottom of the screen show what each mouse button does.
- One monster in ten drops an item, and every boss does. There are 200 of them, and most of them are rubbish: 80 common,
  58 uncommon, 36 rare, 18 unique and 8 legendary. Common ones (white) have no stat points, uncommon (green) have 1, rare (blue) 2, unique (purple) 4 and a skill, and legendary (orange) 8 and two skills. The skills work by
  themselves.
- You wear one thing each on your head, chest, hands, arms, legs, feet and neck, and two rings. You can have a weapon on any of six
  keys, and only the one in your hand gives its stats. Better things go on by themselves, and once you have a class you only swap to a weapon that is for it and does more damage a second; the rest goes in your bag, to swap or sell. What you wear shows,
  all but the rings.
- Nobody knows a spell to begin with, and none are shown. A book teaches you one for good, once you have clicked it in your bag, and only if you have the Intelligence for it. A scroll casts one once, for no mana,
  whoever you are. There are 19 spells in the same five tiers, and four scrolls that take you somewhere else.
- Strength digs faster and hits harder up close, and at 10 each swing reaches the tile behind as well. It also heals you: 0.1 health
  a second to begin with and more with each point above 3, but not for 5 seconds after something hurts you. Constitution is health and how
  soon you can drink another health potion, half of which works at once and the rest over 5 seconds. At 10 you can drink two of each sort one after the other, and at 20 three, each with a wait of its own. Intelligence is mana, spells, staves and mana potions. Dexterity is bows, sprinting,
  how many jumps your stamina is good for, and what you get for things you sell: 10% of what they are worth, up to 50% at 10.
- Killing things gives XP, at least 500 on floor 1 and 1000 for a boss, and each block you dig gives 1. Level 2 takes 1000 XP and each
  level after costs twice the last. A level is 2 points. At level 3 you become a miner, archer or mage. It says so over your head,
  and a mage knows Spark from then on. Everybody starts with two potions of health. A miner gets another, and a mage one of mana. Nobody is given a weapon.
- A bow takes stamina for each shot and a staff takes mana. Without enough, you hit people with it instead, and that goes by
  Strength. Mana comes back by itself, at half speed in a fight. Stamina is slow to come back until a second and a half after a shot.
- With 3 Strength a stone tile takes 3 hits to break. Each point more takes one hit off. Ice and lava rock are harder.
  Black obsidian cannot be dug at all. Loose dirt takes half the hits and sand a quarter, but each block of sand you break slows you by
  10%, up to 50%. It wears off by 5% for each clean tile you walk over.
- Floors 1-3 are stone, 4-6 ice (you slide), 7-10 lava (pools burn). Floor 1 gives you 3 minutes.
- An arrow points to the exit once it is in range: half a second in every eight at first, and longer the nearer you get. The range
  grows as time runs out. On floor 1, if you have not seen it after a minute, you are told what you are doing wrong and shown the way.
- There is more to fighting than pressing the button. The game leaves you to find out what.
- To leave a floor, walk through the arch from the south. There is a little more gold and a gem or two round it. From floor 2, one floor
  in ten has its exit inside a boss's cave.
- The ground shakes with a minute left, with 30 seconds and with 15, and does not stop for the last five. Then the roof comes in.
- Floor 1 is all grubs. From floor 2 there are 22 kinds of monster, each with ideas of its own, and some of them only live among the ice or the lava.
- Frost monsters slow you down and lava ones set you on fire. What is helping and hurting you shows at the top left.
- The small map has you in the middle and opens out as you explore. With the map of the whole floor, the arrow is blue and never goes away.
- There is a shop in the rest area after every floor, with at least one weapon on the table if you have none. What is on the table is rolled from the
  things that can drop. Stand at something and press E to buy it, or talk to the shopkeeper for potions, and click your own things to sell them.
  The price is on each. He has one to three of each potion, and will sell the last seven things back to you for what he paid, but the next one has never heard of them.
- **Spells.** What each one is made of (fire, ice, lightning and so on) is `Look` in `Models.ini`, and `Effects/Effects.cpp` turns that into flames, bolts
  and splinters. Its pictures come from `Tools/make_effects.py`. `python3 Tools/effects/film.py somewhere Fireball Meteor` films them without Unreal,
  cast by the game's own rules and seen from its own camera. A mage works out a new spell at 5, 10, 15, 20 and 25 Intelligence: `Learns` in `Classes.ini`.
- **Playing together.** Up to four of you in one dungeon. One hosts and invites friends from their Steam list, or the friends find the game under
  Play together. Everybody needs Steam running, the game open and the same version, but nobody needs an address. Typing in the address on the
  host's screen works too, on the same network. Until the game has a number of its own on Steam (`Game` in `Online.ini`) it uses the one Valve
  gives everybody for testing, so Steam shows you as playing Spacewar.
  Everybody starts alone somewhere else, with their own money, items and colour. Stand beside somebody and press P to join
  up: then you share what you kill, and monsters near two of you have half as much health again and hit a quarter harder. Nothing pauses.
  Whoever dies drops their gold and gems, and somebody from their party can stand over them for ten seconds without being hit to bring them round.
  In the rest area, press E beside somebody to trade.
  Each of you leaves the floor when you like. Three minutes after the last one is off it, the rest area comes down too. The dead can watch.
  The rules of it are in `Gameplay/Together.cpp`, `Gameplay/Trade.cpp` and `Gameplay/Dungeon.cpp`, the network in `Net` and `Party`, and the numbers under `[Together]`
  in `Gameplay.ini` and `Online.ini`.
- Dave has an anvil in the rest area. Put three things of one tier on it and he makes one of the next tier, or put on one thing you want to keep
  and pay him in gems to improve it, up to three times. Three legendaries make something from above, in red, that you cannot get any other way.
- Bosses and other notable people you have killed come and sit by the fire. Stand next to them and they will tell you what they think. What they
  say is in `Content/Tuning/Afterlife.ini`, and their voices in `Tools/sounds/guests.py`.
- In the rest area there is no clock and nothing to fight, and the fire gives you your health back. The gate leads down.
- Somebody has built houses down here too, one to three on a floor, with a light in the window and smoke coming out of the chimney, and
  you can hear who is at home. Each has a front door with a path up to it and a lantern on both sides. Walk into the door of a red brick house and it opens. A purple one with
  marks on it takes a spell or a staff, or a good few swings of the pickaxe, and a grey one with iron round it has a padlock, which goes by Dexterity: swing at it
  with the left mouse button. The walls are harder: Strength for brick, magic for runes, and nothing for iron. From the inside, a pickaxe gets you out of any of them. There are sheep, puppies, goblins or bears in
  there, each lot with its own ideas, and one in charge with something the matter with it. You get a lot of XP, and the narrator's
  opinion of you. The name of the room comes up for a moment when you walk in. The clock goes on, but nothing hurts you until it has gone.
- Some caves have a boss in them. Nothing tells you which until you are in one. A blue light shuts behind you as you walk in, and the fight
  starts ten seconds later. There is no way out until it dies, and the clock stops meanwhile. There are seven bosses, in a new order
  every run, and no two of them are the same sort of fight, and you never meet the same one twice in a run. The ones you have never met come first, and the game
  remembers that between runs. Floors 1, 2 and 10 always have one, and
  the rest are spread over the floors between. Each drops an item and a map of the floor.
  On floor 10 the exit is locked until you win.
- If you die, or time runs out, the run is over.
- Gold and gems are for the shops.

## Change it

Numbers, colours and names are in `Content/Tuning`, one file per area. Edit, save, press F5 in the game. No rebuild needed.

| Area | Tuning file | Code |
|---|---|---|
| Floors (size, time, enemies, theme) | `Floors.ini` | `MapDesign/` |
| Map design (caves, ore, obsidian, boss rooms) | `MapDesign.ini` | `MapDesign/` |
| Gameplay (sealing, sight, sprint, jump) | `Gameplay.ini` | `Gameplay/Simulation.cpp`, `Combat.cpp` |
| Economy (rewards) | `Economy.ini` | `Economy/` |
| Prices, drops, shops and potions | `Items.ini` | `Characters/Gear.cpp`, `Gameplay/Simulation.cpp` |
| Characters (start, stats, XP) | `Characters.ini` | `Characters/HeroSheet.cpp` |
| Classes | `Classes.ini` | `Characters/HeroSheet.cpp` |
| Weapons | `Weapons.ini` | `Characters/Gear.cpp` |
| Items and their tiers | `Items.ini` | `Characters/Gear.cpp` |
| What unique and legendary items do | `ItemSkills.ini` | `Gameplay/Combat.cpp` |
| Spells | `Spells.ini` | `Gameplay/Combat.cpp` |
| Enemies | `Enemies.ini` | `Characters/`, `Gameplay/Behaviour.cpp`, `Gameplay/Oddities.cpp` |
| Skills learnt by fighting | `Skills.ini` | `Characters/Skills` |
| Bosses | `Bosses.ini` | `Gameplay/Bosses.cpp` |
| Walled rooms, who is in them and what is odd about them | `Rooms.ini` | `Gameplay/Rooms.cpp` |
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

To run only some of them: `collapse_tests only Soil,Maps`. The names are at the end of `Tests/RulesTests.cpp`.

After changing numbers, run the built `collapse_tests` with `balance 100` to have a bot play 100 runs and
report how many clear each floor, with `economy 200` for what each floor pays, or with `map 7 3` to print floor 7 with seed 3.

The models and textures are made by scripts in `Tools`, which need Python with numpy, scipy, scikit-image,
fast-simplification, embreex and Pillow. You only need them to change how something is shaped or drawn. The spoken lines are
computer voices, recorded by `Tools/make_voices.py`.

## Not in yet

Online co-op, saving, gamepad support, a leaderboard that your friends are on too. When there is co-op: as soon as a boss's gate
shuts, everybody who is not inside has to watch the fight, and their map shows where that boss is. The clock is stopped for all of them.
