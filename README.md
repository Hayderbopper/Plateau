<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/banner_dark.png">
    <img src="assets/banner_light.png" alt="Plateau: Sokoban solution optimizer" width="640">
  </picture>
</p>

# Plateau: a Sokoban solution optimizer

Give Plateau a Sokoban level and one or more solutions. It searches for shorter solutions, either **fewest moves** (then pushes) or **fewest pushes** (then moves). Every new best line and every new moves/pushes trade-off line is checked by exact replay and written to a file.

Windows, 64-bit. A GUI (`plateau_gui.exe`) and a command-line engine (`plateau.exe`).

## Quick start

**GUI**
1. Run `plateau_gui.exe`.
2. Open or paste a level with at least one solution (Open, or drag a file onto the window).
3. Pick *Moves* or *Pushes* in Settings, then start a run:
   - **Optimize selected** starts from the solutions highlighted in the list.
   - **Optimize ticked** starts from every solution with a tick.
   - **Run levels** runs all levels of a collection, or levels A to B, one after another.

   Found lines appear in the list as they arrive. They are also saved in `results\<level>\` (`best_moves.txt` / `best_pushes.txt`).
4. To send solutions to [Let's Logic](https://letslogic.com), enter your API key (from your Let's Logic member preferences) under Open > Let's Logic API key. Then right-click solutions > *Submit selected to Let's Logic*, or use Open > *Submit this level's best solutions*. The level needs its Let's Logic ID as its name. The key is stored only on your PC, encrypted for your Windows account.

**Batch file**: put the level and your solution lines in `input.txt`, double-click `plateau.bat`, then choose 1 (moves) or 2 (pushes).

**Command line**
```
plateau LEVELFILE [OPTION=value ...]
plateau --help        (lists every option and its default)
```

## How it works

- **Plateau walk.** Every thread walks on its own line.
  - Each step takes a stretch ("window") of the line, picks a few boxes pushed in it, removes their pushes there, and re-inserts them with *hook and ball*, a bidirectional layered search.
  - Some steps ban a square the boxes used (a "kick"), so the line really changes.
  - A new line is kept if it is at most `SLACK` worse than the walker's best, so the walk crosses flat stretches instead of stalling.
- **Crossover.** Joins pieces of good lines wherever two lines pass through the same position.
- **Exact replan.** Re-plans the complete histories of 1-3 nearby boxes across the whole line.
- **Metric switching.** Alternates between the target metric and a short detour on the other one.

## Window line (Settings > Window line)

How long the window of each step is. The graph under the selector shows the chance of each window size for the open level, live.

| Mode | Window sizes |
|---|---|
| **Equal** *(default)* | Odds ~ 1 / measured hit rate of each size, so every size contributes about equally many improvements. Measured on the best line during the run. Uniform from Bottom to Top until the first measurement. |
| S-Curve | Bottom-Top while the walk improves. The longer it goes without improving, the likelier a big window (Top up to the whole line). |
| Range | Uniform from Bottom to Top (default 20-60 pushes). |
| Curve | A bell around Centre with the given Width. |

- **Adaptive** (on by default for Equal):
  - Curve and Equal re-measure the hit rates every *Re-measure every* seconds, for up to *Measure time* seconds, or *after each improvement*. Measuring is skipped when the best line hasn't changed.
  - Range and S-Curve move their window sizes toward the sizes that improve the line (*Adapt speed*).
- **Inverse** (experimental): flips the odds. For Equal, the odds follow the hit rate itself.

Command line: `WMODE=equal|scurve|range|curve`, `WLO`, `WHI`, `WCENTER`, `WSIGMA`, `WADAPT`, `WINV`, `RECAL` (0 = after each improvement), `RECALBUD`, `WRATE`.

## Experimental options (Settings > Experimental, off by default)

- **Meta steps** (`META=3 METAWT=250 METAWH=2 METASIDE=1`). A walker that has gone `METASTUCK` steps without improving cuts its line at pushes that can't be undone ("exits" between meta positions) and re-plans the stretch across up to `METASPAN` of them with an A* in which every box may move. Helps most on long levels where the walk gets stuck.
- **Chained windows** (`CHAIN=n`, 1-16, or `-1` for one chain over the whole line). Instead of one window at a random place, a step cuts the line at n checkpoints in a row and runs hook and ball from each checkpoint to the next, keeping the cheapest splice. `CHAINP` = share of steps that are chained, `CHAINLOOSE=1` (default) also seeds each beam with the states that reached the previous checkpoint.

With both off, the engine runs the same search as 0.1. See the [changelog](CHANGELOG.md) for measured effects.

## Main options

| Option | Default | Meaning |
|---|---|---|
| `P` | 0 | 0 = fewest moves first, 1 = fewest pushes first |
| `TIME` | 600 | run time in seconds |
| `THREADS` | 4 | walker threads (use your core count) |
| `SEED` | 1 | random seed |
| `OUT` | plateau_best.txt | file new lines are appended to |
| `SOLS` | | extra file with solution lines |
| `SLACK` | 10 / 4 | how much worse a walker's line may get (moves / pushes runs) |

`plateau --help` lists all options.

## Output format

```
Solution: <moves> moves, <pushes> pushes (Plateau <how it was found>, verified by replay)
<the solution in lurd letters>
```

## Building

MSYS2 mingw64 g++. See `source/BUILD.txt`. Release builds use `-march=x86-64-v2`.

## License

MIT. See [LICENSE](LICENSE). Copyright (c) 2026 Hayden Chesnut.
