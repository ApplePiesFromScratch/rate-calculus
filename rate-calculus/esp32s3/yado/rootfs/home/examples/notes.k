# ./examples/notes.k: keep notes in /home/notes.txt. Type a note, an empty line to stop.
let n = 0
while true {
  printn "note> "
  let l = input()
  if not ok(l) or l == "" { break }
  append("/home/notes.txt", l + "\n")
  n = n + 1
}
echo "kept $n notes. cat /home/notes.txt"
