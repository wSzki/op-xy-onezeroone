# SPDX-License-Identifier: GPL-3.0-only
"""Run with the target Open-XY SDK on PYTHONPATH. No firmware or VM needed."""
import math
from pathlib import Path
import unittest

from tooling.adapters import preset_files
from tooling.definitions import shift_field, shift_preset_params
from tooling.machines import machine_at


class NativePresets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        machine = machine_at(Path(__file__).resolve().parents[1])
        cls.definition = machine.definition
        cls.bank = {Path(path).stem: doc for path, doc in preset_files(machine).items()}

    def test_patch_slots_follow_the_four_encoder_rows(self):
        self.assertEqual([p['id'] for p in self.definition['parameters']],
                         ['cutoff', 'reso', 'env_amt', 'noise', 'width', 'pulse', 'saw', 'sub'])
        self.assertEqual([p['id'] for p in self.definition['shift']],
                         ['attack', 'decay', 'sustain', 'release', 'mode', 'key_trk', 'vca', 'portamento'])
        self.assertEqual(self.definition['resources']['notePriority'], 13)
        self.assertEqual(self.definition['resources']['autoPortamento'], 16)

    def test_picker_loads_the_same_main_and_shift_controls_as_the_workbench(self):
        patches = {'default': {}}
        patches.update((name.lower().replace(' ', '-'), patch) for name, patch in self.definition['presets'].items())
        self.assertEqual(self.bank.keys(), patches.keys())
        self.assertEqual(self.definition['id'], 'onezeroone')
        for name, patch in patches.items():
            with self.subTest(preset=name):
                doc = self.bank[name]
                self.assertEqual(doc['type'], 'onezeroone')
                controls = self.definition['parameters']
                self.assertEqual(doc['engine']['params'], [math.floor(patch.get(p['id'], p['default']) * 32767 + 0.5)
                                                            for p in controls])
                shift_words = shift_preset_params(self.definition, patch)
                self.assertEqual(doc['regions'], [{'model': 'fm slap', 'params': shift_words}])
                bits = sum(word << (15 * i) for i, word in enumerate(shift_words))
                for i, control in enumerate(self.definition['shift']):
                    value = patch.get(control['id'], control['default'])
                    self.assertEqual((bits >> (7 * i)) & 0x7f, shift_field(control, value), control['id'])

    def test_picker_preserves_articulation_without_stock_glide(self):
        for name, doc in self.bank.items():
            with self.subTest(preset=name):
                self.assertEqual(doc['engine']['params'][3], 0)  # noise, not the old Porta Time slot
                self.assertEqual(doc['engine']['playmode'], 'legato')
                self.assertEqual(doc['engine']['portamento.amount'], 0)
                amp = doc['envelope']['amp']
                self.assertEqual((amp['attack'] >> 8, amp['sustain'] >> 8), (0, 127))
                self.assertLess(amp['release'], 16384)  # stock's shorter end is 32767
                self.assertIs(doc['fx']['active'], False)
                self.assertIs(doc['lfo']['active'], name == 'pwm-lead')

    def test_native_value_lfo_modulates_the_pulse_width_not_another_knob(self):
        lead = self.bank['pwm-lead']
        self.assertEqual(lead['lfo']['type'], 'value')
        rate, amount, group, selector = lead['lfo']['params'][:4]
        self.assertGreater(rate, 0)
        self.assertGreater(amount, 16384)  # positive depth, not the bipolar midpoint
        self.assertEqual(group, 0)
        # Stock imports Q15 << 16. The SDK's engine group decodes Q31 >> 28.
        slot = (selector << 16) >> 28
        self.assertEqual(self.definition['parameters'][slot]['id'], 'width')
        engine = lead['engine']['params']
        self.assertGreater(engine[5], 0)  # Width has no audible effect on a saw-only patch.
        self.assertTrue(0 < engine[slot] < 32767)


if __name__ == '__main__':
    unittest.main()
