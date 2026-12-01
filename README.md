# Candy Crush

A small C++ match-three game for a CS1002 semester project. It uses SFML 3.0.2
and an 8x8 board.

## Features

- Adjacent swapping, horizontal/vertical matches, L/T matches, cascades, gravity
  and refill
- Score, target, move limit, timer, username entry and top-10 leaderboard
- Save/Continue, pause, restart, fullscreen mode and mouse/keyboard controls
- Glossy candy sprites, simple gameplay animations and optional sound effects

## Requirements and build

- Linux, C++17, CMake 3.28+, Ninja and SFML 3.0.2
- SFML is fetched by CMake through `FetchContent`

From the project root:

```bash
cmake -S . -B build -G Ninja
cmake --build build --target CandyCrush
./build/CandyCrush
```

Run the executable from the project root or build directory so its relative
level, sprite and audio paths resolve correctly. `leaderboard.txt` and
`savegame.txt` are stored in the project root; the application creates them
when needed.

## Controls

- Menu: Up/Down, Enter or left-click
- Gameplay: left-click to select/swap, `P` pause, `Escape` save and return to
  menu, `M` mute, `F11` fullscreen
- Pause: `P` or `Escape` resumes; choose Resume, Restart or Main Menu
- Results: `R` restarts; `M`, `Escape` or Main Menu returns to the menu
- New Game asks for a username of 1–12 characters. Continue restores a save.

## Level format

`level.txt` contains dimensions, moves/target, then eight rows of eight values:

```text
8 8
20 800
1 2 3 4 5 6 1 2
...
```

Values are `0` empty, then `1` red, `2` orange, `3` yellow, `4` green,
`5` blue and `6` purple.

## Third-party assets

The six candy sprites are used without modification from Ville Seppänen's
[Candy Icons Asset Pack](https://www.villeseppanen.com), licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The sound clips are
copies of clips sourced from MyInstants, including the named voice/music clips
used by the project. Their licensing is not asserted here; the clips are
included as project audio samples.

## Team

1.Raahim Abbas

## Project structure

```text
Candy Crush/
├── CMakeLists.txt
├── README.md
├── level.txt
├── assets/
│   ├── candies/       # six runtime PNG sprites
│   └── audio/         # seven runtime sound files
└── src/main.cpp
```

Generated build files, saves, leaderboard data and backups should not be
committed.
