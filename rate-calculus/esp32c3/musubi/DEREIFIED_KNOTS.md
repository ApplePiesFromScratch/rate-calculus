# Knots, de-reified while building MUSUBI

This uses the method of `claude/VP_VNP_DEREIFIED.md` and lesson L11. For each claim:
- write it as it is usually said;
- write it again as a relation, naming every cut;
- ask what moves when each cut moves.

Each row was found while building, not before.

## The map

| Map | What it reifies | The relation | What you use |
|---|---|---|---|
| "The trefoil is knotted" | Knottedness as a property of a curve | (curve, ambient space, the moves allowed: no strand through another) | Change one cut and the answer changes. Allow passes, and the 4D scene unties the trefoil: its determinant jumps from 3 to 1 at the first pass. In R⁴ every knot unties. |
| "The unknot" and "a knot" | Two kinds of thing | Two kinds of proof. Unknotted is shown by a **witness path**: a 0-crossing view reached without a pass. Knotted is shown by an **obstruction**: an invariant that isn't the unknot's. | Each needs its own machine on the glass. The view search finds witnesses. The determinant and colouring give obstructions. Determinant 1 decides neither way: the fake trefoil and Goeritz both read 1. |
| "This diagram has 11 crossings" | Crossings as a property of the knot | (curve, view direction) | A crossing count from one view isn't the 3D curve's. The fake trefoil showed 3 from above while another direction showed 0. So the chip searches 289 directions. |
| "A hard unknot" | Hardness as a property of the diagram | (diagram, moves, a measure that may only go down) | The same wall stood in a monotone 3D energy flow. Goeritz stalls at 9 crossings, while the fake trefoil falls open in about 120 moves. Hardness moved with the method, not with the knot. |
| "The Gauss code is the knot" | A code as a picture | (code, a planar layout): the code fixes the knot only once some layout makes it planar | The layout is found by search: the faces must number n + 2. A layout can still be wrong in its geometry. Resampling cut a corner and turned Goeritz into a determinant-3 knot, which the exact check caught. |
| "Relaxation untangles" | A physical process as a decision procedure | (energy, moves, constraint, starting shape) | Every failure changed one cut: springs, repulsion law, contact, the plane pull, the start's lift, friction (sliding), kicks. No setting tried decided the hard unknots. |
| "Touching" | Meeting as one event | (two segments, the line they share or don't) | Disjoint collinear segments aren't touching. Reading them as touching blocked every invariant until it was fixed. |

## Tiers

| Claim on the glass | Tier |
|---|---|
| Trefoil and figure eight knotted | FORCED: the determinant is not 1 at any frame (mod two primes, agreeing) |
| Fake trefoil unknotted | FORCED on the cut "each move checked by exact orientation tests" |
| No strand ever passed in scenes 1–4 | FORCED by the per-move check, given the arithmetic. Checked against a plant that switches the rule off. |
| Goeritz undecided on this chip | Stated as such. The literature says it is the unknot. |

## The habit taken from it

When a method stalls on a famous hard case, ask whether the hardness is a property of the case or of a whole family of methods. Here, monotone simplification in two settings, diagrams and energies, hit the same wall. That is a fact about the family, not about this knot.
