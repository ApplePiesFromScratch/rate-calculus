# primes.k n: how many primes there are below n, by trial division. Slow on purpose: something to share out.
let n = num(args[0])
let count = 0
let k = 2
while k < n {
  let d = 2
  let prime = 1
  while d * d <= k and prime {
    if k % d == 0 { prime = 0 }
    d = d + 1
  }
  count = count + prime
  k = k + 1
}
echo "below $n: $count primes"
