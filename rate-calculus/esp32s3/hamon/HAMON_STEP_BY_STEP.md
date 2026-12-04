# HAMON, step by step

**What you'll build:** a 2.8" touch screen showing two ripple tanks side by side.

Both tanks start from the same picture and follow the same rule on paper. Both scramble the picture into what looks like pure noise. Then time runs backwards:

- **The left tank** counts in whole numbers. It walks home cell for cell, every time: **0 cells off**.
- **The right tank** counts in floats, the decimals most code uses. It cannot walk home, and comes back as noise.

You can draw your own picture with a fingernail and watch the same thing happen to it.

**Time:** about an hour. **Soldering:** none, if your S3 board already has its pins.

---

## 1. What's on the table

| Part | What it is | Which one you have |
|---|---|---|
| **The screen** | A "2.8 inch TFT LCD Shield": a screen on a blue board made to sit on top of an Arduino Uno. We won't use an Uno; we run wires from the screen board to the S3 instead. | Back says *2.8" TFT LCD Shield*; the glass edge says *TP28017*. |
| **The S3 board** | An ESP32-S3: a small computer far faster than an Uno. It does the physics, draws the picture and sends it to the screen. | *ESP32-S3-N16R8*, with two USB-C sockets. |
| **15 jumper wires** | Short wires with a plug at each end. | See step 3 for which kind. |
| **A USB-C cable** | Must carry data, not just charge. If the computer never sees the board, try another cable first. | |
| **A breadboard** (maybe) | A plastic board full of holes joined in rows. It holds the S3 so its pins can take wires. | Only if your S3 has pins sticking out underneath. |

---

## 2. Find the labels on the back of the screen

Turn the screen over. Along the edges are rows of yellow pins, each with a small white label beside it. **Those labels are all you need.** Always go by the label, not by counting positions.

- **Left edge, top group:** LCD_RST, LCD_CS, LCD_RS, LCD_WR, LCD_RD
- **Left edge, lower group:** GND, 5V, 3V3 (and a few with no label)
- **Right edge, top group:** LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7
- **Right edge, lower group:** LCD_D0, LCD_D1, then SD_SS, SD_DI, SD_DO, SD_SCK

**Pins to leave alone:**

- The **SD_** pins belong to the memory-card slot, which HAMON doesn't use.
- **3V3** stays empty. The screen board makes its own 3.3 volts from 5V, using the small black three-legged chip near the card slot.
- The two rows of holes **under the glass** on the front (marked CON1) are where the screen joins its own board. They're not for us.

**Good news from your photo:** the two chips in the middle are *74LVC245* buffers, run from 3.3 volts. They pass the S3's 3.3-volt signals cleanly, so nothing extra is needed between the boards.

---

## 3. Choose your wires

Jumper wires are named by their ends: **male** is a pin, **female** is a socket.

- The screen's yellow pins are **male**, so the screen end of every wire must be **female**.
- **If your S3 sits in a breadboard**, the other end goes into the breadboard hole beside the pin: a **male** end. You need **female-to-male** wires.
- **If you're plugging straight onto the S3's pins**, you need **female-to-female** wires.
- **If your S3 has bare holes and no pins**, it needs header pins soldered on first. That's a five-minute job for anyone with an iron.

Fifteen wires in different colours make checking much easier.

---

## 4. Wire it up (USB unplugged!)

**Unplug the USB cable before you wire anything.** Wiring a powered board is how pins get damaged.

Every S3 pin you need is on **one side**: the side whose labels read 3V3, 3V3, RST, 4, 5, 6, 7, 15, 16, 17, 18, 8, 3, 46, 9, 10, 11, 12, 13, 14, 5Vin, GND.

> ⚠️ **The numbers on that header are not in order.** 15 and 16 sit right after 7, and 8 sits after 18. Read each label; don't count holes.

| Screen label | S3 pin label | What the wire carries |
|---|---|---|
| LCD_D0 | **8** | data, bit 0 |
| LCD_D1 | **9** | data, bit 1 |
| LCD_D2 | **10** | data, bit 2 |
| LCD_D3 | **11** | data, bit 3 |
| LCD_D4 | **12** | data, bit 4 |
| LCD_D5 | **13** | data, bit 5 |
| LCD_D6 | **14** | data, bit 6 |
| LCD_D7 | **15** | data, bit 7 |
| LCD_RD | **4** | "read": lets the S3 ask the screen what chip it has |
| LCD_WR | **5** | "write": each tick hands the screen one byte (also a touch wire) |
| LCD_RS | **6** | "command or picture?" (also a touch wire) |
| LCD_CS | **7** | "listen to me now" |
| LCD_RST | **16** | reset: starts the screen fresh |
| 5V | **5Vin** | power for the screen and its light |
| GND | **GND** | the shared return path. Every circuit needs one. |

**Connect nothing else.**

**Check before power:** go down the table once more and touch each wire end to end with your finger. The two most common slips are LCD_D0/D1 swapped with D6/D7, and 15/16 mixed up with 8.

**The touch screen needs no extra wires.** It shares four of the wires above. The sketch finds which four by testing at start-up, so don't touch the screen during the first second.

---

## 5. Load the sketch

You set the Arduino IDE up for the S3 in an earlier build (KEHAI). If this is a fresh computer, add the ESP32 board package first: **Tools → Board → Boards Manager → search "esp32" → install "esp32 by Espressif"**.

1. Open **hamon_1/hamon_1.ino**. No libraries to install.
2. In the **Tools** menu, set:
   - **Board:** ESP32S3 Dev Module
   - **USB CDC On Boot:** Enabled
   - **Port:** the board (see the next step)
3. **Your board has two USB-C sockets.** Either can upload. Use the one that shows as an "ESP32S3 / USB JTAG" port, so the Serial Monitor works with CDC On Boot set to Enabled. If you use the other socket (the one by the small CH343 chip), set **USB CDC On Boot: Disabled** instead.
4. Plug in and click **Upload** (the → arrow). If it says it can't connect, hold **BOOT**, tap **RST**, let go of BOOT, and upload again.
5. Open the **Serial Monitor** at **115200**. It tells you what the board found.

---

## 6. First start: three things the screen may ask

**a) If it can't read the screen's chip name** (some screen boards only listen and never answer), you'll see **SCREEN TEST 1 OF 6**, then 2, and so on. **Tap BOOT as soon as you can read words.** It remembers your choice.

- A white or flickering screen during a test just means "not this one": wait about six seconds for the next.

**b) Setup:** *WORDS THE RIGHT WAY? BACKGROUND DARK BLUE?*

- If the words are backwards or upside down, or the background isn't dark blue, **hold BOOT for one second** to try the next view (there are 16).
- When it looks right, **tap BOOT**. It remembers.

**c) Touch** (only if the touch wires were found): **touch each red cross with a fingernail**, three in turn.

- Press firmly and hold until the next cross appears.
- If you don't want touch, tap BOOT.

---

## 7. The show

1. **The picture:** *TIME RUNS BACK* on both sides. The bottom reads SAME START, SAME RULE.
2. **Out (blue light):** the picture breaks into ripples, which cross, reflect and pile up.
   - The left counts **OUT** steps.
   - The right shows **APART**, the share of the screen where the two tanks no longer agree. They part quickly; that's expected and isn't the float tank failing (see the README).
3. **At step 3000:** *NOISE?* Both tanks look like static. The picture is in there somewhere, in both.
4. **Back (amber light):** time runs backwards. Watch the left. Ripples gather, the static clears, and the words come back.
5. **Home:**
   - The left says **HOME. 0 OFF**: every one of its 9,600 cells holds exactly the number it started with.
   - The right says **OFF** and a number near 8,400. Its picture never came back.
   - The light turns **green** if the whole-number tank came home exactly (it should be green every time) and red if it didn't.

**Controls:**

- **Tap BOOT:** in the picture, start now. While scrambling, turn back now. At home, next picture.
- **Hold BOOT for 2–3 seconds:** next view, if you ever need to turn it again.

**Draw your own:** at home, touch the screen. It clears for drawing. Draw with a fingernail; your line appears in both tanks. Lift your finger, wait a few seconds, and off it goes. Tap the screen while it scrambles to send it home early.

- Turn back before about step 1,400 and the float tank gets home too.
- Wait longer and it can't.

**The Serial Monitor** shows lines like:

```
HAMON: screen ID reads 0000 9341 0000 -> ILI9341
far end, picture 0: fp C3C64CD2, desk C3C64CD2: SAME as desk
home: whole 0 cells off, float 8454 cells off (apart at the turn 8527)
  desk, picture 0: whole 0 cells off, float 8454 cells off
```

The **fp** is a fingerprint of all 9,600 numbers in the whole-number tank. **SAME as desk** means your board computed exactly what my computer computed, bit for bit. Please send me those lines: they are the check that matters most.

---

## 8. The planted fault (try it once)

Near the top of the sketch, remove the `//` from `//#define HAMON_PLANT` and upload again.

- That one change lets the spring peek at the step before.
- The whole-number tank can no longer come home: you'll see **OFF** and a number on the left, and a red light.
- Put the `//` back afterwards.

---

## 9. If something's wrong

| What you see | What it usually means | Try |
|---|---|---|
| Screen stays white | No picture is reaching it | Check LCD_CS, LCD_RS, LCD_WR and LCD_RST. Check that **5V** and **GND** go to 5Vin and GND. Watch the Serial Monitor for the screen tests. |
| Picture shows but is striped, speckled or shifted | One data wire is loose or swapped | Recheck LCD_D0–D7 against 8–15 in order. |
| Words backwards or upside down | The screen sits a different way round | Hold BOOT for 2–3 seconds, as often as needed. |
| Water orange, or colours like a photo negative | This batch orders its colours differently | Hold BOOT for 2–3 seconds, again until the water is blue. |
| Touch lands in the wrong place | The calibration is off | Tap RST, then within 2 seconds press and hold BOOT for 3 seconds (the light turns purple). That forgets everything; set up again. |
| Serial Monitor is empty | Wrong socket for this setting | See step 5.3 (the CDC On Boot setting goes with the socket). |
| **DIFFERENT from desk** | Your board's arithmetic differs from my computer's | Send me the lines. This would be news, not a fault in your wiring. |
| Left tank says OFF with a number | The rule did not come home exactly | Make sure HAMON_PLANT is still commented out. If it is, send me the lines. |
