# koto_conf.py  KOTO conformance: small programs and shell lines, each with the output the manual (/man/koto) says it gives.
# The expected text was written from the manual before the run; a disagreement is either a fault in YADO or in this file,
# and is settled by reading the manual, never by copying the desk's answer.
#   python3 koto_conf.py            (needs ./yado_desk)
import subprocess, sys, tempfile, os
CASES = [
 # name, program (None: shell lines only), lines typed at the shell, expected output (the shell's echo of lines is cut)
 ("number words to a function", "fn half x { return x / 2 }\nhalf 3\necho ${half(0.5)}\n", [], "3/2\n1/4"),   # a command shows its result, in a program too
 ("echo keeps text as typed", None, ["echo 0.50 007"], "0.50 007"),
 ("echo words", None, ["echo hello   world"], "hello world"),
 ("exact sums", None, ["1/3 + 1/6", "0.1 + 0.2", "2 * (3/4)"], "1/2\n3/10\n3/2"),
 ("let and assign", None, ["let x = 3/4", "x = x + 1", "echo $x"], "7/4"),
 ("interpolation", None, ["let x = 3/4", 'echo "x is $x, twice ${x * 2}"'], "x is 3/4, twice 3/2"),
 ("raw text", None, ["let x = 1", "echo 'no $x here'"], "no $x here"),
 ("refusal names", None, ["1/0", "9223372036854775807 + 1", "ok(1/0)", "ok(5)"], "no quotient\nwide\n0\n1"),
 ("refusal passes through", None, ["(1/0) + 5 * 2", "len(1/0)", "upper(9223372036854775807 + 1)"], "no quotient\nno quotient\nwide"),
 ("readings mix", None, ["(5; 2) * (3; 1)", "val((5; 2))", "rt((5; 2))"], "(15; 11)\n5\n2"),
 ("derived division undoes mix", None, ["((5; 2) * (3; 1)) / (3; 1)"], "(5; 2)"),
 ("rate of a still gap", None, ["when((10; 0))"], "theta"),
 ("lists", None, ["let l = [1, 2, 3]", "l[1]", "len(l)", "l + [4]", "push $l 9", "push $l (10)", "echo $l"], "2\n3\n1\n2\n3\n4\n[1, 2, 3, \"9\", 10]"),   # a bare word is text; (10) is a number   # the shell shows a list one item per line, as ls does
 ("functions", "fn area w h { return w * h }\necho $(area 3 4)\necho ${area(3/2, 2)}\n", [], "12\n3"),
 ("if elif else", "for n in [0, 1, 5] {\n  if n > 1 { echo big } elif n == 1 { echo one } else { echo none }\n}\n", [], "none\none\nbig"),
 ("while and break", "let i = 0\nwhile true {\n  i = i + 1\n  if i == 4 { break }\n}\necho $i\n", [], "4"),
 ("for counts from 0", "let s = 0\nfor i in 5 { s = s + i }\necho $s\n", [], "10"),
 ("next skips", "for i in 6 {\n  if i % 2 == 1 { next }\n  printn \"$i \"\n}\necho\n", [], "0 2 4 "),
 ("for over text goes by line", 'let t = "a\\nbb\\nccc"\nfor l in t { echo ${len(l)} }\n', [], "1\n2\n3"),
 ("if on a refusal stops, with its line", "echo before\nlet r = 1/0\nif r > 1 { echo never }\necho never2\n", [], "before\n/tmp/c.k:3: can't decide: no quotient"),
 ("args", "echo $1 and ${len(args)}\n", None, "first and 2"),
 ("pipes", None, ["seq 1 5 | grep 3", "seq 1 12 | wc -l"], "3\n12"),
 ("capture with a pipe", None, ['echo "lines: $(seq 1 4 | wc -l)"'], "lines: 4"),
 ("redirect and append", None, ["echo one > /tmp/f", "echo two >> /tmp/f", "cat /tmp/f", "wc -l < /tmp/f"], "one\ntwo\n2"),
 ("redirect into a missing folder is refused", None, ["echo x > /nope/f"], "shell:1: /nope/f: no such folder"),
 ("undo a write", None, ["echo one > /tmp/g", "echo two > /tmp/g", "undo /tmp/g", "cat /tmp/g"], "one"),
 ("cd and pwd", None, ["cd /home/examples", "pwd", "cd ..", "pwd"], "/home/examples\n/home"),
 ("a slash path runs from here", None, ["cd /home", "examples/hello.k"], None),     # only that it runs (checked below)
 ("Ctrl-D ends a program's input", "let n = 0\nwhile true {\n  let l = input()\n  if not ok(l) { break }\n  n = n + 1\n}\necho got $n\n", ["^D:a", "b", "^D"], "got 2"),
 ("long pipes lose nothing", None, ["seq 1 2000 | wc -l", "seq 1 2000 | tail -2"], "2000\n1999\n2000"),
 ("head and tail take -N", None, ["seq 1 9 | head -2", "seq 1 9 | tail -1", "seq 1 9 | head -n 1"], "1\n2\n9\n1"),
 ("a reader that leaves early ends the writer", None, ["seq 1 5000 | head -1", "echo next"], "1\nnext"),
 ("a list too big to hold is refused whole", None, ["seq 1 2000 > /tmp/s", 'let t = read("/tmp/s")', "let u = t + t + t + t + t + t + t + t + t + t + t + t + t + t + t + t + t", "len(words(u))"], "full"),
 ("over-long line is not run", None, ["echo " + "y" * 600], "line too long: 93 letters past 512. Not run."),
]
def run(prog, lines, args=None):
    put = []
    if prog is not None:
        f = tempfile.NamedTemporaryFile("w", suffix=".k", delete=False); f.write(prog); f.close(); put = ["--put", "/tmp/c.k", f.name]
        cmd = "/tmp/c.k" + ("" if args is None else " " + args)
        typed = [cmd] + [l for l in (lines or [])]
    else: typed = lines
    typed = [t[3:] if t.startswith("^D:") else t for t in typed]   # "^D:a": the line a typed into the program
    out = subprocess.run([os.environ.get("DESK", "./yado_desk"), "--plain"] + put, input="\n".join(typed) + "\n", capture_output=True, text=True).stdout
    if put: os.unlink(put[2])
    # keep what came after each typed line, up to the next prompt; drop the typed text itself
    body = []; seen_first = False
    for ln in out.split("\n"):
        if " $ " in ln and ln.split(" $ ")[0].startswith("/"): seen_first = True; rest = ln.split(" $ ", 1)[1]; continue
        if not seen_first: continue
        body.append(ln)
    return "\n".join(l for l in body if l.strip() != "" or False).strip("\n")
def main():
    fails = 0
    for name, prog, lines, want in CASES:
        args = "first second" if name == "args" else None
        got = run(prog, lines, args)
        if name == "Ctrl-D ends a program's input": got = got.replace("a\nb\n", "")
        if want is None: ok = "no such" not in got and got != ""
        else: ok = got == want
        if not ok: fails += 1; print("  FAIL  %s\n        want: %r\n        got:  %r" % (name, want, got))
    print("  %s  %d KOTO cases agree with the manual" % ("pass" if not fails else "FAIL", len(CASES) - fails) + ("" if not fails else " (%d disagree)" % fails))
    return 1 if fails else 0
if __name__ == "__main__": sys.exit(main())
