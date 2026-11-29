# Chapter 1. Errors when setting a problem up

These come before any arithmetic. Each one makes every later number wrong, or right for the wrong reason.

---

## E01. Letting a variable run on its own

**The error:** "Let t be time; the level is y = 8 + 2t." The t is a number nobody produced, and every later answer leans on it.

**See it happen.** Ask "how fast is the level changing compared with the candle?" The formula y = 8 + 2t has no slot for the candle, so the question cannot even be written. You end up dividing by something that is not there, or you answer a different question.

**Why it happens:** courses start from y = f(t). It feels neutral, but it declares one quantity to be the thing everything else depends on, before anything is compared.

**The fix:** make every quantity a Reading, including the one you compare against. Seed that one with rate 1.

**See the fix.**

```check
clock = isolate(0, 1)
level = isolate(8, 2)
candle = isolate(15, 0)
rate(level, clock) == 2
rate(level, candle) == THETA
```

The candle question can now be asked, and it gets its honest answer: there is nothing to compare against.

**Spot it in your own work:** any `f(x)`, `x(t)` or "as t goes from 0 to 10" where nothing produced the x or the t.

> **Rigor.** Tier: STIPULATED (house rule 1). Guide 01.

---

## E02. Treating a rate as a property of one thing

**The error:** "The tub's rate is 2." Two per what?

**See it happen.** The same tub, read against a clock counting minutes and against one counting seconds:

```check
tub = isolate(8, 2)
rate(tub, isolate(0, 1)) == 2
rate(tub, isolate(0, 60)) == F(1, 30)
```

Same tub, two different "rates". Neither number belongs to the tub alone.

**Why it happens:** everyday speech says "the speed" and leaves the clock unsaid.

**The fix:** always write a rate as `rate(A, B)` and name B.

**Spot it:** a rate with no "per" or no partner.

> **Rigor.** Tier: FORCED (rate never reads one Reading alone). Guide 03.

---

## E03. Comparing rates counted per different things

**The error:** the faucet adds 2 gallons a minute, the drain takes 30 gallons an hour. "Net 2 − 30 = −28."

**See it happen.**

```check
faucet_wrong = isolate(0, 2)
drain_wrong = isolate(0, -30)
(faucet_wrong + drain_wrong).rate == -28
```

−28 is per nothing: minutes and hours were added.

**The fix:** convert before combining, so both are per minute.

```check
faucet = isolate(0, 2)
drain = isolate(0, F(-30, 60))
(faucet + drain).rate == F(3, 2)
```

The tub is filling at 3/2 gallons a minute, not draining at 28.

**Spot it:** write the unit beside every rate on paper. If two units meet in one sum, stop.

> **Rigor.** Tier: FORCED (addition is piece by piece; units are your job, not the library's). Guide 02.

---

## E04. Swapping the slots

**The error:** writing (rate, value) instead of (value, rate).

**See it happen.** A tub of 8 gallons filling at 2, written backwards:

```check
backwards = isolate(2, 8)
when(const(40) - backwards) == F(38, 8)
when(const(40) - isolate(8, 2)) == 16
```

Backwards, the tub "fills to the rim" in 4 and 3/4 minutes instead of 16.

**The fix:** value first, then rate, every time. Say it aloud: "how much now, how fast".

**Spot it:** a value that is smaller than you expect and a rate that is larger.

> **Rigor.** Tier: STIPULATED (the slot order is the book's convention). Guide 02.

---

## E05. Seeding a still thing with the shortcut

**The error:** `isolate(15)` for an unlit candle. The shortcut means rate 1.

**See it happen.**

```check
candle_wrong = isolate(15)
candle_wrong == R(15, 1)
rate(isolate(8, 2), candle_wrong) == 2
```

The bathtub now "fills twice as fast as the candle grows", about a candle that is not growing.

**The fix:** a still thing is `isolate(15, 0)`, and the comparison refuses.

```check
rate(isolate(8, 2), isolate(15, 0)) == THETA
```

**Spot it:** use the shortcut only for the one quantity everything is compared with.

> **Rigor.** Tier: STIPULATED (the shortcut's meaning). Guide 02.
