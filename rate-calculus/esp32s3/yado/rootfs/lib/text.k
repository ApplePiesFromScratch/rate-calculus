# /lib/text.k: small text helpers. In a program: use /lib/text.k
fn pad v w {
  let s = str(v)
  while len(s) < w { s = " " + s }
  return s
}
fn padr v w {
  let s = str(v)
  while len(s) < w { s = s + " " }
  return s
}
fn repeat s n {
  let out = ""
  for i in n { out = out + s }
  return out
}
