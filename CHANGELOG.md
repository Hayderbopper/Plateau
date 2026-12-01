# Changelog

## 0.2 (2026-11-30)

### Benchmark: 0.1 vs 0.2
7 test levels, 3 seeds each, 2 minutes, 4 threads, the GUI's default window line (Equal + Adaptive + Inverse). Wins-losses-ties count each level and seed (21 races); lower is better on the run's goal (moves or pushes first).

| Setting | vs 0.1 | vs 0.2 default |
|---|---|---|
| 0.2 default (both new options off) | 10-6-5 | - |
| Meta steps (`META=3 METAWT=250 METAWH=2 METASIDE=1`) | **15-3-3** | **13-4-4** |
| Chained windows, `CHAIN=3` (every step chained) | 10-7-4 | 9-8-4 |
| Chained windows, `CHAIN=3 CHAINP=20` (1 step in 5 chained) | **13-2-6** | **10-5-6** |

Average result per level (3 seeds):

| Level (goal) | 0.1 | 0.2 default | Meta | CHAIN=3 | CHAIN=3 CHAINP=20 |
|---|---|---|---|---|---|
| sq17 (moves) | 339.0 | 350.7 | **321.7** | 344.3 | 325.3 |
| 85687 (moves) | 502.7 | 522.7 | 500.7 | 522.0 | **462.7** |
| 85687 (pushes) | 114.0 | **112.0** | **112.0** | 116.0 | 114.0 |
| 13x13-I (pushes) | 94.0 | **93.3** | **93.3** | 94.0 | **93.3** |
| lvs (moves) | 243.7 | 243.0 | 242.3 | **239.7** | 242.3 |
| cb16 (pushes) | 66 (all) | 66 | 66 | 66 | 66 |
| v20 (moves) | 363.0 | **357.7** | 361.7 | 359.0 | 363.0 |

- The 0.2 engine with both options off runs the same search as 0.1 (the new code is skipped and draws no random numbers). Its 10-6-5 against 0.1 is run-to-run noise, which shows how large a difference has to be before it means something.
- Meta steps gave the clearest gain, mostly on the long sq17 and 85687 lines. An earlier 10-minute test on 85687 (moves) averaged 460 with meta steps vs 477 without and found 444/128.
- Chaining every step (`CHAIN=3`) was even with the default, as in the earlier 2-minute race (2-10-3 there). Mixing 20% chained steps did better, best on 85687 moves.
- Both options stay off by default; the samples are small.

### GUI
- **Optimize selected** and **Optimize ticked (N)** replace *Run this level*, so it is clear which solutions a run starts from. Optimize selected leaves your ticks as they are. Right-click: *Optimize selected (ticks stay as they are)* and *Tick only this one and optimize it* (was *Run from this solution only*).
- **Run levels**: *Run all levels* or *Run levels A to B*. Levels in the list are numbered.
- **Run times under a minute**: Settings takes minutes and seconds (`seconds=` in `plateau_gui.ini`; `minutes=` is still written for older versions).
- **Let's Logic submission**: send selected solutions, a level's best moves and pushes solutions, or the best of every level, with your API key (Open > Let's Logic API key). The key is stored DPAPI-encrypted in `plateau_gui.ini`, only on your PC. Answers are cached in `letslogic_sent.txt` next to the exe: a solution sent before, not better than one sent before, or not better than your Let's Logic records is not sent again, so there are no duplicate requests.
- **Settings > Experimental (off by default)**: *Meta steps* and *Chained windows* (checkpoints, share of chained steps, loose seeding). The status line shows them when on.
- **Fix:** opening a collection gave its first level the collection's ID (for example 624) instead of the level's own. Titles like "Level 12" no longer override a level's real `id:` line.

### Engine
- **Meta steps** (experimental, `META=`, off by default). A meta position is a set of boards that can all reach each other; a push that can't be undone is an exit to the next one. A meta step re-plans the line between two exits, across up to `METASPAN` [4] meta positions, with an A* in which every box may move, and splices in a cheaper route. `META=3`: only walkers stuck for `METASTUCK` [1500] steps, every `METAEVERY` [300] steps. `META=1`: one walker every `METAT` s; `META=2`: meta steps only. Tuning: `METAWT` (ms per search), `METAWH` (greedier search), `METASIDE` (allow equally good, different routes), `METAN`, `METAW`, `METAMAX`, `METACB` (stricter exit test). The log ends with a table of meta windows by span and length.
- **Chained windows** (experimental, `CHAIN=n`, off by default). A step cuts the line at n checkpoints in a row from a cursor that moves along the line; hook and ball runs from each checkpoint to a ball at the next and the cheapest splice is kept. `CHAIN=-1`: one chain over the whole line, continuing where it broke. `CHAINP` [100] = percent of steps that are chained, `CHAINLOOSE` [1] = seed each beam with the states that reached the previous ball, `CHAINSEEDS` [50], `CHAINX` [0]. The log reports chained steps, splices and checkpoints reached.
- `plateau --help` lists the new options.

### Code review before release
- Fixed: the meta table's "ms per try" was always 0 (the line that adds the time had ended up inside a comment).
- Removed unused code: an unused meta setting (`MP_UNDO`) and function, an unused variable in the meta step, a second copy of the board hash, two unused fields and a variable in the Let's Logic code, and the GUI's unused `windowDefault` (left over from 0.1).
- The meta-pass source had carried an older copy of the chain code without `CHAIN=-1`; there is now one copy (`chain.inc`). The chained search keeps its own beam/ball loop instead of sharing hook and ball's, so the default search is untouched.
- Engine and GUI build without warnings (`-Wall -Wextra`, apart from style warnings).

### Other
- README: logo banner, new run buttons, Let's Logic, experimental options. `source/BUILD.txt`: new files and libraries (`-lcrypt32 -lwinhttp`).

## Window line (2026-11-24)
- Settings > Window line: modes Equal (default), S-Curve, Range and Curve, with Adaptive and Inverse switches and a live preview graph of the odds per window size.
- **Equal + Adaptive** became the default. Odds ~ 1 / measured hit rate per window size, re-measured on the best line every 10 s for up to 3 s. Measuring is skipped if the best line hasn't changed. `WMODE=scurve` gives the previous default with identical output.
- Re-measure "after each improvement" option (`RECAL=0`), adjustable measure time (`RECALBUD`) and adapt speed (`WRATE`).
- Window-line calibration (`plateau_calibrate.exe`, `WL=<file>`) and recalibration during the run (`ARM=-12`) kept as command-line options.
- Race results (8 levels, 6-9 seeds):
  - Calibrated and recalibrating window lines tied or lost against the S-curve: 17-21-10, 16-15-14 and 28-30-14, and lost 1-5 on Let's Logic 1555.
  - At 5 minutes, Equal + Inverse was about even with the S-curve (11-15-10 over 4 seeds), and plain Equal was behind it (6-20-10).
  - In the owner's own 16-thread GUI tests from bad start lines, plain Equal did best, so it is the default.

## Step sizes, version 2 (2026-11-24)
- Default became the S-curve (`ARM=-3`): medium windows (20-60 pushes) while a walker improves; the longer it goes without improving, the likelier a big window (60 pushes up to the whole line).
- Over 9 seeds it scored 32-20-20 against medium. Earlier step sizes remain available (`ARM=1` medium, `0` short, `2` long, `3` whole line, and others).

## Cleaned-up source (2026-11-22)
- Same search and output as version 5.
- Removed:
  - the old optimizer (`FAST=0`)
  - the A* step search (`FWHB`)
  - bridged crossover (`XOB`)
  - unused experiments
- `plateau --help` added; unknown options are reported and ignored.

## Earlier versions
- **Version 5:** hook and ball keeps exact path costs (11-35% more steps per minute than version 4).
- **Version 4:** leaner memory (about 45 MB per run instead of about 560 MB), 13-21% faster.
- **Version 3:** hook and ball step search replaced the A* step search (11 wins, 6 losses, 7 ties on 8 levels).
- **Version 2:** crossover, exact replan slots, kick 50%, restart after 6000 steps, trade-off lines written to OUT.
