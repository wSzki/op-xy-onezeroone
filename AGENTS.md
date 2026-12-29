# OneZeroOne

<controls>
- M1 page 1: Cutoff, Reso, Env Amt, Noise. Click any encoder for page 2: Width, Pulse, Saw, Sub. Width sets pulse duty directly.
- Hold Shift on M1 for Attack, Decay, Sustain, Release on page 1 and Mode, Key Track, VCA, Porta on page 2. VCA Gate holds a level until note-off, then tapers quickly. Env uses the same ADSR as the filter, including its release. The filter envelope runs in both modes.
- Mode is one Shift enum for two switches. Indices 0 and 1 request high and low priority with a −1 square sub. Indices 2–4 use latest priority. The SDK selects notes before rendering, even at zero sub level or zero glide. Factory patches use index 2.
- M2 Poly uses stock voice allocation and starts the ADSR independently per note. M2 Mono and Legato use ENV GATE: a new held phrase restarts the ADSR, overlap and held-key return continue it, and release starts when the last note in that lane is released. This is separate from the VCA selector and still applies with Porta Time at zero.
- Stock M2 amp multiplies the final voice output in either mode. The native presets use fast attack, full sustain and release word 8192: stock release runs backwards, with 32767 the **shortest**. Shortening it can cut off the release tail in Env mode.
- AUTO glides only on overlap. In Poly a new note slides from the current pitch of the most recently played other note still held and sounding on the same lane; other voices keep playing unchanged. A new gate without a sounding held note starts at pitch, even through a release tail. Porta Time at zero snaps to the target in every mode. Keep AUTO in the pre-bend path, and leave stock `portamento.amount` zero in shipped presets.
- Native PWM Lead uses the stock M4 Value LFO on Width (normal slot 4). The workbench has no stock M4; move Width there to hear the pulse change. The donor capture driver and MIDI events reproduce the historical S1Vave patches, not native or workbench LFO behavior.
</controls>

<testing>
- Use the sibling `../open-xy` SDK with `notePriority: 13` and `autoPortamento: 16`. These are Shift controls 5 and 8, not stock track words 12 and 15.
- Run both the SDK host test and standalone Darwin `sdk.py compile` when changing fixed-point math. A firmware build with an authenticated `libgcc.a` can succeed where the standalone linker refuses `___muldi3` or `___clzsi2`.
- Preserve the signed rounding of the filter envelope and the low-increment edge clamp. For arithmetic-only rewrites, compare raw pre-VCA samples across changing pitch, sub modes, note release and retrigger; a correctly pitched sine-like output alone misses rounding drift.
- From the SDK directory run `PYTHONPATH=. python3 ../onezeroone/tests/test_presets.py` to check the native picker files against the workbench controls and the stock modulation route. `sdk.py test --machine ../onezeroone` also exercises display layer changes.
</testing>

<deployment>
- `definition.json` names the workbench presets. The stock picker reads separate v4 files from the folder named by `machine.json`; `presets/default.json` replaces the SDK's poly/zero-glide generated init. Match the eight engine words and packed Shift region (`tooling.definitions.shift_preset_params`) for each patch.
- PWM Lead alone enables `lfo.type: "value"`. Its first four `lfo.params` are rate 8704, amount 22528, group 0 (engine), selector 18432; base Width is 16384. In the SDK's `sdk/platform/opxy-1.2.1/lfo.cpp`, the midpoint for zero-based slot 4 is `0x48000000` in Q31, saved as `0x4800`. Sub Bass, Res Sweep and default keep M4 off.
- Saved presets, projects and step locks use positions, not names. The factory bank includes the Noise/Porta swap and the page 2 reorder. Use the previous package for older saves. Recall a preset with Shift + track to apply its volume. Selecting the engine alone retains the track level.
</deployment>
