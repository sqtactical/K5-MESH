// SPDX-License-Identifier: AGPL-3.0-only
// El sprintf y la division del firmware (helper/printf.c y helper/div.S), frente a external/printf y libgcc.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { Cpu, loadElf } from "./thumb.mjs";
import { prng } from "./net.mjs";

const load = (file) => new Cpu(loadElf(fs.readFileSync(file)), () => assert.fail("svc"));
const ours = load(process.env.LIBC_ELF), old = load(process.env.LIBC_OLD_ELF);
const put = (c, name, s) => { const b = Buffer.from(s + "\0", "latin1"); c.bytes(c.sym[name], b.length).set(b); };
const out = (c) => Buffer.from(c.bytes(c.sym.gOut, 256)).toString("latin1").split("\0")[0];
const NUMBERS = [0, 1, 7, 9, 10, 99, 100, 255, 12345, 99999, 100000, 43350000, 0x7fffffff, 0x80000000, 0xffffffff, -1, -9, -10, -120, -12345];

function same(format, ...args) {
  const [a, b] = [ours, old].map((c) => {
    put(c, "gFormat", format);
    const n = c.call("T_Format", ...args.map((x) => { if (typeof x === "number") return x | 0; put(c, "gText", x); return c.sym.gText; }));
    return [n, out(c)];
  });
  assert.deepEqual(a, b, `${format} ${args}`);
  return a[1];
}

// los formatos literales del codigo, para que uno nuevo sin soporte no pase inadvertido
const sources = ["app", "driver", "helper", "mesh", "ui", "."].flatMap((d) => fs.readdirSync(d).filter((f) => f.endsWith(".c")).map((f) => `${d}/${f}`));
const used = new Set(sources.flatMap((f) => [...fs.readFileSync(f, "latin1").matchAll(/printf\w*\s*\([^;]*;/g)].flatMap((m) => m[0].match(/%[-+ #0]*[0-9.*]*[a-zA-Z%]/g) ?? [])));

test("sprintf da lo mismo que external/printf con todos los formatos del firmware", () => {
  assert.ok(used.size > 15 && used.has("% 4d") && used.has("%03o") && used.has("%.*s"), [...used].join(" "));
  for (const f of used) {
    const kind = f.at(-1);
    assert.ok("diuoXcs%".includes(kind), `${f}: sin soporte en helper/printf.c`);
    if (kind === "s") for (const s of ["", "a", "abc", "abcd", "EA1ABC-7 con mas de doce"]) f.includes("*") ? [0, 1, 3, 4, 20].forEach((n) => same(`<${f}>`, n, s)) : same(`<${f}>`, s);
    else if (kind === "c") for (const c of "aZ*") same(`<${f}>`, c.charCodeAt(0));
    else for (const n of NUMBERS) same(`<${f}>`, n);
  }
  assert.equal(same("%u.%05u", 433, 50), "433.00050");
  assert.equal(same("D%03oN", 0o23), "D023N");
  assert.equal(same("%d/%d", -120, 7), "-120/7");
  assert.equal(same("% 4d S%d", -120, 1), "-120 S1"); // la barra de senal de ui/main.c
  for (const f of ["%04d", "% d", "% 4d", "% 04d", "%2d"]) for (const n of NUMBERS) same(`<${f}>`, n);
});

test("snprintf corta donde debe y devuelve el largo completo", () => {
  put(ours, "gFormat", "< %s"); put(ours, "gText", "0123456789");
  for (const size of [0, 1, 2, 5, 12, 13, 40]) {
    put(ours, "gOut", "#".repeat(60));
    assert.equal(ours.call("T_Limited", size, ours.sym.gText), 12);
    const b = Buffer.from(ours.bytes(ours.sym.gOut, 60)).toString("latin1"), text = "< 0123456789".slice(0, Math.max(size - 1, 0)) + (size ? "\0" : "");
    assert.equal(b, text + "#".repeat(60 - text.length));
  }
});

test("division de 32 bits, con y sin signo", () => {
  const rnd = prng(7), edge = [1, 2, 3, 10, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff];
  const pairs = [0, ...edge].flatMap((a) => edge.map((b) => [a, b]));
  for (let i = 0; i < 3000; i++) pairs.push([(rnd() * 2 ** 32) >>> (rnd() * 32), ((rnd() * 2 ** 32) >>> (rnd() * 32)) || 1]);
  for (const [a, b] of pairs) {
    assert.equal(ours.call("T_UDiv", a | 0, b | 0) >>> 0, Math.floor(a / b), `${a} / ${b}`);
    assert.equal(ours.call("T_UMod", a | 0, b | 0) >>> 0, a % b, `${a} % ${b}`);
    const [x, y] = [a | 0, b | 0];
    assert.equal(ours.call("T_SDiv", x, y) | 0, (x / y) | 0, `${x} / ${y}`);
    assert.equal(ours.call("T_SMod", x, y) | 0, (x % y) | 0, `${x} % ${y}`);
  }
});
