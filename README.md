# PocketBook Verse Pro Color — Checkers

**Checkers** is an English / American draughts game for the **PocketBook Verse Pro Color (B300)**. Built with InkView / SDK 6. Other PocketBook models are untested — use at your own risk.

The on-device UI is in **English**.

Made by Mateusz Blumensztajn ([Sableworks](https://github.com/Sableworks)).

**Repository:** [github.com/Sableworks/pocketbook-verse-pro-checkers](https://github.com/Sableworks/pocketbook-verse-pro-checkers)

## Download

**[Download the latest release](https://github.com/Sableworks/pocketbook-verse-pro-checkers/releases/latest)** — ZIP with `checkers.app`, ready for your PocketBook. No build tools required.

(GitHub does not allow uploading bare `.app` files, so the binary ships inside a ZIP.)

## Features

- Full 8×8 English checkers: mandatory jumps, multi-jumps, kings (no flying kings)
- Four computer levels: **Easy**, **Medium**, **Hard**, **Expert** (Hard/Expert follow forced exchanges; Easy is clearly weaker)
- Play as Red or Black; two-player hotseat (the board flips so the side to move is at the bottom)
- Last-move highlight, must-jump prompt, and the final board on the result screen
- Score: captures, king captures, crowning, multi-jump bonus, win bonus; ×1–×4 by difficulty
- High scores per level, statistics, and a reset
- Undo restores the full position; hint is free until you play it
- **Learn**: 8 lessons, 7 puzzles, and Coach comments in games vs the computer
- After a game, **Review** steps through key moments
- Continue restores the move list, so Review still works after a saved game
- Touch **Back** on Difficulty, scores, statistics, and rules; starting a new game asks before replacing a save
- Hardware **◄ / ►** cycle pieces in play and step menus; **Home** exits

## Install on device

1. Download the ZIP from the [latest release](https://github.com/Sableworks/pocketbook-verse-pro-checkers/releases/latest) and unzip it to get `checkers.app`.
2. Connect the PocketBook via USB (PC Link / mass storage).
3. Copy `checkers.app` to `applications/` on device storage (`/mnt/ext1/applications/`).
4. **Disconnect USB** (with PC Link active, apps often cannot write saves).
5. Launch **Checkers** from the applications menu.

Saves and scores live in `/mnt/ext1/.checkers_save.ini` and `/mnt/ext1/.checkers_scores.ini`. A new game asks before replacing an unfinished save.

## Rules (short)

You may play **Red** (moves first) or **Black**. Your side sits at the bottom. Men move diagonally forward. Kings move one square in any diagonal. If a jump exists you must take one — tap each landing to choose the path. A man that reaches the last rank becomes a king and **stops**.

A game is a draw after 40 quiet moves each, if the same position appears three times, or in a short all-king ending with no progress.

| Action | Points (before difficulty) |
| --- | --- |
| Capture a man | 30 |
| Extra for a king | +30 |
| Multi-jump extra | +15 per extra hop |
| Crowning | 50 |
| Win | 300 + leftover pieces |
| Draw | 80 |
| Hint / Undo | −20 (only if you play the hint) / −10 |

Multipliers: Easy ×1, Medium ×2, Hard ×3, Expert ×4.

## Build from source (optional)

Only needed if you want to modify or rebuild the app. End users should use the [prebuilt release](https://github.com/Sableworks/pocketbook-verse-pro-checkers/releases/latest).

The Docker image includes the PocketBook ARM toolchain for **Verse Pro Color (B300)**. On Apple Silicon, force `linux/amd64`.

```bash
# One-time — build the image
docker build --platform linux/amd64 -t pb-checkers-builder .

# Compile
docker run --rm --platform linux/amd64 -v "$(pwd):/project" pb-checkers-builder \
  -c 'mkdir -p build && cd build && cmake -DCMAKE_TOOLCHAIN_FILE=/SDK/share/cmake/arm_conf.cmake .. && cmake --build .'
```

Output: `build/checkers.app`.

If you already have the RSVP builder image (`pb-rsvp-builder`), you can reuse it with the same `cmake` command — this project does not need libzip or libxml2.

Optional: PocketBook Verse (B288) instead of Verse Pro Color:

```bash
docker build --platform linux/amd64 --build-arg PB_DEVICE=verse -t pb-checkers-builder-verse .
```

## Host tests (optional)

Engine tests, no InkView SDK:

```bash
cc -O2 -Wall -o tests/host_smoke board.c ai.c game.c learn.c tests/host_smoke.c && ./tests/host_smoke
```

## Credits

Made by Mateusz Blumensztajn ([Sableworks](https://github.com/Sableworks)).
