# Memory Chain Game (C)

A fast, portable terminal-based memory chain game written in pure **ANSI C (C89)** to test your memory and learning power.

Pick a category, recall every previously entered word in exact order, and add **one new valid word** on each stage. Every word is validated against its category dictionary, and every stage cleared awards **+10 points** (plus speed and streak bonuses).

## Features

- **5 Game Modes**
  - **Classic**: Recall previous words in forward order.
  - **Reverse Recall**: Recall previous words in **reverse** order.
  - **Random Start**: The computer picks the first word to memorize.
  - **Mixed Survival**: The active category switches automatically every 5 stages.
  - **Two-Player**: Pass-and-play turns until someone makes a mistake.
- **3 Difficulty Levels**
  - **Easy**: 3 lives, no time limit.
  - **Medium**: 2 lives, 15s per stage (`+5` speed bonus if cleared in `<= 7s`).
  - **Hard (Sudden Death)**: 1 life (any mistake ends the game immediately), 10s per stage (`+5` speed bonus if cleared in `<= 5s`).
- **11 Categories** (loaded dynamically from `words/*.txt` with built-in fallback arrays)
  - Fruits, Vegetables, Vehicles, Colors, Aquatic, Animals, Countries, Sports, Birds, Space, and Instruments.
- **Strict Single-Word & Category Validation**
  - Accepts exactly **one alphabetic word** per stage (no spaces, digits, symbols, or duplicates).
  - Cross-checks all categories (e.g., entering `tomato` in **Fruits** flags it as belonging to **Vegetables**).
- **Typo Detection (Levenshtein Distance)**
  - Suggests close matches (e.g., *"Did you mean apple?"*) when you make a minor typo.
- **Hint Lifeline (`HINT`)**
  - Type `HINT` once during recall to reveal the first letter and word length (`-5` points).
- **Persistent Top 10 Leaderboard (`scores.txt`)**
  - Automatically saves and ranks high scores with player name, mode/category, stage, and score.
- **Progression, Ranks & Session Stats**
  - Streak milestone bonus (`+25` every 5 stages) with a progress bar (`[###--]`).
  - Rank titles: *Novice*, *Learner*, *Sharp Mind*, *Memory Pro*, *Memory Master*.
  - `STATS` menu showing games played, stages cleared, average stages/game, recall accuracy, and loaded word lists.
- **Wide Compatibility**
  - Pure ANSI C89 with standard headers only (`<ctype.h>`, `<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<time.h>`). No external libraries, no `<windows.h>`, no ANSI color escape issues — works on older MinGW GCC, modern GCC, Clang, Windows, Linux, and macOS.

## Project Structure

```text
Memory-Chain-Game/
├── memorygame.c         # Complete game source code (ANSI C89)
├── README.md            # Project documentation
├── .gitignore           # Ignores compiled binaries and local scores.txt
└── words/               # Editable single-word category dictionaries
    ├── animals.txt
    ├── aquatic.txt
    ├── birds.txt
    ├── colors.txt
    ├── countries.txt
    ├── fruits.txt
    ├── instruments.txt
    ├── planets.txt
    ├── sports.txt
    ├── vegetables.txt
    └── vehicles.txt
```

## How to Compile & Run

Run commands from inside the `Memory-Chain-Game` folder so the program automatically finds `words/*.txt` and saves `scores.txt` alongside the executable.

### Windows (PowerShell / CMD with MinGW GCC)
```powershell
gcc memorygame.c -o memorygame.exe
.\memorygame.exe
```

### Linux / macOS
```bash
gcc memorygame.c -o memorygame
./memorygame
```

## How to Play

1. Choose **START** (or type `1`) from the main menu.
2. Select a **difficulty level** (`Easy`, `Medium`, or `Hard`).
3. Select a **game mode** (`Classic`, `Reverse Recall`, `Random Start`, `Mixed Survival`, or `Two-Player`).
4. Select a **category** (e.g., `Fruits`) and enter your player name.
5. On each stage:
   - Recall all previous words in the required order (type `HINT` once if stuck).
   - Enter **one new valid word** from the active category.
   - Advance immediately to the next stage with `+10` points (+ speed/streak bonuses).

## Customizing Word Lists

You can add or remove words in any `words/*.txt` file without recompiling:
- Put **one word per line** (letters only, lowercase recommended).
- Lines starting with `#` and blank lines are ignored.
- Duplicates are automatically skipped on load.
- If a file is missing or empty, the built-in fallback list inside `memorygame.c` is used automatically.
