// SPDX-License-Identifier: GPL-3.0-only
// node tests/capture-reference.mjs <pinned docs/sim/s1vave.wasm> <new private directory>
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const revision = 'e8370184f85b05f7c50f7e9f65cb3f6b69642d30';
const expected = 'e54f0f741bd9b7b206d5a44a89ecac7569d5332bdefa32acc9e4ed2f8b89a681';
const [wasmFile, dest] = process.argv.slice(2);
if (!wasmFile || !dest) throw new Error('Pass the pinned simulator WASM and a new private output directory.');
const machine = resolve(fileURLToPath(new URL('../', import.meta.url)));
if (resolve(dest) === machine || resolve(dest).startsWith(machine + sep)) throw new Error('Keep reference audio outside the machine tree.');
const bytes = readFileSync(wasmFile);
const digest = data => createHash('sha256').update(data).digest('hex');
if (digest(bytes) !== expected) throw new Error('Unexpected S1Vave simulator SHA-256.');
const mod = await WebAssembly.compile(bytes);
const score = JSON.parse(readFileSync(new URL('./reference-events.json', import.meta.url), 'utf8'));
const { rate, durationMs, velocity } = score;
const at = ms => Math.round(ms * rate / 1000);
const frames = at(durationMs);
const manifest = { revision, wasmSHA256: expected, score, clips: {} };
mkdirSync(dest, { recursive: false });

function stereoWav() {
  const wav = Buffer.alloc(44 + frames * 4);
  wav.write('RIFF', 0); wav.writeUInt32LE(wav.length - 8, 4); wav.write('WAVEfmt ', 8);
  wav.writeUInt32LE(16, 16); wav.writeUInt16LE(1, 20); wav.writeUInt16LE(2, 22);
  wav.writeUInt32LE(rate, 24); wav.writeUInt32LE(rate * 4, 28); wav.writeUInt16LE(4, 32); wav.writeUInt16LE(16, 34);
  wav.write('data', 36); wav.writeUInt32LE(frames * 4, 40);
  return wav;
}

for (const [name, patch] of Object.entries(score.patches)) {
  const { exports: sim } = await WebAssembly.instantiate(mod);
  if (sim.sim_init(rate) !== 0 || sim.sim_rate() !== rate) throw new Error('Simulator initialization failed.');
  sim.sim_master(1024);
  const left = new Float32Array(sim.memory.buffer, sim.sim_out_l(), 1024);
  const right = new Float32Array(sim.memory.buffer, sim.sim_out_r(), 1024);
  const wav = stereoWav();
  let cursor = 0, peak = 0, sum = 0, first = -1, last = -1;
  function render(count, capture) {
    while (count > 0) {
      const n = Math.min(count, 1024);
      sim.sim_render(n);
      if (capture) {
        for (let i = 0; i < n; ++i) {
          const l = Math.round(left[i] * 32768), r = Math.round(right[i] * 32768);
          const frame = cursor + i, a = Math.max(Math.abs(l), Math.abs(r));
          wav.writeInt16LE(l, 44 + 4 * frame); wav.writeInt16LE(r, 46 + 4 * frame);
          if (a >= 32) { if (first < 0) first = frame; last = frame; }
          peak = Math.max(peak, a); sum += l * l + r * r;
        }
        cursor += n;
      }
      count -= n;
    }
  }
  render(at(3000), false);
  sim.sim_midi(0xc0, 64, 0);         // Slot 65 is INIT, not a factory sound.
  render(at(20), false);
  if (sim.sim_prog() !== 64) throw new Error('INIT program not active.');
  for (const [cc, v] of [...score.commonCC, ...patch.cc]) sim.sim_midi(0xb0, cc, v);
  const events = [
    ...score.phrase.map(([ms, kind, note]) => [at(ms), kind === 'on' ? 0x90 : 0x80, note, kind === 'on' ? velocity : 0]),
    ...(patch.moves || []).map(([ms, cc, value]) => [at(ms), 0xb0, cc, value]),
  ].sort((a, b) => a[0] - b[0]);
  for (const [sample, status, a, b] of events) {
    render(sample - cursor, true);
    sim.sim_midi(status, a, b);
  }
  render(frames - cursor, true);
  const rms = Math.sqrt(sum / (frames * 2)) / 32768;
  if (first < at(100) || first > at(135) || last < at(2400) || last > at(2540) || rms < 0.002) {
    throw new Error(`${name}: unexpected note window or level: first=${first} last=${last} rms=${rms}`);
  }
  const file = `${name.toLowerCase().replaceAll(' ', '-')}.wav`;
  writeFileSync(join(dest, file), wav, { flag: 'wx' });
  const result = { file, frames, first, last, peakQ15: peak, rms, sha256: digest(wav) };
  manifest.clips[name] = result;
  console.log(name, JSON.stringify(result));
}
writeFileSync(join(dest, 'capture.json'), JSON.stringify(manifest, null, 2) + '\n', { flag: 'wx' });
