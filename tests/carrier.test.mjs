// SPDX-License-Identifier: AGPL-3.0-only
// Escucha por nivel de senal antes de transmitir, en la version normal y en la HAM. Segun las pruebas de K5-HAM-MT
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { K, Radio } from "./radio.mjs";
import { loadElf } from "./thumb.mjs";

for (const [kind, file] of [["normal", process.env.APP_ELF], ["HAM", process.env.APP_HAM_ELF]]) {
  const HAM = kind === "HAM";
  // nivel en medios dB: ruido de fondo 80 (-120 dBm), con algo de variacion, y lo que se le ponga encima
  class Air extends Radio {
    static elf = loadElf(fs.readFileSync(file));
    rise = 0; spike = false; reads = 0; nth = 0;   // spike: solo la segunda lectura de cada tick, la primera de MESH_HAL_Busy
    svc(n, c) { if (n === 16) c.r[0] = 19; else if (n < 16) super.svc(n, c); }
    read(r) { return r === 0x66 ? 80 + (this.reads++ % 5) - 2 + (this.spike && ++this.nth === 2 ? 60 : this.rise) : super.read(r); }
    static ready() {
      const r = new Air(undefined, 3); r.enter();
      if (HAM) { r.key(K.MENU); for (const ch of "ea1abc") { if (ch === "1") r.key(1, true); else r.type(ch); r.pause(); } r.key(K.MENU); r.key(K.EXIT); }
      r.ticks(9000); return r;
    }
    ticks(n) { let sent = 0; for (let i = 0; i < n; i++) { this.nth = 0; this.cpu.call("T_Slice"); sent += this.out.splice(0).length; } return sent; }
    say(s) { this.key(K.MENU); this.type(s); this.key(K.MENU); }
  }

  test(`${kind}: espera si hay portadora, aunque el silenciador no la vea`, () => {
    const free = Air.ready(); free.say("a"); assert.ok(free.ticks(300) >= 1, "canal libre");
    for (const rise of [20, 60]) {
      const r = Air.ready(); r.rise = rise; r.say("a"); assert.equal(r.ticks(1000), 0, `ocupado a +${rise / 2} dB`);
      r.rise = 0; assert.ok(r.ticks(500) >= 1, "sale al quedar libre");
    }
  });

  test(`${kind}: ni el ruido ni un pico suelto impiden transmitir`, () => {
    const r = Air.ready(); r.rise = 6; r.say("a"); assert.ok(r.ticks(300) >= 1, "+3 dB");
    const s = Air.ready(); s.spike = true; s.say("a"); assert.ok(s.ticks(300) >= 1, "picos");
  });

  test(`${kind}: una interferencia fija de un minuto pasa a contar como ruido, sea fuerte o debil`, () => {
    for (const rise of [20, 180]) {
      const r = Air.ready(); r.rise = rise; r.say("a"); assert.equal(r.ticks(5000), 0, `50 s a +${rise / 2} dB`); assert.ok(r.ticks(2000) >= 1, "antes de 70 s");
      r.rise = 0; r.ticks(1000); r.rise = rise; r.say("b"); assert.equal(r.ticks(500), 0, "y el ruido vuelve a bajar");
    }
  });
}
