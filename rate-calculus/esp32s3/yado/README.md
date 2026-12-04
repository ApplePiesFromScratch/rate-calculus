# YADO: a pocket operating system for the ESP32-S3 and a 2.8" touch screen

YADO (宿, "a place to stay") is a small operating system for a cyberdeck: an **ESP32-S3 N16R8** board and the common **2.8" 8-bit parallel touch shield** (Jaycar XC4630 and its many twins). If you have used Linux, you already know your way around: `ls`, `cd`, `cat`, `grep`, pipes `|`, redirects `>`, background jobs `&`, `ps`, `kill`, `/bin`, `/home`, `/tmp`, `man`.

Its language is **KOTO** (言, "word"). The shell and the programming language are the same thing, so a line you type and a line in a program read the same. Every command in `/bin` is a KOTO file that you can open and change on the deck itself.

Some things work differently from Linux, on purpose:

- **Numbers are exact.** `0.1 + 0.2` is `3/10`, not `0.30000000000000004`.
- **Files survive a power cut.** Each file is either as it was before the change or as it is after it, never half-written. There is no fsck. `undo` brings back the version you overwrote.
- **Running programs share the machine without priorities.** A program that waits often is served first. One that never waits gets what is left, and it can't freeze the shell.
- **Errors are values with names**, such as `no quotient`, `wide`, `no such` and `theta`. They are shown in amber, never as a misleading number.

![the terminal on the glass](docs/glass_terminal.png)

---

## 1. What you need

| Part | Notes |
|---|---|
| ESP32-S3 board with **N16R8** (16 MB flash, 8 MB PSRAM) | the "DevKitC-1" layout. The PSRAM is required. |
| 2.8" 8-bit parallel TFT shield with touch (XC4630 type) | ILI9341, ST7789, ILI9325, ILI9320, UC8230 and HX8347 controllers are all recognised |
| 15 jumper wires (female to female, or to suit your headers) | |
| a USB-C cable (data, not charge-only) | |
| a computer with the Arduino IDE 2 and the **esp32 board package 3.x** by Espressif | |

## 2. Wire it (USB unplugged)

![wiring](docs/wiring.svg)

| Screen label | S3 pin label | What the wire carries |
|---|---|---|
| LCD_D0 | **8** | data bit 0 |
| LCD_D1 | **9** | data bit 1 |
| LCD_D2 | **10** | data bit 2 |
| LCD_D3 | **11** | data bit 3 |
| LCD_D4 | **12** | data bit 4 |
| LCD_D5 | **13** | data bit 5 |
| LCD_D6 | **14** | data bit 6 |
| LCD_D7 | **15** | data bit 7 |
| LCD_RD | **4** | read strobe (lets the S3 ask the screen what chip it has) |
| LCD_WR | **5** | write strobe, also a touch wire |
| LCD_RS | **6** | command or data, also a touch wire |
| LCD_CS | **7** | chip select, sometimes a touch wire |
| LCD_RST | **16** | reset |
| 5V | **5Vin** | power |
| GND | **GND** | the shared return |

- **The numbers on the S3's header are not in order.** 15 and 16 come right after 7, and 8 comes after 18. Read each label instead of counting holes.
- Leave the shield's 3V3 and SD pins unconnected.
- The touch screen needs no extra wires. It shares four of the wires above, and YADO finds which four at start-up, so don't touch the glass for the first second.
- Don't use GPIO 35, 36 or 37 for anything. On an N16R8 they belong to the PSRAM.

## 3. Put YADO on the board

1. In the Arduino IDE, open `yado/yado.ino`. The `.h` files in the same folder open as tabs.
2. In the **Tools** menu, set:
   - Board: **ESP32S3 Dev Module**
   - Flash Size: **16MB (128Mb)**
   - PSRAM: **OPI PSRAM**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
   - USB CDC On Boot: **Enabled**
3. Click **Upload**. If the upload won't start, hold BOOT, tap RESET, release BOOT, and try again.

From the command line, the same settings are:
`arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc yado`

## 4. The first start

1. **Screen.** YADO reads the screen's chip ID. If the chip can't be read, it shows SCREEN TEST 1, 2, 3 and so on. Tap BOOT when you can read the words.
2. **Which way round.** You'll see "WORDS THE RIGHT WAY? BACKGROUND DARK BLUE?". If either is wrong, hold BOOT for a second to try the next of 16 views. When both look right, tap BOOT.
3. **Touch.** Touch each red cross with a fingernail. Tapping BOOT skips this and uses the screen without touch.
4. The terminal appears. These settings are saved in `/etc/screen`, a plain text file. To run the setup again, delete that file, or hold BOOT for 3 seconds right after a reset.

On the very first start YADO also installs its own files: `/bin`, `/lib`, `/etc`, `/home`, `/man` and `/tmp`. This takes a few seconds on a fresh flash.

## 5. Typing

- **On the glass:** tap the top bar to show or hide the keyboard, or tap BOOT. `sym` switches to symbols and arrows. `shf` and `ctl` apply to the next key only. A held key repeats.

  ![keyboard, symbols side](docs/glass_keyboard_symbols.png)

- **From a computer:** any serial terminal at 115200 types into the same shell and shows the same output, in colour. Use `screen /dev/ttyACM0 115200` on Linux, `screen /dev/cu.usbmodem* 115200` on macOS, or PuTTY or Tera Term on Windows. The Arduino Serial Monitor works, but it shows the colour codes as text.
- **Keys:** Tab completes file names. Up and Down recall earlier lines. Ctrl-C stops what's running, Ctrl-L clears the screen, and Ctrl-D ends a program's input.

## 6. Coming from Linux

| You'd type in Linux | In YADO | Notes |
|---|---|---|
| `ls -l`, `cd`, `pwd`, `cat`, `head`, `tail`, `tree` | the same | |
| `cp`, `mv`, `rm -r`, `mkdir`, `touch` | the same | |
| `grep -v -c`, `wc -l -w -c`, `sort -r`, `seq`, `head -2`, `tail -n 5` | the same | each is a short KOTO file in `/bin` |
| `nano file` | `edit file` | ^S saves, ^Q quits |
| `cmd | cmd > file`, `>>`, `<`, `cmd &` | the same | a redirect lands whole when the command ends; `seq 1 100000 | head -1` ends the writer when `head` leaves, as a broken pipe does |
| `ps`, `kill <id>`, `free`, `df` | the same | `ps` shows each program's HISTORY, which is its load in the flux |
| `echo $((3 * 4))` | `3 * 4` | a line that starts with a number or a known name is arithmetic |
| `x=5; echo $x` | `let x = 5` then `echo $x` | |
| `$(cmd)`, `"text $x"`, `'raw'` | the same | `${expr}` works in and out of quotes |
| `man ls` | `man ls`, or `cat /bin/ls` | the program is its own documentation |
| `sleep 1` | `wait 100` | counts latches (scheduler rounds), not seconds |
| a crash leaves a half-written file | can't happen | `undo file` brings back the last version |
| `sudo`, users, permissions | none | one person, one deck |

## 7. KOTO in five minutes

Type these at the shell:

```
let x = 3/4                 # exact: 3/4, not 0.75
x * 2 + 1                   # 5/2
1/0                         # no quotient (a refusal, shown in amber)
let r = (5; 2)              # a reading: value 5, changing at rate 2
r * (3; 1)                  # (15; 11): the book's mix
fn area w h { return w * h }
area 3 4                    # 12
for f in $(ls /bin) { echo "/bin/$f" }
if ok(x) and x > 0 { echo positive } else { echo no }
seq 1 100 | grep 7 | wc -l  # 19
```

Type `man koto` on the deck for the whole language on one page. The examples are in `/home/examples`: `hello.k`, `rates.k`, `root2.k`, `count.k` (run it with `&` and keep working) and `notes.k`.

![the editor](docs/glass_editor.png)

## 8. Changing YADO

- **On the deck:** every command in `/bin` is KOTO. `edit /bin/ls` changes `ls` for good. `edit /etc/start` changes what runs at power-up. A file you put in `/bin` becomes a command. If you break one, `undo /bin/ls` brings the old version back.
- **In C:** each layer is one header in `yado/`, and `DESIGN.md` says what each holds and why. After a change, run `bash tools/check_yado.sh`. It runs every check and every planted fault, then compiles for the board. A change that breaks a check shows up there.
- **The rules a change must keep:** no floats, no `malloc` after boot, no new import without a row in DESIGN.md §3, and the serial port never blocks.

## 9. What was checked, and what wasn't

**Run on the desk (this computer), all passing, each with a planted fault that its check caught:**

- **Files.** 44,311 power cuts, one after every byte written, with partial bits and torn erases: 0 wrong. 3000 random operations equal a plain map's answers.
- **Numbers.** 4000 random expressions and readings agree with a separate exact implementation in Python.
- **Language.** 34 cases agree with `man koto`. They include pipes of 2000 lines, a reader that leaves early, a list too big to hold (refused whole as `full`, never cut short) and an over-long line (refused, not run).
- **Scheduling.** With two programs that never wait running in the background, the shell answered all 30 lines within 1 latch, and the books shut.
- **Board code.** The board's own `setup()`, screen driver and cell drawing ran on a pretend panel. Six controller types and the views tried were exact to the pixel. After each of 120 session steps (typing, scrolling, the keyboard, the editor), the panel equalled the scene.
- **Serial port.** Nothing is dropped while a terminal reads. Each typed line is shown once.
- **Compile.** The board image compiles for the S3 N16R8: 421 KB of program, 58 % of internal RAM in use, 137 KB free. The heap (1 MB), its object tables (32768 objects) and the scratch buffers sit in PSRAM.

**Not run yet:** the real board. Touch on your batch of shields, bus speed, how many latches a second the S3 manages, and how long a full redraw takes are all unknown until you run it. Your board's report outranks everything above.

## 10. Please run and report

1. Upload, open a serial terminal, and send the `YADO:` lines printed at start-up. They show the screen ID, the controller, the view, the touch wires and the partition.
2. Type `books` and `free`, and send what they print.
3. Run `./examples/count.k &` and type a few commands while it counts. Do they answer at once?
4. Type `seq 1 2000 | wc -l` and see how long it takes. That gives a speed for the real board.
5. Pull the USB cable while `echo hello > /tmp/x` is running, then power up again and `cat /tmp/x`. It should show either the old contents or `hello`, never something in between.

## 11. If something is wrong

| You see | Likely cause | Try |
|---|---|---|
| "NO PSRAM FOUND" | PSRAM is off in the Tools menu | set PSRAM: OPI PSRAM |
| "NO DATA PARTITION" | the wrong partition scheme | choose 16M Flash (3MB APP/9.9MB FATFS) |
| white or black screen, no words | a data wire is swapped, or 5V or GND is missing | check D0 to D7 against the table, especially 8 and 15 |
| words mirrored or upside down | the view | hold BOOT for a second to try the next view; it's saved |
| touches land in the wrong place | the calibration | `rm /etc/screen`, then reset |
| serial shows `[36m` and similar | the terminal doesn't do colours | use screen, PuTTY or Tera Term |
| `line too long` | a line over 512 letters | split it, or put it in a file and run the file |

## 12. Many boards: REN

Every board runs YADO. The S3 with the screen is the **home**. The others join it over the radio, with no router and no setup: a classic ESP32, an ESP32-D, a C3, another S3, or as many as you have. A job sent out reads and writes the home's files, and its output comes back to the home's screen. A print of every byte is checked at both ends.

**Put YADO on each of the other boards.**

1. Open `ren_node/ren_node.ino`.
2. Pick the board: "ESP32 Dev Module" or "ESP32C3 Dev Module".
3. Set Partition Scheme to **Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)**.
4. On a C3, set USB CDC On Boot to **Enabled**.
5. Upload.

Power the boards anywhere within radio reach. Each prints its number on its own serial port. Each is also a whole YADO there, with its own shell and its own files.

**Use them from the home.**

| Type | What happens |
|---|---|
| `nodes` | the boards heard lately: number, chip, hops, load, jobs done, threshold |
| `on C3 examples/primes.k 900` | runs it on a C3 (or `ESP32`, `S3`, or a board's number) |
| `cat list \| xargs -P 8 examples/primes.k` | one job per line, 8 at once, spread over every board that asks. Answers come back in the order of the lines |
| `twice examples/primes.k 900` | runs it on two boards, of different chips when it can, and shows the answer only if every byte agrees |
| `cat list \| xargs -2 -P 8 examples/primes.k` | every line twice |
| `examples/long.k &` | with other boards about, a background job is offered to them |
| `ren` | the books (frames, jobs, links) and the rules |
| `ren thin` / `ren first` | picks one of two rule sets; every board follows within a few hundred rounds |
| `cat jobs \| xargs -P 8` | with no command, each line is a whole command (`examples/expert3.k 17`, say) |
| `man ren` | how a job finds a board |

**How a job finds a board.**

- The home's need for work spreads in the beacons, a little softer each hop.
- A board with room asks for a job when the need it hears is over its own threshold for that kind of job.
- A board that does a kind of job well lowers its threshold. One that asks and gets nothing raises it.
- The beacons are quick while something nearby changes, and slower while all agree.
- Nobody keeps a list of everyone: each board knows only its neighbours.

`DESIGN.md` §7 and §8 show where each rule came from, and what this was measured against.

**If a board goes quiet**, a job that had written nothing is called again on another board. The output you saw already is checked, not shown again. A job that had written ends as `lost N` (N is the board's number), never as a wrong answer and never with a write done twice.

**A board that computes wrong** cannot be caught by the print on its answers: the print only proves the radio carried the bytes. `twice` can catch it. Exact numbers give the same bytes on an ESP32 and a C3, so a difference prints `disagree: board 3 and board 1`, and the board in every disagreement is the faulty one. A write inside a job run twice is refused (`once`).

**Work goes where its files are.** A board that already keeps a job's files gets that job first, and such a job waits a moment for it rather than shipping its files to a fresh board. Try `examples/expert1.k` to `expert6.k`: each holds 380 weights. With 25 boards, affinity halved the rounds and cut the bytes shipped by more than half.

**A board that lies, a home that reboots.**
- A board that says it is next to the home and swallows what it is handed is found out. The home's answers are the evidence, and silence where an answer was due makes a way cost more.
- A rebooted home starts a new life (its epoch). Boards drop the old life's jobs, and an old answer can never be taken for a new job.

**A job's errors come home.** A mistake in a script run on a board is shown here, naming your file.

**Two rule sets.** `first` is my first guess. `thin` was evolved on the desk, where the air was thin and the boards scattered. On rich air with many boards, `thin` was slower. Time a job list with each and keep the faster one.

**A wire as well (optional).** Set `REN_WIRE` to 1 at the top of both sketches, then join TX to the other board's RX, RX to TX, and GND to GND. The wires use GPIO 17 and 18 on the S3, 17 and 16 on a classic ESP32, and 21 and 20 on a C3. The wire runs at 2 Mbaud, and a board uses whichever way across works.

**What was checked (on the desk and in the emulator):**

The desk's air is one shared channel. A board listens before it talks, and boards out of each other's range can overlap at a listener.

- **Correctness.**
  - Every answer is exact on 4, 25, 49 and 100 simulated boards.
  - Answers stay exact with 10 % of frames lost and 6 % changed.
- **Boards that go away.**
  - A board switched off mid-job: its job is called again elsewhere, and all 16 answers come back exact.
  - A job that had written: it ends as `lost 3`, and its write happened once.
- **Routes.** Routes heal, and a board switched on late is found.
- **Attacks.**
  - Frames that pass the sum but say anything, under memory checkers, on the home and a board: held after four fixes. One of the four was in the base OS since round 6.
  - A board that lies about its route: 17 of 18 boards behind it still reached.
  - The home rebooting mid-work: every new answer is its own.
  - 300 jobs, a flapping board, a split swarm, 150 boards: all exact.
  - A 20,000-line output from a board through `wc`.
- **Two chips.** With one board planted to compute wrong, `twice` caught every one of its wrong answers.
- **Speed.**
  - 16 prime counts on thin air: 4 boards 275 rounds, 25 boards 396, 100 boards 329. Last round's REN on the same air: 397, 520 and 462.
  - 64 counts: 2678 rounds on one board, 795 on 25.
- **Across chips.** The same lines on a C3 (RISC-V, in QEMU) and on the desk (x86) give the same bytes.
- **Planted faults.** Each check has one, and each was caught.
- **Compiles.** The node sketch compiles for the ESP32, the C3 and the S3.

**Not run:** real radios. Until you try, these are unknown:
- range;
- how thin the real air is at YADO's speed;
- which rule set wins;
- the memory left on a classic ESP32 once Wi-Fi is up.

**Please run and report:**
1. Send each board's first serial line. It gives the free heap.
2. Send `nodes` from the home.
3. Time `on C3 examples/primes.k 2000` and `on ESP32 examples/primes.k 2000`.
4. Put sixteen numbers from 1500 to 3000 in a file, one per line. Time `cat file | xargs -P 8 examples/primes.k`:
   - with the other boards on, under `ren first`;
   - again under `ren thin`;
   - once with the other boards off.
5. Run `cat file | xargs -2 -P 8 examples/primes.k` and send any `disagree` lines.

## Files

`yado/` holds the sketch and its layers; `ren_node/` the sketch for the other boards (its headers are copies, made by `tools/make_node.sh`). `rootfs/` holds the files installed at the first start; `tools/make_rootfs.py` builds them into `y_rootfs.h`. `tools/` holds the desk twin (`yado_desk`), the checks and the generators. `docs/` holds the wiring and the pictures of the glass. `DESIGN.md` maps each Linux habit to what YADO holds instead, lists the imports, and records the bottlenecks met while building it.

Screen driver tables from MCUFRIEND_kbv 3.0.0 (David Prentice, BSD-style licence), through HAMON.
