# YADO (宿, a place to stay): design, and what building it taught

YADO is an operating system for a pocket deck: an ESP32-S3 N16R8 and a 2.8" parallel touch shield. Its language is **KOTO** (言, word). A Linux user should find their way at once: `ls`, `cd`, `cat`, `|`, `>`, `&`, `ps`, `kill`, `/bin`, `/home`. Underneath, every Linux habit was checked for the reading it takes for a property. The relation underneath was then built instead.

## 1. The map: what each Linux habit reifies, and what YADO holds instead

| Linux habit | what it takes for a property | the relation underneath | YADO's holding | its books (checked every latch) |
|---|---|---|---|---|
| a process has a **priority**, a nice value and a time slice | a share of the machine, stipulated and fixed whatever the program does | the program's own loaded history against the field it draws from (USEFUL_PATTERN; OS4 I1) | **places in the flux**. The least due mark runs; a step pushes the mark by weight × (C + L + drag); giving back vents; past THETA a place reconfigures. No priorities anywhere | field + Σ L = G0 |
| a step of CPU is a **unit** | that every instruction costs the same | what the step did (OS4 E5: LINE weighed 61 beats, JMP 2) | each VM op has a **weight**, counted in beats | beats spent = Σ weights |
| `malloc` returns **NULL**; the OOM killer picks a victim | "no" as the only answer, then a kill chosen by a score | demand against what can be cleared, with a count of when (WHENHEAP, OS3) | **handles, not addresses**. Objects move during compaction and no pointer dangles. A request that can't fit **waits** and says WHEN. If nothing can ever free room, it is refused **THETA**, by name, to the asker | used + free = arena; live bytes counted after each collection |
| **errno**, exit codes, NULL, NaN | a refusal stored as a number that can later be read as one (FRACTIONS rule 8) | a question with nothing to land on | **refusals are values**: `theta`, `wide`, `no quotient`, `no such`, `when n`. They print in amber and never become a number | — |
| a file is **bytes in blocks**, fixed in place, repaired by fsck after a crash | that a write happens all at once | a write is a transfer: old version → new version, through a commit | a **log**: every change is appended with a sum and a sequence number, and a record counts only once its commit mark is written. A cut power leaves the file as it was before or as it was after, never between. Old versions stay until compaction, so `undo` works | live + dead + free = flash; every file's size = Σ its pieces |
| **everything is a file** | the file as the one noun | a path names a relation you can read or write | files are files. `/dev` and `/proc` answer from the kernel's own readings (`ps`, `free`, `df`, `books`), named as readings | — |
| a **pipe** is a buffer that blocks | that blocking is fine | a transfer channel: what the writer gave = what the reader took + what is held | pipes with books, held amount shown in `ps` | written = read + held |
| **time**: the clock, `sleep 1.5`, cron | time as a variable things run on | a count of latches; a clock read only as its change | `latches` counts; `wait n` counts ticks of the board's tick. No wall clock exists until one is set (later, by network) | — |
| **numbers**: shell integers, float in `awk` and `bc` | float as approximate fractions (presumption 18) | exact fractions, readings (value; rate), the book's moves | KOTO numbers are **exact fractions** with 64-bit tops. A top that doesn't fit is refused `wide`. `1.25` means 5/4. Readings `(v; r)` are native: `*` is mix, `/` is derived | — |
| a **shared library**, an imported package | that an import is a neutral part | every import is a dependency whose failures become yours (BEDROCK_AUDIT) | **no imports in the system**. Programs are KOTO source; a library is a KOTO file. The chip-level imports are named and fenced (§3) | — |
| **kernel panic**, segfault | that a program can write anywhere | the VM's reach is its own handles and stack | KOTO programs **cannot address memory**. A wrong handle is caught by its generation number and refused by name | every handle's generation matches |
| a **terminal** with ANSI escapes, a tty | — (kept: it works) | bytes in, cells out | kept: the screen is a 53 × 23 cell terminal, mirrored to the USB serial port as ANSI, so a laptop can be the keyboard | cells drawn = cells changed |

Each holding above is a choice, not a discovery, and what it buys is in its row. Several are already measured in OS 3 and OS 4: the flux, WHENHEAP, self-mending files, books every latch.

## 2. Layers as built, each with its own check

| file | what it holds | its check (tools/) | its planted fault |
|---|---|---|---|
| `y_num.h` | exact fractions and readings; refusals by name (`RF_*`) | `koto_arith.py`: thousands of random expressions against Python's `Fraction`, written from the manual | `YADO_NUM_PLANT`: a product wraps silently |
| `y_heap.h` | objects behind generation-checked handles; mark, slide, books; lists that refuse whole | `core_test.cpp`: 20000 allocations, collections throughout; `koto_conf.py`: a list too big to hold | `YADO_ROOT_PLANT`: C roots not marked; `YADO_LIST_PLANT`: a failed push ignored |
| `y_fs.h` | the log filesystem: records, commits, undo, compaction | `fs_test.cpp`: a model map, remounts, a power cut after every byte | `PLANT_FS_EARLY_COMMIT`: the commit word written first |
| `koto.h`, `y_vm.h` | KOTO: compiler to bytecode, VM, about 60 builtins | `koto_conf.py`: 34 cases whose output was written from `/man/koto` | (the arithmetic and list plants reach it) |
| `y_kern.h` | places in the flux, streams and pipes, the tty's pace | `sched_test.py`: two hogs beside the shell | `YADO_FLUX_PLANT`: a hog is never reconfigured |
| `y_tty.h`, `y_shell.h`, `y_edit.h` | the terminal grid, the line editor, the shell, the editor | `serial_test.py`: what a serial terminal shows | `YADO_ECHO_PLANT`: a line sent twice |
| `y_paint.h` | every pixel of the glass from what the system holds: cells, cursor, keyboard, setup cards | the desk's `--pic` and the pretend panel | — |
| `y_screen.h` | HAMON's 8-bit bus driver (six controllers, sixteen views), changed-cell windows, touch, `/etc/screen` | `bus_test.cpp`: the board's own code on a pretend panel | `BUS_PLANT`, `YADO_DIRTY_PLANT`, `YADO_TTY_PLANT` |
| `yado.ino` | the board's side of the fence | `bus_test.cpp` runs its `setup()` and `loop()`; arduino-cli compiles it | — |
| `rootfs/` | `/bin` in KOTO, `/lib`, `/etc/start`, `/home/examples`, `/man` | the cases above use them | — |

`tools/check_yado.sh` runs all of it in order, plants included, and compiles for the board.

## 3. The imports, named and fenced (as built)

| import | what it touches | the fence |
|---|---|---|
| GPIO register writes (`REG_WRITE`, `REG_READ`), `pinMode`, `delayMicroseconds` | the screen's 8-bit bus | the driver is ours (HAMON); the pretend panel decodes every wiggle |
| `analogRead` | three pins, touch only | read only inside the touch layer, averaged, against an open level measured at boot |
| USB CDC `Serial` | the console | never blocks: TX timeout 0; output goes through a 4 KB ring drained as far as the port has room. A writer the terminal can't keep up with waits (`B_TTY_W`), as on a tty |
| `esp_partition_read / write / erase_range` | one data partition (FAT or SPIFFS subtype), used raw | the filesystem is the only caller; every record carries its own sum; a sector that isn't YADO's is erased before use |
| `ps_malloc` | 8 MB PSRAM | called once at boot: the heap (1 MB), its object tables (32768 objects, about 700 KB), the program units, five 64 KB scratch buffers. Never again |
| `millis` | reports; how long BOOT or a finger is held; screen-setup waits | never enters a result; `wait n` counts latches, not milliseconds |
| `rgbLedWrite` | the light | green when the books shut, amber when not |
| libc `snprintf`, `sscanf`, `memcpy`, `memmove`, `memset`, `strlen`, `strcmp`, `strncpy`, `strchr` | text formatting and copying | integers and text only; `%f` is never used. (The pre-code plan said "no printf in the kernel": `snprintf` is used. This row corrects it.) |
| Arduino `setup`/`loop` | the boot | `loop` returns every turn (sixteen latches when busy, one and a 2 ms rest when idle), so the core's own housekeeping runs |

Nothing else: no `malloc` after boot, no `String`, no float anywhere, no SD or FAT library, no Wi-Fi.

## 4. Later phases (not in this build)

- Wi-Fi as one fenced device with its own books.
- The SD card slot on the shield, with our own FAT reader and writer.
- Graphics calls for KOTO.
- A physical keyboard driver.

## 5. Bottlenecks met while building, read as failure mechanics

Each was first taken for "the way things are". Each turned out to be a reification, a conflation, or a missing letter in the alphabet.

| what failed | the failure mechanics | theta (where it tips) | what was built |
|---|---|---|---|
| The first S3 compile: dozens of errors in `y_num.h` | **two vocabularies mixed in one namespace.** libc's `<unistd.h>` owns `R_OK` (an access mode); Arduino owns `Stream` (a class). Our names collided with theirs: a single imported header redefined our alphabet | the first `#include <Arduino.h>` | every refusal is `RF_*`; the stream type is `YStream`. The board compile is now a step in `check_yado.sh`, so a new collision shows at once |
| RAM at 90 % (32 KB left for the stack) | **each operation owned its own 64 KB scratch** as a static array: four of them, plus the editor's buffer, all in the 320 KB of internal RAM | about 300 KB of statics | the five buffers are given at boot from PSRAM (`BIG_MEM`), one owner each. Two are kept apart on purpose: `fs_undo` hands its buffer to `fs_put`, and `fs_put` may compact; a shared buffer would be overwritten while still the source. That brought it to 78 %; moving the object tables to PSRAM (below) brought it to 58 % |
| The editor would cut files over 24 KB on save | **the buffer's size was taken for the file's size** | any file over 24 KB opened and saved | the editor's buffer is `FS_MAXFILE + 2`: every file fits |
| A long line was cut at 200 letters and run | **the line taken as "what fits"**: a pasted `rm -r /home/x/...` could run as `rm -r /home` | 201 letters | 512 letters; past that the whole line is refused, by name, and nothing runs |
| Serial output dropped under a long `for` | **the producer's pace was not coupled to the consumer's.** The cut was per latch, but one latch can print 6 KB | output faster than USB takes it | the tty is a stream with room: `emit_text` takes only what `tty_room()` allows and the place waits (`B_TTY_W`) until there is room again. With no terminal open, nothing waits |
| Each typed line reached the serial terminal twice; a program's prompt was erased | **the desk twin skipped the real path**: it put whole lines into the editor, while fingers and serial send keys. So the desk never saw the per-key echo | the first desk run that typed key by key | the serial side keeps a shadow of the line and sends only the difference (typing at the end sends one letter); the desk now types key by key and models a terminal line |
| `redirect > /tmp/x` silently did nothing | **a missing folder was taken as "nothing to say"** | any redirect into a folder that isn't there | refused before the command runs (as a shell does); a failed commit at close is reported in amber |
| `wc -l` on a 2000-line file said 1595 | **a list cut short without a word.** `lines()` pushed into a list until the object table (3000) was full, ignored the refusal, and returned what it had | any text of more lines than free objects | every list builder uses `l_add`: a failed element or push turns the whole list into the refusal `full`. The object tables moved to PSRAM (32768 objects), which also took internal RAM from 78 % to 58 % |
| `len(words(huge))` said `not that kind` | **a refusal renamed by the next step**: `len` couldn't tell "a refusal came in" from "the wrong kind came in" | any builtin given a refusal | `bi_run`: a refusal given to a builtin comes back as itself. Only `echo`, `print`, `str`, `ok`, `kind`, `push` and `exit` look at refusals |
| `seq 1 3000 | head -2` never came back | **a pipe counted its writers but not its readers.** With the reader gone, the writer waited for room forever | the pipe's 512 bytes filling after the reader ended | pipes count readers; when the last one goes the pipe is closed and the writer ends quietly, as on a broken pipe. Writer and reader counts now drop in `place_end`, so a `kill` counts too |
| `area 3 4` refused `not that kind` | **command words are text, functions do arithmetic**: two alphabets meeting with no mixing rule | the manual's own example | a function called as a command takes number words as numbers (`word_val`). Builtins keep text (`echo 0.50` prints `0.50`) |

Self events (my own slips, recorded so they are not repeated): a patch sliced to the first `#endif` and kept half a function (`y_screen.h`, the calibration block); a replacement put code after a `//` on the same line, twice (`y_edit.h`, then the `YStream` struct in `y_kern.h`; since the second time every code patch goes through a helper that refuses a `//` that would swallow the rest of a line); two test bugs (a random value drawn twice in `koto_arith.py`; the serial test typed before the reader was idle). Since then every generated header is checked for balanced `#if`/`#endif`.

## 6. Tiers

- **FORCED** (follows from the construction): the books identities (field + Σ L = G0; heap top = Σ live; file sizes = Σ pieces), since each step moves an amount from one side to the other.
- **EMPIRICAL, desk**: every check in §2, with its plant caught. The pretend panel decodes the board's own bus code for six controllers and the views tried.
- **NOT RUN**: the real board. Bus timing, touch on this batch of shields, PSRAM speed, how many latches a second the board does, how long a full redraw takes. Board reports outrank every desk result.

## 7. REN (連): many boards as one YADO

Every board runs the same YADO. The S3 with the screen is the home. The others (a classic ESP32, an ESP32-D, a C3, another S3, a hundred of them) join it over ESP-NOW or a wire. `y_ren.h` is the whole of it on every board; `y_radio.h` is the board's side of the fence.

### 7.1 What the research holds, de-reified

| what was published | what it reifies | the relation underneath | what REN does with it |
|---|---|---|---|
| The Platonic Representation Hypothesis (Huh, Cheung, Wang, Isola, ICML 2024): models converge on a shared representation of reality | a form held somewhere, which models approach | each model's readings of the same inputs, compared with each other | there is no form to hold: REN compares boards only by what each does with the same kind of job |
| The Aristotelian revision (Gröger, Wen, Brbić, ICML 2026): after a null calibration, global agreement mostly goes; what stays is *who is near whom* (local neighbourhoods) | a global shared space | local relations, which survive a calibration that global ones do not | each board keeps at most 16 neighbours and its readings of them. No board holds a map of the swarm; the home's `nodes` table is a report, never used for routing |
| The same paper: similarity scores grow with width and depth even between unrelated models, so a score needs its null | the score as a property of the pair | a score against a calibrated null | every REN check has its null: a planted fault that must fail it, and the link threshold's removal run as an ablation (§7.4) |
| Anchors (Li and Walsh, *Nat. Mach. Intell.* 2026; the Vision Wormhole, arXiv 2602.15382): models put into one space by their answers to shared anchors; hub and spoke, one map per model, not one per pair | a "shared space" | the same probes, read by each | boards are compared by their record on each kind of job (their thresholds), never by MHz or chip name. One hub (the home) and one adapter per board (`y_radio.h`) |
| Latent communication (LatentMAS, ICML 2026; Interlat, ACL 2026): agents pass internal state instead of text, faster and often better | "thoughts" passed between minds | work already done, passed so the receiver does not redo it | files go to a board once and are kept by their print; after that a job only names them (`spared` in the books). Values cross as exact tops and bottoms, never printed and parsed |
| The causal audit (Cheng, Das, Ramnath, arXiv 2608.04893): relayed state pays only when the receiver lacks what the sender holds **and** the channel really carries it; checked with deranged, zeroed and random relays | the channel's gain as given | a gain that must survive its controls | each job's output carries a print checked at both ends; the swarm desk changes bytes in flight and requires every answer to stay exact; jobs go out only for what a board lacks (compute) |

The strongest form of convergence needs no form at all. Two different chips running the same rule with exact arithmetic do not *approach* the same answer: they give the same bytes. `exact_check.sh` runs the same KOTO lines on a C3 (RISC-V, in QEMU) and on the desk (x86): print 0357ad11, 1194 bytes, on both. Its planted fault makes one line depend on whether `char` is signed (x86 yes, RISC-V no), and the prints part.

### 7.2 From the two lace.ino files

- **LACE** (the network). A path is a reading laid by use, forgotten by a carry that visits one site at a time (an odd stride, so every one each lap), and cut. Below theta a path reads as a wall. In REN:
  - each frame heard lays on its link;
  - one neighbour in 16 is forgotten every other latch (stride 5);
  - a failed send halves the link;
  - the books are kept: held = laid − forgot − cut, every latch.
- **HIGH NOON** (the `lace.ino` upload: the shooter).
  - One flood field (`DIST`) is descended by every walker. In REN, one cost-to-home field, refreshed by beacons; every frame for the home goes downhill.
  - "The window the panel holds: not said again." In REN, a file a board holds is not sent again.
  - Robots' sight checks are staggered by id. In REN, beacons and reports are staggered by board number.
  - The glass print. In REN, the job print.
  - Pictures grown from rules rather than shipped. In REN, a job is recomputed exactly wherever it lands.

### 7.3 Built the way social insects share work

The home calls a job out. A board takes it when the call it hears is over its own threshold for that kind of job (kind = the command's name, in 8 buckets). The rules:

- **The call.** It starts at 24000 and grows by 6000 every 20 latches. It is heard 1000 softer per hop, and each call carries one hop further than the last.
- **A board's threshold.** It starts at 20000. Each answer it holds adds 30000. The home adds 30000 of its own: it also serves the screen.
- **Learning.** A job done well takes 1/8 off that kind's threshold; a lost one adds a quarter of the way to 60000. Both drift back by a carry.
- **Alone.** If the home hears no one, its call starts at full strength.
- **The grant.** The first answer to reach the home gets the job. Frames back to that board follow the trail its own frames laid. A board granted a job it no longer has room for declines, and the job is called again under a new name. A board that goes quiet before the job started also has its job called again. One that goes quiet after the job started ends it as `lost N`.

This is the fixed-threshold model of division of labour, plus trails laid by use and descent of a shared gradient. Its prior art is the response-threshold models of insect societies, ant trail-laying, and gradient routing in sensor networks. REN adds:

- exact books on every reading;
- a print on every job;
- refusals by name;
- jobs that carry the home's filesystem with them.

### 7.4 Bottlenecks met while building REN, read as failure mechanics

| what failed | the mechanics | what was built |
|---|---|---|
| The home could not take its own share: all its job ways were held by calls | a resource conflated with its use | the home keeps room for its own share |
| `xargs -P 16` ran 8 at a time | a stream per proxy, with 24 streams | the home has 48 streams; spread refuses `full` by name |
| Far boards never answered | one "answer at a time" rule, so an unanswered call blocked a board | an answer is a pending job, rationed by room, and forgotten after about a round trip |
| Far boards heard only the quietest call | calls deduplicated by job, so a louder call was dropped as already seen | calls are numbered; a newer call travels on |
| A far board's grant was lost | the board had forgotten its answer before its grant arrived | a late grant is taken if there is room |
| Near boards took two jobs while far ones idled | a held job cost less than a few hops | a held answer costs 30000; a hop costs 1000 |
| The job books stopped shutting | a recall counted a job as offered twice | a recall moves a job from taken back to waiting |
| Boards refused jobs as `full` | the units a job needs were not checked before answering | a board answers only with room for a job |
| `on 9` waited forever | a board's number taken on trust | only boards heard lately; a named call that is never answered ends as `lost` |
| 100 boards slower than 25 | every call flooded every board | a call's reach grows with its loudness |
| The classic ESP32's static memory overflowed by 3 KB; the C3's heap was in pieces | fixed tables sized for the S3 | a board profile, and largest blocks allocated first |
| The C3 in QEMU faulted on a null sector | **a bug in the base filesystem**: the blank check read 64 bytes past each sector's end. On the S3 that read the next sector (or past the partition) unnoticed | fixed; found only because the same code ran on another chip |
| A four-stage pipeline on a small board gave nothing | a spawn refusal other than `no such` was never said | every spawn refusal is said by name |
| The link threshold, removed, changed no check | not a fault: the link cost already folds the reading in | kept as a floor for the neighbour table; reported as an ablation, not a plant |

### 7.5 Speed on the swarm desk (STIPULATED air, EMPIRICAL counts)

> **Superseded (§8.1).** These numbers were measured on a desk air that gave every board a channel of its own. On one shared air, last round's REN did not show them (§8.7).

The air model is in `swarm.cpp`:
- range 30, sure within 20;
- 1500 bytes a round sent and 6000 heard per board;
- 4 latches a round on an S3 or ESP32 and 3 on a C3.

The job is prime counts below 1500..3075, by trial division (`examples/primes.k`). Rounds until the last answer:

| boards | 16 jobs (`xargs -P 16`) | 64 jobs (`xargs -P 32`) |
|---|---|---|
| 1 | 707 | 2678 |
| 4 (S3, 2 × ESP32, C3) | 276 | 919 |
| 25 (5 × 5 grid) | 156 | 355 |
| 100 (10 × 10 grid) | 178 | 344 |

The gain stops where the work runs out: 16 jobs cannot use 100 boards, and the calls then cost air.

### 7.6 Tiers

- **FORCED** (each change moves an amount from one side to the other):
  - link held = laid − forgot − cut;
  - jobs offered = taken + waiting;
  - the flux and file books as before.
- **EMPIRICAL, desk:**
  - `ren_check.py`: answers exact under 10 % loss and 6 % corruption; a board off gives `lost N`; routes heal; a wire works;
  - the speeds above;
  - three planted faults caught (sums unchecked, prints unchecked, no trails).
- **EMPIRICAL, emulator:** C3 (QEMU) and desk give the same print on one workload; its planted fault was caught.
- **STIPULATED:** every number in `RenRules`; the air model; latches per round per chip.
- **NOT RUN:**
  - real radios and real boards;
  - ESP-NOW at 26 Mbps on near links;
  - the memory left on a classic ESP32 once Wi-Fi is up;
  - the wire at 2 Mbaud.

Board reports outrank all of the above.

## 8. REN under its own rigor (round 8)

This round went back through REN with the protocols: every claim needs its null, and every bottleneck is read as failure mechanics. Whatever slipped through was then rebuilt the way a colony would under its constraints, and the rules were evolved, with random search as the null.

### 8.1 What slipped through

| claim or habit | what it reified | the relation | what was done |
|---|---|---|---|
| 100 boards in 178 rounds | a channel per board (the desk gave every board 1500 bytes a round of its own) | one channel, shared by every board in range; a board listens before it talks; hidden boards overlap at a listener | `swarm.cpp` now models the air as a timeline at each board. On it, last round's REN took 202 to 726 rounds for 100 boards, depending on the air |
| the speeds | one seed, no null | a speed against last round's REN, ablations, and three seeds, on the same air | `ren_measure.py`; §8.7 |
| "a print of every byte, checked at both ends" | the print as proof of the answer | the print proves the air carried the bytes. A board that computes wrong signs its wrong bytes | with board 3 changing one digit (`REN_PLANT_FLIP=3`), 4 of 16 answers were wrong and passed every check on the boards. The fix is copies on two chips (§8.5) |
| `lost N` for every job whose board went | a lost job as gone | a job that changed nothing can run again, and exact numbers make the second run give the same bytes | jobs are called again; their output is resumed by print (§8.4) |
| the numbers in `RenRules` | constants as good or bad in themselves | rules work only in relation to the air they meet | evolved, with nulls; two rule sets, the home picks (§8.6) |

Two slips were my own, in the desk, and were found because their results made no sense:
- **The private model's cap stayed in.** It was still applied inside the shared model and never reset, so after 6000 bytes every frame "collided".
- **Frames longer than a round were never sent.** On thin air a 1400-byte frame was always deferred.

Both are fixed. The timeline lets a frame run on into the next round.

### 8.2 Where the air went

On the shared air at 2000 byte-times a round, every board in range shares one channel. Last round's REN spent its air on telling everyone everything:

| boards | calls | beacons | reports | answers | job data and acks |
|---|---|---|---|---|---|
| 4 | 80 % | 11 % | 0 % | 0 % | 6 % |
| 25 | 28 % | 32 % | 6 % | 6 % | 25 % |
| 100 | 19 % | 44 % | 18 % | 10 % | 6 % |

The presumed constraint was that coordination means broadcasting. Each waiting job shouted, every board beaconed on a clock, and every board reported on a clock. A colony under the same limits does none of that.

### 8.3 Rebuilt the way a colony would

- **The need is a field.** The home's loudest waiting call and the kinds waiting ride the beacons, one hop softer each hop, the same way the cost field does. No call floods the air for an open job. Only a job for a named board is still called.
- **Idle boards ask.** A board with room whose heard need is over its threshold for a kind sends one ask uphill. The home grants the oldest job of a kind the board will take.
- **An ask that finds nothing raises the threshold.** This is the response-threshold model's other half, learning by not doing. The ablation showed no consistent effect, so it is now a rule (`ask_raise`, 0 = off) for the evolution to set.
- **Quiet when all agree** (Trickle, RFC 6206).
  - A board's beacon interval doubles, up to `beacon_max`, while what it hears agrees with what it would say. It skips its beacon when `quiet_k` agreeing ones were heard.
  - Any disagreement resets the interval: a neighbour with no way home, one far above it, one with less need than it should have, one on other rules.
  - With the reset taken away (`REN_PLANT_DEAF`), healing failed in 5 of 9 runs. With it, it failed in none.
- **Reports on change.** A board reports when its jobs, its thresholds or its way home change. It also reports three times when new: a late board's first report was lost, and the next was 2048 latches away.
- **Trails by board, not by job.** Every frame going up lays the way back to its sender. Any job can then reach any board, which is what made asks possible.

### 8.4 Called again, output resumed by print

- **What the home knows.** It serves every file call a job makes, so it knows whether the job wrote.
- **A lost job that wrote nothing is called again**, up to `recalls` times, under a new name.
- **Output is not shown twice.** The home counts the bytes of output it has shown. The new run's first bytes are checked against the print of what was shown, not shown again; a difference is refused as `disagree`.
- **A job that wrote still ends as `lost N`.** Its write is never done twice.
- **Checks:**
  - board 3 off mid-job: 16 of 16 exact;
  - a job that had appended: `lost 3`, and one line in the log;
  - a job with half its output shown, called again: 18 lines, each once.
- **Plants:** `RECALL_ANY` (called again after a write) and `NOPREFIX` (output shown from the start again) are caught.

### 8.5 Two chips, one answer

- **The idea.** People presume redundancy needs identical hardware. With exact numbers, an Xtensa and a RISC-V board must give the same bytes, so a difference is a fault and names the boards.
- **How it runs.** `twice cmd` (or `xargs -2`) offers two copies. They never go to one board, and go to boards of different chips when one comes within `twice_wait` latches.
- **What is compared.** The first copy's output is shown; the second is counted. Every byte of output and the result must agree.
- **Writes.** A write in a job run twice is refused by name (`once`), because it would happen twice.

| boards | mode | exact | wrong | disagree | rounds |
|---|---|---|---|---|---|
| board 3 computes wrong | once | 12 | **4** | 0 | 275 |
| board 3 computes wrong | twice | 8 | 0 | 8 (each names board 3) | 492 |
| board 3 computes wrong | twice, both copies on one board (plant `TWICE_SAME`) | 12 | **4** | 0 | 479 |
| all good | twice | 16 | 0 | 0 | 492 |

The price is about 1.8 times the rounds.

### 8.6 The rules, evolved, with nulls

`tools/ren_evolve.py` works like this:
- A genome is 20 of the rules, as whole numbers.
- Fitness is the median rounds over the training scenarios.
- A genome with any run that is not exact dies.
- The null is random search with the same number of genomes.
- Both are then judged on scenarios and seeds neither search saw.

| run | training | held out: default | evolved | random best |
|---|---|---|---|---|
| a fixed world (5 scenarios, 2 seeds), 92 genomes | 273 → 220.5 (random: 250.5) | 276 | 263 | 285.5 |
| a changing world (new scenarios and seeds each generation), 168 genomes | pool: 251 (random: 244) | 276 | 269.5 | 281 |

The changing world's evolved rules, scenario by scenario, held out:
- **Better:** 49 scattered boards, a layout never in training: 388 → 327. A 5 × 5 grid on the thinnest air: 431 → 326. 64 jobs on thin air: 1555 → 992.
- **Worse:** 100 boards on rich air: 220 → 267.

What it shows:
- **A fixed world overfits.** The fixed world's best lost on the scattered layout: 447 against 388.
- **Random search is as good as evolution** at this budget.
- **No rule set gave a wrong answer.** That held across more than 600 genomes of 10 runs each. One random genome stalled, leaving answers missing.
- **Exactness does not depend on the rules. Speed does, and it depends on the air.**

So the best constants are not a property of the rules. They are a relation between the rules and the air. The answer taken from nature is plasticity:
- REN carries two rule sets, the first guess and the changing world's evolved set ("thin").
- The home picks with `ren thin` or `ren first`.
- The choice rides the beacons, and a neighbour on other rules counts as disagreement until it follows. On a 5 × 5 grid every board followed within 300 rounds.
- Which set is better on real boards is for the boards to say.

### 8.7 Results (EMPIRICAL on the desk; the air STIPULATED)

The desk's settings for these runs:
- A round is 4 latches (3 on a C3).
- One frame costs 60 byte-times plus its bytes. A unicast to a near board goes 8 times quicker.
- The table gives the median rounds over seeds 1, 2 and 3; every run was exact.

16 jobs (`xargs -P 16`):

| air a round | rules | 4 boards | 25 (grid) | 100 (grid) | 49 (scattered) |
|---|---|---|---|---|---|
| 250 | last round | 692 | 705 | 726 | 703 |
| 250 | this round, first | 273 | 397 | 373 | 686 |
| 250 | this round, thin | 253 | 376 | 265 | 601 |
| 500 | last round | 397 | 520 | 462 | 705 |
| 500 | this round, first | 275 | 396 | 329 | 365 |
| 500 | this round, thin | 251 | 255 | 304 | 261 |
| 2000 | last round | 295 | 205 | 202 | 256 |
| 2000 | this round, first | 275 | 196 | 208 | 168 |
| 2000 | this round, thin | 251 | 198 | 191 | 188 |

64 jobs (`xargs -P 32`; one board alone: 2678):

| air | rules | 4 boards | 25 (grid) | 49 (scattered) |
|---|---|---|---|---|
| 500 | last round | 1445 | 1670 | 2699 |
| 500 | first | 880 | 795 | 2468 |
| 500 | thin | 833 | 725 | 1651 |
| 2000 | last round | 932 | 659 | 611 |
| 2000 | first | 879 | 445 | 367 |
| 2000 | thin | 832 | 590 | 370 |

What a round is in time is not known until a board is timed: AIR = (milliseconds a round) × 125. With latches of about 1 ms, a round is about 500 byte-times, so the thin air may be the real one.

### 8.8 Planted faults and ablations

All caught by `ren_check.py`:
- `NOSUM`: frames are not checked against their sums.
- `NOSUM` with `NOPRINT`: neither sums nor prints are checked.
- `NOTRAIL`: no trail is laid.
- `RECALL_ANY`: a job is called again even after it wrote.
- `NOPREFIX`: a recalled job's output is shown from the start again.
- `TWICE_SAME`: both copies of a job run twice may go to one board.
- `DEAF`: the beacons never speed up again after a change.
- `NORULES`: boards ignore the rules the home picked.

The ablations:
- **The link threshold as a wall.** Last round its removal changed nothing. This round it failed the healing bound in 1 of 9 runs, the run that was already slowest with it. That is a weak effect, reported as such.
- **Calls brought back** (`REN_CALLS`): last round's speeds return. The need field carries the gain.
- **Clock beacons** (`REN_FIXED_BEACON`): slower on thin air with many boards (25 boards at 250: 554 against 390).

### 8.9 Tiers

- **FORCED:**
  - jobs offered = taken + waiting (a recall moves a job back to waiting);
  - link books;
  - flux and file books.
- **EMPIRICAL (desk):** every result above, and the checks of §8.4 and §8.5.
- **STIPULATED:**
  - the air model's costs;
  - what a round is in time;
  - both rule sets;
  - the desk's flip of one digit, as a stand-in for a faulty board.
- **NOT RUN:**
  - real radios and boards;
  - whether real ESP-NOW air is thin or rich at YADO's latch rate;
  - which rule set wins there;
  - two real chips disagreeing (that needs a real fault).

### 8.10 Next, from what this round showed

- **The home is a role, not a board.** Today only the S3 hands out jobs. A job's origin could be any board, with trails by board already in place.
- **Answers kept by print.** A job confirmed by two chips is a function of its inputs, at least on those inputs. Its answer could be kept under the print of its command and files, and never computed again.
- **Rules picked by the measured air.** A board could switch rule sets by its own measured air, from deferrals and failed sends, instead of by a command.

## 9. Breaking it (round 9)

This round attacked REN on purpose, then built from what broke. Every attack below ran on the swarm desk or under the sanitizers.

### 9.1 The attacks

| attack | did it break? | the failure mechanics | what was built | check / planted fault |
|---|---|---|---|---|
| frames that pass the sum but say anything (`ren_fuzz.cpp`, ASan and UBSan, home and board) | yes, three times | 1. **in the base OS since round 6:** the scheduler read `code[pc]` for the shell, whose pc 0xFFFE marks "between lines": 65 KB past a 4 KB array, every latch. 2. a job's kind, a byte from the air, used as an index. 3. a need record of length 0 made `n - 1` wrap | bounds at each place a byte from the air becomes a size or an index | the fuzzer in the full check; `RAWKIND` |
| (the same, by reading what the fuzzer could not see) | yes | a path length and a working-directory length, each a byte from the air (up to 255), were copied into 64-byte fields inside one record. That overflow stays inside one object, so ASan cannot see it | every length in a job's head is held to its field and to the record | |
| a liar: board 13, in the middle of 25, beacons cost 1 and swallows everything it is handed | yes: 0 of 12 boards behind it reachable | **a hidden boolean: "no failure heard" read as "delivered".** The liar's link layer acknowledges every frame, so it sends no failure, and healing by failure never begins. A neighbour's claimed cost was true until contradicted, and only a failure could contradict it | evidence from the far end: §9.2 | 17 of 18 reachable; check 10; `TRUSTING` |
| the home reboots while boards hold its jobs; new jobs reuse the old numbers | **yes: right bytes, right print, wrong question.** List c's job for 1100 came back as "below 3000: 430 primes", list b's old answer | the job number taken as the job forever, across the home's lives | the home's epoch in every frame: a boot count kept in flash, mixed with the radio's randomness. The home ignores job frames of another life. A board that hears a new life drops the old life's jobs at once | check 11; `NOEPOCH` |
| a job's compile error on a board | yes: silence | `place_say` wrote to "the screen", stream 0, whatever the place. For a job sent from the home, its screen is the home's screen | a job's messages go home in its output, naming the file as the home knows it (not the board's `/ren/` cache name) | check 13; `SAYLOCAL` |
| `on 3 seq 1 20000 \| wc` | held, honestly: refused as `full` | `wc` (and `cat`, `grep`, `head`, `tail`) gathered all their input before starting: a constraint presumed by the tools, not by counting | they read a line at a time (`input()` until `no such`); only `sort` still holds everything. `head` stops early, and the writer before it ends quietly | check 12 |
| **the fuzzer itself, audited the way Bedrock was** (gcov over the same runs) | yes: "held" was a promise that could not break | random frames, however many, never entered a board's job code (`node_head`, `node_file`, `node_go`, `node_drain`) nor the home's `home_call`: 39 % of REN's lines on a board, 73 % on the home. That is where the two overflows were found by reading | a story mode: real conversations (beacons, a grant, a correct head, its file, go; or asks, needs, file calls with real builtin numbers, output, an end), then one change at a time (a byte, a length, the order of frames) | 58 % and 79 %; what is never entered is named, and almost all of it is never entered by role (a board does not run the home's functions) |
| (the story mode, at once) | yes: a crash on a board | the code that drops a dead home's jobs, written this round, indexed the place table with a place **number**. Place numbers are identities, counted up, not slots; everywhere else REN looks them up | looked up by identity (`pl_of`) | the fuzzer, both modes, in the full check |
| 300 jobs (past the 256 a job number's low byte holds) | held | | | check 15 |
| a board off 40 rounds and on 40, over and over | held: 16 of 16 exact | | | |
| a column of five boards off at round 100, back at 400 | held: 16 of 16 exact, one job called again | | | |
| 150 boards (more than the home's tables hold) | held | | | |

Slips of my own, found on the way:
- **An `#endif` in the middle of a line.** The preprocessor ignores whatever follows it, so every beacon lost its chip, load and home fields. The patch helper now refuses a preprocessor line that would swallow the rest of a line, as it already refused `//`. Its own planted case is refused.
- **A comment that swallowed a line**, three times this round, each from a plain replace in a tool's source. The helper would have refused each one. From here, every edit to code goes through the helper, the tools' code included.
- **The swarm desk required the new randomness hook**, so it could not load last round's boards for the null. The hook is optional now.
- **The full check's REN step could not fail.** `ren_check.py | grep` takes `grep`'s status, and the plants' and the fuzzer's results were not tested. Now any failure stops the run.
- **The epoch was learned in the wrong place.** Beacons and calls are handled before it and return early, so the boards learned the epoch only from grants. The home then dropped their answers to named calls. The checks caught it. The epoch is now learned right after the sum, and 0 means "not heard yet".

### 9.2 Healing without a failure signal

LACE heals by cutting a path when a send fails. A black hole never fails a send. The evidence has to come from the far end, as ants judge a trail by what comes back along it.

The rebuild took three tries:

1. **A bar after two silences in a row.** That was another boolean, open or barred.
2. **A penalty from a reading that faded to zero.** That read "no evidence" as "evidence against". Honest idle ways looked as bad as the liar, and the liar's claimed cost won the tie.
3. **A reading, `reach`, per neighbour:**
   - it starts at "unknown" (`reach_theta`);
   - it is **laid** by an answer from the home that came back through that way;
   - it is **halved** by silence where an answer was due;
   - it **fades back to unknown**, not to true and not to false, by the same carry that forgets links.

A way below unknown costs more, in proportion, up to 250, past anything a liar's claim can gain. A board whose way home has been answered by silence keeps reporting until a way that answers is found.

Evidence costs air:
- **With an answer to every ask and report,** 25 boards on thin air took 351 rounds. Without answers they took 275.
- **The cost was the answers' air, not false cuts.** Keeping the answers but never cutting was just as slow.
- **So a board asks to be vouched for only when its way home is unproven,** faded to unknown or doubted. A way that answered stays proven for about a thousand latches.

With that, 25 boards on thin air took 292 rounds, level with round 8's build (292).

Against the liar, 17 of 18 boards were reachable across three seeds, against 0 of 12 before. The check's margin is thin: one board took 24 of the 25 tries allowed.

**Exposure left:** a board adopts a new epoch from a beacon that claims to be nearer the home. A liar could claim a new epoch and make boards drop their jobs. Those jobs would be called again (they wrote nothing) or end as `lost`: never a wrong answer, but work lost.

### 9.3 Work goes where its files are

A board's ask carries a 32-bit hint of the files it keeps, one bit per print. The home grants the oldest waiting job whose files the asker already has. A job whose files another board keeps waits up to `aff_wait` latches (150) for that board.

The workload: six "expert" scripts, each holding 380 whole-number weights as text (about 1.6 KB). 48 jobs name one expert each, in a random order. Every answer was checked against Python. Median over seeds 1 to 3, null = the same boards built without affinity:

| boards | air | rounds without → with | bytes shipped without → with |
|---|---|---|---|
| 4 | 500 | 205 → 196 | 34,389 → 23,031 |
| 4 | 2000 | 220 → 203 | 37,648 → 21,410 |
| 25 | 500 | 771 → 510 | 63,390 → 39,184 |
| 25 | 2000 | 577 → 293 | 76,177 → 32,873 |

What it shows:
- **The preference alone cut shipping by 10 to 22 % but not the rounds.** The wait is what makes boards specialise, and it is what saves the time.
- **With heavy files, more boards can be slower.** Before affinity, 25 boards took 771 rounds against 4 boards' 205: every new board must be sent the weights. On thin air the shipping costs more than the computing.
- **On primes**, where every board needs the same one file, the wait made no difference: with it set to zero, or with affinity off, the rounds were identical.

### 9.4 In the background: a model spread like regions of a brain

De-reified, "regions light up during a task" is three relations, not places:
1. **Sparse activation.** Only a few places work on any one input. A gate chooses them.
2. **Locality.** A computation happens where its weights already are. Moving weights costs more than computing with them, in a skull and on thin air alike.
3. **Specialisation by use.** A place that does a kind of work becomes the place for it.

REN now holds all three:

| the relation | REN mechanism | measured |
|---|---|---|
| locality | files kept by print; affinity and its wait | 25 boards: 49 % fewer rounds, 57 % fewer bytes |
| specialisation | thresholds per kind fall with use; the affinity wait keeps a kind's work on the boards that hold it | (the expert run above) |
| the gate | the home's need field and asks: a job is called, and the boards that keep its files take it | |
| the same answer from any chip | exact whole numbers: an expert gives −2266 on the S3, an ESP32 and a C3 alike | so `twice` can check a model's output across chips; floating point could not |

What a real spread-out model needs next, and what constrains it:
- **Memory per board.** A classic ESP32 or a C3 has about 100–200 KB free, and a node's files are capped at 4 KB each. The S3 has 8 MB of PSRAM. So the weights a region holds must be small, or split across files, and the big tables stay on the S3.
- **Weights as data, not code.** A board's code unit is 4 KB, and a 380-number list literal overflows KOTO's stack. So weights live as text the script reads, as in the experts. A packed whole-number file format and a `weights()` reader would be the OS feature.
- **A gate that chooses k of n.** Today `xargs` sends every line; a model asks a gate which experts an input needs. A gate is a small expert of its own, at the home.
- **Layers in a pipeline across boards**, with each layer's output as the next one's input. These are REN streams; what is missing is a pipe whose stages run on different boards.

Tiers:
- **EMPIRICAL (desk):** the expert run and its null.
- **STIPULATED:** the experts' weights, which are random, not trained.
- **NOT RUN:** a trained model, and real boards.

### 9.5 Tiers

- **FORCED:** the books, as before.
- **EMPIRICAL (desk):**
  - the fuzzer: random frames (16 seeds × home and board × 40,000), and in the full check 6 seeds × 30,000 random frames plus 150 mutated conversations each. Coverage of REN's lines: 79 % on the home, 58 % on a board; the rest is named;
  - every attack and check above.
- **STIPULATED:**
  - the liar's behaviour (the attacker is mine);
  - the epoch's mixing;
  - the vouch rules;
  - `aff_wait`.
- **NOT RUN:**
  - real boards;
  - a real reboot (on the desk, a reboot wipes flash, so the epoch rests on the randomness alone; on a board the boot count in flash adds to it);
  - real radios.
