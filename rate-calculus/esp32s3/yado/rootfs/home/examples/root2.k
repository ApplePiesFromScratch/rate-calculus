# ./examples/root2.k: a square root as a rule, with a requested precision and a proven gap
for p in [1/10, 1/1000, 1/1000000] {
  let r = root(2, p)
  echo "root 2 to within $p:  $r  =  ${dec(r, 8)}"
}
