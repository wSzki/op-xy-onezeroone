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
                         ['cutoff', 'reso', 'env_amt', 'noise', 'saw', 'pulse', 'sub', 'width'])
        self.assertEqual([p['id'] for p in self.definition['shift']],
                         ['attack', 'decay', 'sustain', 'release', 'mode', 'portamento', 'vca', 'key_trk'])
        self.assertEqual(self.definition['resources']['notePriority'], 13)
        self.assertEqual(self.definition['resources']['autoPortamento'], 14)

    def test_picker_loads_the_same_main_and_shift_controls_as_the_workbench(self):
        patches = {'default': {}}
        patches.update((name.lower().replace(' ', '-'), patch) for name, patch in self.definition['presets'].items())
        self.assertEqual(self.bank.keys(), patches.keys())
        self.assertEqual(self.definition['id'], 'onezeroone')
        # Fixed Q15 preimages for eight seven-bit Shift fields packed across four words.
        shift_preimages = {
            'default': [3072, 17541, 416, 224],
            'sub-bass': [3072, 17541, 416, 224],
            'pwm-lead': [20096, 17447, 416, 0],
            'res-sweep': [4608, 17942, 4512, 0],
        }
        for name, shift_words in shift_preimages.items():
            patch = patches[name]
            with self.subTest(preset=name):
                doc = self.bank[name]
                self.assertEqual(doc['type'], 'onezeroone')
                controls = self.definition['parameters']
                self.assertEqual(doc['engine']['params'], [math.floor(patch.get(p['id'], p['default']) * 32767 + 0.5)
                                                            for p in controls])
                self.assertEqual(doc['regions'], [{'model': 'fm slap', 'params': shift_words}])
                self.assertEqual(shift_preset_params(self.definition, patch), shift_words)

    def test_picker_preserves_articulation_without_stock_glide(self):
        portamento = self.definition['shift'][5]
        self.assertEqual(portamento['id'], 'portamento')
        self.assertEqual(shift_field(portamento, 0.125), 13)
        for name, doc in self.bank.items():
            with self.subTest(preset=name):
                self.assertEqual(doc['engine']['params'][3], 0)  # noise, not the old Porta Time slot
                bits = sum(word << (15 * word_index) for word_index, word in enumerate(doc['regions'][0]['params']))
                self.assertEqual((bits >> (7 * 4)) & 0x7f, 2)  # -1 square, latest note
                self.assertEqual((bits >> (7 * 5)) & 0x7f, 13)  # AUTO 0.125 at its nearest Shift step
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
        self.assertEqual((group, selector), (0, 30720))
        # Stock imports Q15 << 16. The SDK's engine group decodes Q31 >> 28.
        slot = (selector << 16) >> 28
        self.assertEqual(self.definition['parameters'][slot]['id'], 'width')
        engine = lead['engine']['params']
        self.assertGreater(engine[5], 0)  # Width has no audible effect on a saw-only patch.
        self.assertTrue(0 < engine[slot] < 32767)


if __name__ == '__main__':
    unittest.main()
