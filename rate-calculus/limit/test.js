const RC = require("./engines.js"); const D = require("./desk.json"); let ok = 0, bad = 0;
function eq(name, got, want) { const g = JSON.stringify(got), w = JSON.stringify(want); if (g === w) { ok++; } else { bad++; console.log("DIFF", name, "got", g, "want", w); } }
// mouth against the Python rule on a grid
for (let n = -300; n <= 300; n++) for (let d = 1; d < 30; d++) { const m = RC.mouth(n, d); if (RC.mouth(-n, d) !== -m) { bad++; console.log("mirror", n, d); break; } }
eq("mouth spot", [RC.mouth(5, 2), RC.mouth(7, 2), RC.mouth(-5, 2), RC.mouth(-7, 2), RC.mouth(-1, 2)], [2, 4, -2, -4, 0]);
const b = new RC.FlowBox(); b.puff(16, 17, 4000); for (let k = 0; k < 300; k++) b.latch();
eq("flow hash", b.fingerprint(), D.flow.hash); eq("flow fed/vented", [b.fed, b.vented], [D.flow.fed, D.flow.vented]);
const f = new RC.Flux(400); f.add("simple", 2, [0, 1], 2, 1, 2); f.add("venting", 2, [1, 2], 3, 1, 4); f.add("heavy", 2, [2, 3], 3, 0, 1); f.add("lonely", 1, [9], 2, 1, 8);
for (let k = 0; k < 2000; k++) { if (k === 1000) f.drain(f.field - 4); f.latch(); }
eq("flux rows", f.p.map(q => [q.name, q.served, q.refused, q.reconfigs, q.L]), D.flux.rows); eq("flux field", f.field, D.flux.field);
const pts = []; for (let x = -30; x <= 30; x++) for (let y = -30; y <= 30; y++) pts.push([x, y]);
const uniq = fn => new Set(pts.map(([x, y]) => fn(x, y, 1, 4).join(","))).size;
eq("turn rounded", pts.length - uniq(RC.rounded), D.turn.rounded_1_4); eq("turn shears", pts.length - uniq(RC.shears), D.turn.shears_1_4);
eq("turn hash", RC.fnv(pts.flatMap(([x, y]) => RC.shears(x, y, 1, 4))), D.turn.hash_1_4);
eq("unshears", pts.every(([x, y]) => { const [a, c] = RC.shears(x, y, 1, 4); const [u, v] = RC.unshears(a, c, 1, 4); return u === x && v === y; }), true);
const m = new RC.Membrane(32); m.n[10 * 32 + 12] = 4000; m.n[20 * 32 + 21] = -2500; const b0 = m.b.slice(), n0 = m.n.slice();
for (let k = 0; k < 1000; k++) m.forward(); eq("membrane hash", RC.fnv([...m.n]), D.membrane.hash_after_1000);
for (let k = 0; k < 1000; k++) m.back(); let home = 0; for (let i = 0; i < 1024; i++) { if (m.b[i] === b0[i]) home++; if (m.n[i] === n0[i]) home++; } eq("membrane home", home, D.membrane.home);
let p = 1n, q = 1n; for (let k = 0; k < 6; k++) [p, q] = RC.sqrt2Step(p, q); const g = (a, c) => { while (c) [a, c] = [c, a % c]; return a; }; const gg = g(p, q);
eq("sqrt2", [String(p / gg), String(q / gg)], [D.sqrt2.p, D.sqrt2.q]);
const [en, ed] = RC.eStage(20); const ge = g(en, ed); eq("e20", String(en / ge) + "/" + String(ed / ge), D.e20.value);
eq("carry", (({ count, acc }) => ({ count, acc }))(RC.carryRun(7, 3, 100000)), { count: D.carry.count, acc: D.carry.acc });
for (const [name, want] of [["XOR", [0, 2, 2, 8, 288]], ["DISC", [32, 15, 14, 102, 288]], ["RINGS", [136, 23, 10, 138, 288]]]) {
  const r = RC.design(RC.target(name, 24, 12), 24, 12); eq("design " + name, [r.conflicts0, r.refined, r.squeezed, r.entries, r.match], want); }
console.log(`desk == engines: ${ok} matched, ${bad} differed`);
// planted faults beside the checks: each must be caught, or the run fails
let caught = 0;
{ const b = new RC.FlowBox(); b.puff(16, 10, 4000); b.plant = "assign"; b.latch(); if (!b.books().warmth) caught++; else console.log("PLANT MISSED: set warmth"); }
{ const T = RC.target("RINGS", 96, 48), r = RC.design4(T, 96, 48, { plant: true }); if (r.match < r.cells) caught++; else console.log("PLANT MISSED: untested squeeze"); }
{ const b = new RC.FlowBox(); b.heater = [16, 1e12]; try { for (let k = 0; k < 50; k++) b.latch(); console.log("PLANT MISSED: overflow"); } catch (e) { caught++; } }
{ const T = RC.target("DISC", 48, 24), a = RC.design(T, 48, 24), c = RC.design2(T, 48, 24), d = RC.design3(T, 48, 24), e = RC.design4(T, 48, 24);
  if (JSON.stringify(a.rows) === JSON.stringify(c.rows) && JSON.stringify(d.L) === JSON.stringify(e.L) && e.match === e.cells) ok++; else { bad++; console.log("DIFF evolved versions"); } }
console.log(`planted faults caught: ${caught} of 3`);
process.exit(bad === 0 && caught === 3 ? 0 : 1);
