// SPDX-License-Identifier: AGPL-3.0-only
// Una radio simulada: firmware ARM real, con EEPROM, BK4819 y teclado de mentira.
import assert from "node:assert/strict";
import fs from "node:fs";
import zlib from "node:zlib";
import { Cpu, loadElf } from "./thumb.mjs";

export const K = { MENU: 10, UP: 11, DOWN: 12, EXIT: 13, STAR: 14, F: 15, PTT: 16, SIDE2: 17, SIDE1: 18 };
const regs = fs.readFileSync(new URL("../driver/bk4819-regs.h", import.meta.url), "utf8");
const shift = (n) => Number(new RegExp(`BK4819_REG_02_SHIFT_${n}\\s+(\\d+)`).exec(regs)[1]);
const BIT = { SYNC: 1 << shift("FSK_RX_SYNC"), FULL: 1 << shift("FSK_FIFO_ALMOST_FULL"), DONE: 1 << shift("FSK_RX_FINISHED"), TXDONE: 1 << shift("FSK_TX_FINISHED") };

export class Radio {
  static shots = [];
  static elf = loadElf(fs.readFileSync(process.env.APP_ELF));
  constructor(eeprom = Buffer.alloc(8192, 0xff), seed = 1, { modem, fec } = {}) {
    this.eeprom = eeprom; this.reg = new Uint16Array(128); this.tx = []; this.rx = []; this.out = []; this.beeps = 0; this.writes = []; this.seed = seed;
    this.setup = { modem, fec };
    this.cpu = new Cpu(this.constructor.elf, (n, c) => this.svc(n, c));
    const view = this.cpu.view.bind(this.cpu);
    const sys = new DataView(new ArrayBuffer(32));
    const gpio = new DataView(new ArrayBuffer(16384));
    this.cpu.view = (a, s, w) => (a >>> 14 === 0x10018 ? [gpio, a & 0x3fff] : a >>> 0 >= 0xe000e010 && a >>> 0 < 0xe000e030 ? (sys.setUint32(8, (this.seed = Math.imul(this.seed, 69069) + 1) >>> 8, true), [sys, (a >>> 0) - 0xe000e010]) : view(a, s, w));
    this.cpu.call("T_Boot", 43350000);
  }
  svc(n, c) {
    const [a, b, d] = [c.r[0] & 0xffff, c.r[1], c.r[2]];
    if (n === 10) c.bytes(b, d & 255).set(this.eeprom.subarray(a, a + (d & 255)));
    else if (n === 11) { assert.equal(a % 8, 0, "escritura de EEPROM desalineada"); assert.ok(a >= 0x1c00 && a < 0x1e00, "escribe fuera de su zona"); this.eeprom.set(c.bytes(b, 8), a); this.writes.push(a); }
    else if (n === 12) c.r[0] = this.read(a);
    else if (n === 13) this.write(a, b & 0xffff);
    else if (n === 15) this.beeps++;
  }
  read(r) {
    if (r === 0x5f) return this.rx.shift() ?? 0xdead;
    if (r === 0x66) return 160;
    if (r === 0x0c) return this.sending ? 1 : 0;
    if (r === 0x02) return this.sending ? BIT.TXDONE : 0;
    if (r === 0x65 || r === 0x67) return (this.seed = Math.imul(this.seed, 69069) + 1) >>> 16 & 0x1ff;
    return this.reg[r];
  }
  write(r, v) {
    if (r === 0x5f) this.tx.push(v);
    if (r === 0x59) {
      if (v & 0x8000) this.tx = [];
      if (v & 0x4000) this.rx = [];
      if (v & 0x0800) {
        const b = Buffer.alloc(this.tx.length * 2); this.tx.forEach((w, i) => b.writeUInt16LE(w, i * 2));
        assert.equal(b.length, (this.reg[0x5d] >> 8) + 1, "longitud programada en el chip");
        assert.equal((v >> 4) & 15, 15, "preambulo largo"); assert.equal(v & 0x1000, 0);
        this.out.push(b); this.sending = true;
      } else this.sending = false;
      this.listening = !!(v & 0x1000);
    }
    this.reg[r] = v;
  }
  enter() {
    this.cpu.call("T_Enter"); const { modem, fec } = this.setup;
    if (modem !== undefined || fec !== undefined) {
      if (modem !== undefined) this.eeprom[0x1c12] = modem;
      if (fec !== undefined) this.eeprom[0x1c03] = fec ? 6 : 2;
      this.cpu.call("T_Enter");
    }
  }
  // entrega una trama como lo haria el chip: sync, avisos cada 8 bytes y fin a los 96. flip(): ruido
  hear(b, { cut = 96, flip } = {}) {
    assert.ok(this.listening, "el receptor FSK debe estar activo");
    const full = Buffer.alloc(96, 0xa5); b.copy(full); if (flip) for (let i = 0; i < 768; i++) if (flip()) full[i >> 3] ^= 1 << (i & 7);
    this.cpu.call("T_Interrupt", BIT.SYNC);
    for (let i = 0; i < cut; i += 8) {
      if (!this.listening) return;
      for (let j = 0; j < 8; j += 2) this.rx.push(full.readUInt16LE(i + j));
      this.cpu.call("T_Interrupt", i === 88 ? BIT.FULL | BIT.DONE : BIT.FULL);
      assert.ok(this.rx.length <= 8, "el FIFO real solo tiene 8 palabras");
    }
  }
  run(s, peers = []) {
    for (let i = 0; i < s * 100; i++) for (const r of [this, ...peers]) {
      r.cpu.call("T_Slice");
      for (const f of r.out.splice(0)) for (const o of [this, ...peers]) if (o !== r) o.hear(f);
    }
  }
  key(k, long = false) {
    this.cpu.call("T_Key", k, 1, 0);
    if (long) { this.cpu.call("T_Key", k, 1, 1); this.cpu.call("T_Key", k, 1, 1); }
    this.cpu.call("T_Key", k, 0, long ? 1 : 0);
  }
  keys(...ks) { ks.forEach((k) => this.key(k)); }
  pause() { this.run(1.1); }
  type(s) {
    const map = [" ", ".,?!-:/@", "abc", "def", "ghi", "jkl", "mno\xf1", "pqrs", "tuv", "wxyz"];
    let last = -1;
    for (const ch of s) {
      if (ch >= "0" && ch <= "9") { this.key(Number(ch), true); last = -1; continue; } // pulsacion larga: la cifra
      const k = map.findIndex((m) => m.includes(ch));
      if (k === last) this.pause();
      for (let i = 0; i <= map[k].indexOf(ch); i++) this.key(k);
      last = k;
    }
  }
  get text() { return this.str(this.cpu.sym.gMeshUi + 8, 49); }
  str(a, n) { return Buffer.from(this.cpu.bytes(a, n)).toString("latin1").split("\0")[0]; }
  get messages() {
    const n = this.cpu.bytes(this.cpu.sym.gMeshMessageCount, 1)[0], o = [];
    for (let i = 0; i < n; i++) { const a = this.cpu.sym.gMeshMessages + i * 68, b = this.cpu.bytes(a, 68); o.push({ mine: !Buffer.from(b).readUInt32LE(4), ch: b[12], status: b[13], direct: !!b[15], text: this.str(a + 16, 49) }); }
    return o;
  }
  draw(name) {
    this.cpu.call("T_Draw");
    const fb = Buffer.from(this.cpu.bytes(this.cpu.sym.gFrameBuffer, 7 * 128));
    if (name) this.constructor.shots.push([name, fb]);
    return fb;
  }
}

export function savePng(file, shots) {
  const S = 4, W = 128 * S + 24, H = 56 * S + 24, cols = 2, rows = Math.ceil(shots.length / cols);
  const w = W * cols, h = H * rows, px = Buffer.alloc((w + 1) * h, 40);
  for (let y = 0; y < h; y++) px[y * (w + 1)] = 0;
  shots.sort((a, b) => a[0].localeCompare(b[0])).forEach(([, fb], i) => {
    const ox = (i % cols) * W + 12, oy = Math.floor(i / cols) * H + 12;
    for (let y = 0; y < 56 * S; y++) for (let x = 0; x < 128 * S; x++) {
      const on = (fb[Math.floor(y / S / 8) * 128 + Math.floor(x / S)] >> (Math.floor(y / S) % 8)) & 1;
      px[(oy + y) * (w + 1) + 1 + ox + x] = on ? 20 : 225;
    }
  });
  const crc = (b) => zlib.crc32(b) >>> 0;
  const chunk = (t, d) => { const o = Buffer.alloc(12 + d.length); o.writeUInt32BE(d.length); o.write(t, 4); d.copy(o, 8); o.writeUInt32BE(crc(o.subarray(4, 8 + d.length)), 8 + d.length); return o; };
  const head = Buffer.alloc(13); head.writeUInt32BE(w); head.writeUInt32BE(h, 4); head[8] = 8;
  fs.writeFileSync(file, Buffer.concat([Buffer.from("89504e470d0a1a0a", "hex"), chunk("IHDR", head), chunk("IDAT", zlib.deflateSync(px)), chunk("IEND", Buffer.alloc(0))]));
}
