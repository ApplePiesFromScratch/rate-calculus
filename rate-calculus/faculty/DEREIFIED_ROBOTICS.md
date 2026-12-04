# Dereified: three fields, read through the frame

The method:
1. Take a working map from a field.
2. Name what it treats as a thing that is really a relation.
3. Write the relation in the book's alphabet: readings (value, rate), latches, rules.
4. Keep what that buys.

Each row has a tier:
- **FORCED:** follows from the relation, checked.
- **EMPIRICAL:** measured.
- **STIPULATED:** chosen.
- **UNPAID:** what the demo leaves out.

The fields are read from the three researchers' published interests: robot soccer, sensors and instrumentation for robotics; industrial robotics, automation and mechanisms; visible-light and ultrasound positioning, test and measurement. The demonstrations are mine, not theirs.

## Gourab Sen Gupta: dynamic collaborative environments → MODOSU

| | |
|---|---|
| **map** | A world simulated as state over time: positions and velocities, stepped by dt, in floating point. |
| **what it reifies** | "The trajectory" as a thing laid out along a time axis, which the computer approximates. Rounding is read as noise around a true path. |
| **relation** | Each body is a reading (value, rate), stepped one latch at a time. The push reads values only. So the latch is a bijection on whole numbers, its own undoing: turn the rates round and the same rule walks the past. |
| **what we use** | 1. **Reversal as an instrument.** A simulation that can run itself back audits itself. Any irreversibility that shows up is a fault, and the planted drag that reads the rate is caught exactly that way.<br>2. **Lockstep across machines.** Two boards with the same rule and inputs hold the same state bit for bit (AVR and RISC-V: same fingerprint at latch 3,000). Collaborating robots could share a world model by sending only their inputs. |
| **tiers** | FORCED: the exact run back; ball-on-ball momentum. EMPIRICAL: energy within about ±10 %. UNPAID: friction and pockets. Both throw information away, so a table that has them cannot run back. |

**The insight.** Float's failure to run back is often put down to the system itself. It is two plain facts:
- each touch magnifies a difference (measured: 29 more bits of float buy about 1,000 more latches);
- float's rounding is not its own undoing.

Whole numbers keep the magnification and lose nothing, so the magnification has nothing to work on.

## Claire Flemmer: parallel mechanisms in industrial robotics → SUGATA

| | |
|---|---|
| **map** | Forward kinematics as trigonometric equations in the platform angle θ: Newton's method from a guess, or a sextic in tan(θ/2) solved in floats. |
| **what it reifies** | "The angle" as an independent quantity. "The pose" as one answer. A singularity as a place where "the maths breaks". |
| **relation** | The turn is a heading pair (P : Q), whose unit (c, s)/d is exact. With the turn fixed, the place is a ratio of whole numbers, and leg 1 leaves a gap whose sign is the only question asked. A pose is a sign change. A singularity is two poses meeting. A cusp is three. |
| **what we use** | 1. **Every pose at once, certified:** each sign change has a pose on it.<br>2. **The rate slot** (the book's mix rule carried through 255-bit arithmetic) sees two poses closer together than a step.<br>3. **A non-singular change of assembly mode**, found and followed live, with the clearance printed. |
| **tiers** | FORCED: a sign change is a pose; counts are even. EMPIRICAL: walk resolution (2,498 of 2,500 settings agree with a walk 16× finer). Some places near a degenerate turn are drawn loose, and are checked and flagged. STIPULATED: the robot and the tour. |

**The insight.** Once the angle is gone, the forward problem stops being "solve for θ" and becomes "where does a whole number change sign". That question has exact answers and a parity check, and no starting guess to get wrong. The singularity is no longer where the method fails. It is a relation between two answers, and the screen shows it.

## Moi Tin Chew: indoor positioning → KIKU

| | |
|---|---|
| **map** | Position from noisy ranges: least squares or a Kalman filter. A point estimate and a covariance. |
| **what it reifies** | "The position" as a point the estimate approximates, and the noise as a distribution it is drawn from. |
| **relation** | A reading with its bound. The answer is the set of every place consistent with every reading so far: cut by each ping, shifted and widened by each move. |
| **what we use** | 1. **The 1,024-byte glass is the set.** The glass is the state, an idea from the Uno's earlier fluid builds.<br>2. **Exact squared-distance cuts**, walked as readings along each row.<br>3. **A dock** declared only when the whole set is inside it.<br>4. **The empty set**, which proves a bound was broken: the robot was moved. |
| **tiers** | FORCED: inside the bounds, the true place is in the set; empty means a bound broke. STIPULATED: E and the slip bound. UNPAID: echoes past the bound. One empties the set here; a real system would allow k bad readings out of n. |

**The insight.** A probabilistic filter gives an answer at every step. Noticing a kidnap takes an extra test of how unlikely the readings have become, with a threshold someone chooses. A set of places consistent with stated bounds can give *no* answer. That emptiness is a checkable fact. For test and measurement, this is a measurement whose failure is detected by the measurement itself.

## The pattern across all three

In each field, the gain came from refusing one reified quantity:
- the time axis, in MODOSU;
- the angle, in SUGATA;
- the point estimate, in KIKU.

Each was replaced by the relation the quantity stood for. In each case the replacement gave the chip something it can *check* every frame: the run back, the sign and its parity, the true place inside the set.

Each check has a planted fault beside it, and each fault was caught.
