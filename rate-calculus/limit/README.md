# The limit bench

This folder holds seven of the framework's machines ported to exact whole-number JavaScript, a page that runs each one live until it gives, and the checks that keep the port honest.

| File | What it is |
|---|---|
| `engines.js` | The machines: flow box, pattern flux, three-shear turning, run-back membrane, precision on demand (BigInt), carry, and alphabet design in four versions. |
| `desk.py` | Runs the Python library (`ratecalc`) and writes its fingerprints to `desk.json`. |
| `test.js` | Checks the engines against `desk.json` (17 checks). Then it plants three faults, each of which must be caught, and checks that the evolved design versions give the same answers as the ones they replace. |
| `shell.html` | The page source. `engines.js` and `desk.json` are pasted into it to make `index.html`. |
| `index.html` | The page, self-contained. Open it in a browser. When it loads it reruns the 17 checks and shows how many matched. |

## Run it

```
python3 limit/desk.py
node limit/test.js
```

`tools/check_all.py` runs both. It reports SKIPPED, not a pass, when node is missing.

## Rules the port keeps

- **Whole numbers only.** JavaScript numbers are exact below 2^53. The flow box checks its largest product every latch and refuses with `RC_OVERFLOW` at the ceiling instead of rounding. The Python library has no ceiling, because its whole numbers grow as needed.
- **Same order, same mouth.** Every trade happens in the same order as `ratecalc/flow.py`, and the mouth rounds half to even, mirror-true.
- **Every check has a planted fault beside it:**

  | Check | Planted fault |
  |---|---|
  | Flow box books | Warmth is set instead of traded |
  | Design | Squeezing without testing |
  | Number ceiling | A heater at 10^12 |
  | Run back | Its float twin |
  | Turning | Rounding |
  | Carry | A float accumulator |

## What gave, and what was evolved

| Machine | What gave | Evolved method |
|---|---|---|
| Flow box | The size of a number, at heater 10^11 | Refusal at 2^53 |
| Pattern flux | Dues only grow; they would reach 2^53 after about 10^12 latches | Rebase: take the front off every due after each latch. The order is unchanged. |
| Alphabet design | Cost: 50.5 s for RINGS at 160 × 80 | v2 tests on distinct entries (same answer as v1). v3 refines in passes and indexes by letter. v4 merges in place (same answer as v3): 0.26 s for RINGS at 160 × 80, and 10.5 s at 480 × 240, with every cell reproduced. |

The books held in every run of every exact machine. Version 3 changes how refinement runs, so its alphabet differs from version 1's (183 letters against 173 for RINGS at 160 × 80). Both reproduce every cell.

## Not run

- The flow box against laboratory flows or a Navier–Stokes solver.
- Design version 1 above 160 × 80, version 2 above 240 × 120, and version 3 at 480 × 240.
- These engines on the ESP32 board.
