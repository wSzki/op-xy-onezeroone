# OneZeroOne

<controls>
- M1 page 1: Cutoff, Reso, Env Amt, Noise. Click any encoder for page 2: Width, Pulse, Saw, Sub. Width sets pulse duty directly.
- Hold Shift on M1 for Attack, Decay, Sustain, Release on page 1 and Sub Type, Key Track, VCA, Porta on page 2. VCA Gate holds a level until note-off, then tapers quickly. Env uses the same ADSR as the filter, including its release. The filter envelope runs in both modes.
- Sub Type is a three-position Shift enum: -1 Sqr, -2 Sqr, -2 Pls. OneZeroOne has no HI/LO priority switch.
- Porta runs in OneZeroOne on the stock SDK for stock M2 Poly and Legato. Leave stock portamento at zero. In Poly, only the incoming note slides from the most recently played still-held note on the same track; other voices continue. Legato keeps voice-local glide. Porta at zero snaps to pitch. Mono retriggers each note.
- Stock M2 amp multiplies the final voice output. The native default uses fast attack, full sustain and amp release word 0: stock release runs backwards, with 32767 the **shortest**, so shortening it can cut off the release tail in Env mode.
</controls>

<testing>
- Use the unmodified `../open-xy` SDK at the `OPEN_XY_REF` revision in `.github/workflows/machine.yml`; no custom SDK or `notePriority`/`autoPortamento` resources.
- Run both the SDK host test and standalone Darwin `sdk.py compile` when changing fixed-point math. A firmware build with an authenticated `libgcc.a` can succeed where the standalone linker refuses `___muldi3` or `___clzsi2`.
- Preserve the signed rounding of the filter envelope and the low-increment edge clamp. For arithmetic-only rewrites, compare raw pre-VCA samples across changing pitch, sub modes, note release and retrigger; a correctly pitched sine-like output alone misses rounding drift.
- From the machine repo run `PYTHONPATH=../open-xy python3 -B -m unittest discover -s tests -p 'test_*.py' -v` to check native picker files against the workbench defaults and stock routing. `python3 ../open-xy/sdk.py test --machine .` also exercises display layer changes.
</testing>

<deployment>
- `definition.json` has no named workbench presets (`presets: {}`): its main defaults reproduce the saved Q15 engine words divided by 32767, and its Shift defaults match the first region's packed Shift fields. The stock picker reads separate v4 files from `presets/` (named by `machine.json`); `presets/default.json` is the exact December 31 hardware snapshot patch and the only factory sound.
- `presets/default.json` includes stock M4 tremolo; the browser workbench does not run stock M4. No PWM Lead or value-LFO width preset ships.
- Upgrades leave existing files in place. Remove residual `sub-bass.json`, `pwm-lead.json`, and `res-sweep.json` so older installations list only Default.
- Saved presets, projects and step locks use positions, not names. The layout keeps the Noise/Porta swap and page 2 reorder. Old five-position Mode values do not map to the three Sub Type positions; use the previous package for older saves. Recall a preset with Shift + track to apply its volume. Selecting the engine alone retains the track level.
</deployment>
