# Errors first

This course teaches the method through the errors people make with it, before the full rules. Each error is shown happening in code you can run, then fixed. The fixed version is checked too.

Read it before the guides, beside them, or after a result surprises you. Every number on every page is run by `tools/check_docs.py`, the wrong versions included: the checker confirms each wrong answer really comes out wrong.

## How each error is laid out

1. **The error**: one line, in the words people use when they make it.
2. **See it happen**: a short example and its exact output.
3. **Why it happens**: the habit behind it.
4. **The fix**: the rule that replaces the habit.
5. **See the fix**: the same example, done right.
6. **Spot it in your own work**: what to look for.
7. **Rigor**: one short box with the tier, the planted fault that guards it (if any), and the guide with the full rule.

The rigor box is kept short on purpose. The content comes first; the box tells you how strongly the page's claims stand and where to read further.

## How to use it, step by step

1. Do guide 00 (setup) first, so you can run the examples.
2. Read one chapter at a time. For each error, **predict before you read "See it happen"**: what will the wrong version print?
3. Run the checked lines yourself in Python (`from ratecalc import *`, then paste).
4. Change one number in each example and predict again.
5. When a lesson's checker fails on your own code, look up the error by its symptom in the table below.

## The errors

| # | Error | Chapter | Full rule |
|---|---|---|---|
| E01 | letting a variable run on its own | 1 setting up | guide 01 |
| E02 | a rate as a property of one thing | 1 | 03 |
| E03 | rates per different things added | 1 | 02 |
| E04 | the slots swapped | 1 | 02 |
| E05 | a still thing seeded with the shortcut | 1 | 02 |
| E06 | multiplying the rate slots | 2 the moves | 04 |
| E07 | a plain number given rate 1 | 2 | 05 |
| E08 | a strip dropped in a chain | 2 | 06 |
| E09 | a remembered formula instead of the moves | 2 | 09 |
| E10 | `rate` read off the values | 2 | 03 |
| E11 | the quotient's rate backwards | 2 | 09 |
| E12 | a refusal turned into a number | 2 | 03, 09 |
| E13 | a raw rate slot reported | 3 reading results | 07 |
| E14 | a reading believed at one cut | 3 | 07 |
| E15 | "the same" from one matching reading | 3 | 07 |
| E16 | a `when` carried forward as a constant | 3 | 11 |
| E17 | solving for t to find a meeting | 3 | 11 |
| E18 | "approaches its limit" | 4 non-fractions | 12 |
| E19 | floats treated as fractions | 4 | 18 |
| E20 | a square root to compare distances | 4 | 11 |
| E21 | a rule stopped early, last term reported | 4 | 13 |
| E22 | rounding as you go | 5 whole numbers | 15 |
| E23 | `if` where the carry needs `while` | 5 | 15 |
| E24 | a floor or truncation as the mouth | 5 | 15 |
| E25 | a shift read as division | 5 | 15 |
| E26 | a place assigned from its neighbours | 6 stepping | 16 |
| E27 | books that close while values go wrong | 6 | 16 |
| E28 | faces swept in place | 6 | 28 |
| E29 | floats expected to run back | 6 | 16 |
| E30 | an instruction that loses a bit | 6 | 16 |
| E31 | pushing by the difference of crowding | 7 models and code | 28 |
| E32 | lift related to the neighbour | 7 | 28 |
| E33 | a score fed back into the rule | 7 | 27 |
| E34 | a greedy answer called optimal | 7 | 19 |
| E35 | a hash match trusted as equality | 7 | 18 |
| E36 | a bool acting as a number | 7 | 18 |
| E37 | a live rate dropped when changing type | 7 | 18 |
| E38 | the cycle counter read as a clock | 7 | 18 |
| E39 | a check that cannot fail | 8 checking | 20 |
| E40 | an empty grid that "passes" | 8 | 20 |
| E41 | more runs in one setting as more evidence | 8 | 20 |
| E42 | scoring on the tuning set | 8 | 20 |
| E43 | editing the checker | 8 | 01 |
| E44 | "compiles" reported as "works" | 8 | 21 |
| E45 | patching a claim past its load | 8 | 20, 27 |
| E46 | a reading written as a thing | 8 | 01 |
| E47 | "it cannot be done" | 8 | 12 |

## Find an error by its symptom

| you see | look at |
|---|---|
| a rate that does not change when a value changes | E06 |
| a constant that seems to be moving | E05, E07 |
| a rate that depends on the seed | E13 |
| a number that flips sign when you rename something | E14 |
| infinity, NaN, a crash on division | E12 |
| 0.30000000000000004 | E19 |
| totals that leak, or totals exact while values go negative | E26, E27 |
| a result that is not mirror-symmetric when it should be | E24, E28 |
| a run that will not come home | E29, E30 |
| a plan that was right last month and wrong now | E16 |
| a checker that has never failed | E39, E40 |
