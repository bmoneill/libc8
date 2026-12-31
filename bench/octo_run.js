// Runs the test suite ROMs and the programs of bench.c on Octo's interpreter core.
// See README.md in this directory.
//
// Usage: node bench/octo_run.js <path to Octo's js/emulator.js>
//
// Only the core is loaded, so this file stands in for the front end: it runs the
// timers and presses keys. Display wait and waiting for a key are not emulated.
const fs = require('fs');
const path = require('path');

if (!process.argv[2]) {
  console.error('Usage: node octo_run.js <path to emulator.js>');
  process.exit(1);
}
const repo = path.join(__dirname, '..');
globalThis.localStorage = { getItem: () => null, setItem: () => {} };
// Not loaded with the vm module, which makes the core several times slower
const source = fs.readFileSync(process.argv[2], 'utf8');
const { Emulator, keymap } = new Function(source + ';return { Emulator, keymap };').call(globalThis);

function make(rom, q) {
  const e = new Emulator();
  e.enableXO = false;
  e.logicQuirks = q.includes('v'); e.loadStoreQuirks = !q.includes('m'); e.clipQuirks = q.includes('c');
  e.shiftQuirks = q.includes('s'); e.jumpQuirks = q.includes('j');
  e.init({ rom });
  return e;
}

function run(name, file, q, platform, frames, keys) {
  const e = make(fs.readFileSync(`${repo}/external/chip8-test-suite/bin/${file}`), q);
  e.m[0x1FF] = platform;
  let beeps = 0; e.buzzTimer = t => { if (t) beeps++; };
  for (let f = 0; f < frames; f++) {
    if (keys && f === 30) keys.forEach(k => Object.keys(keymap[k]).forEach(n => e.keys[n] = 1));
    for (let i = 0; i < 30 && !e.waiting; i++) e.tick();
    if (e.dt > 0) e.dt--;
    if (e.st > 0) e.st--;
  }
  if (!name) return console.log(file, 'beeps', beeps, 'halted', e.halted);
  const w = e.hires ? 128 : 64, h = e.hires ? 64 : 32;
  let s = '';
  for (let y = 0; y < h; y++) { for (let x = 0; x < w; x++) s += e.p[0][x + y * w] ? '#' : '.'; s += '\n'; }
  const want = fs.readFileSync(`${repo}/test/data/suite/${name}.txt`, 'utf8').replace(/\r/g, '');
  const a = s.split('\n'), b = want.split('\n');
  const rows = a.map((l, i) => l === b[i] ? -1 : i).filter(i => i >= 0);
  console.log(name, rows.length ? `DIFF rows ${rows}` : 'MATCH', 'halted', e.halted);
  if (rows.length) console.log(s);
}

run('1-chip8-logo', '1-chip8-logo.ch8', 'vmc', 0, 60);
run('2-ibm-logo', '2-ibm-logo.ch8', 'vmc', 0, 60);
run('3-corax', '3-corax+.ch8', 'vmc', 0, 300);
run('4-flags', '4-flags.ch8', 'vmc', 0, 300);
run('5-quirks-chip8', '5-quirks.ch8', 'vmc', 1, 600);
run('5-quirks-schip-modern', '5-quirks.ch8', 'csj', 2, 600);
run('5-quirks-schip-legacy', '5-quirks.ch8', 'csj', 4, 600);
run('6-keypad-down', '6-keypad.ch8', 'vmc', 1, 90, [1, 6]);
run('6-keypad-up', '6-keypad.ch8', 'vmc', 2, 90, [1, 6]);
run(null, '7-beep.ch8', 'vmc', 0, 300);
run('8-scrolling-schip-lores-modern', '8-scrolling.ch8', 'csj', 1, 600);
run('8-scrolling-schip-hires', '8-scrolling.ch8', 'csj', 3, 600);

// The same programs as in bench.c
const programs = {
  alu: [0x6005,0x6103,0x8014,0x8015,0x8012,0x8013,0x7001,0x3000,0xA300,0xF133,0xF165,0x2220,0x1204,0,0,0,0x00EE],
  draw: [0x6000,0x6100,0xA000,0xD015,0x7003,0x7102,0x1206],
};
for (const [name, p] of Object.entries(programs)) {
  const r = [];
  for (let k = 0; k < 5; k++) {
    const e = make(p.flatMap(o => [o >> 8, o & 255]), 'vmc');
    const n = 100000000, start = process.hrtime.bigint();
    for (let i = 0; i < n; i++) e.tick();
    r.push(n / (Number(process.hrtime.bigint() - start) / 1e9) / 1e6);
    if (e.halted) throw new Error('halted');
  }
  r.sort((a, b) => a - b);
  console.log(name, 'median', r[2].toFixed(0), 'min', r[0].toFixed(0), 'max', r[4].toFixed(0));
}
