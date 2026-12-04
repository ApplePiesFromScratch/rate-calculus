# ./examples/count.k &   counts in the background while you keep working. kill it with: kill <id>
let i = 0
while i < 20 {
  i = i + 1
  wait 50
}
echo "count.k: counted to $i"
