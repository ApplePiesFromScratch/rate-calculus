# ./examples/rates.k: the book's moves. Nothing here is a function of time.
let x = (3; 1)                 # isolate(3): what the rest is compared to
echo "x*x       " (x * x)      # mix: (9; 6)
echo "x*x*x     " (x * x * x)  # (27; 27)
let f = x * x + 2 * x + 1
echo "x*x+2x+1  " $f
echo "rate(f,x) " rate(f, x)
let gap = (10; -8)
echo "when does (10; -8) run out?" when(gap) "latches"
echo "and a still gap?" when((5; 0))
