# SPDX-License-Identifier: GPL-3.0-only
"""Run with the target Open-XY SDK on PYTHONPATH. No firmware or VM needed."""
import json
import math
from pathlib import Path
import unittest

from tooling.adapters import preset_files
from tooling.definitions import shift_field, shift_preset_params
from tooling.machines import machine_at


ROOT = Path(__file__).resolve().parents[1]
SOURCE_DEFAULT = ROOT / 'presets' / 'default.json'
PACKAGED_DEFAULT = 'content/presets/onezeroone/default.json'


class NativePresets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        machine = machine_at(ROOT)
        cls.machine = machine
        cls.definition = machine.definition
        cls.files = preset_files(machine)
        cls.bank = {Path(path).stem: doc for path, doc in cls.files.items()}
        cls.source = json.loads(SOURCE_DEFAULT.read_text(encoding='utf-8'))

    def test_patch_slots_follow_the_four_encoder_rows(self):
        self.assertEqual([p['id'] for p in self.definition['parameters']],
                         ['cutoff', 'reso', 'env_amt', 'noise', 'width', 'pulse', 'saw', 'sub'])
        self.assertEqual([p['id'] for p in self.definition['shift']],
                         ['attack', 'decay', 'sustain', 'release', 'mode', 'key_trk', 'vca', 'portamento'])

    def test_only_the_hardware_snapshot_is_packaged_as_default(self):
        self.assertEqual(self.definition['presets'], {})
        self.assertEqual(self.machine.presets, {'default': self.source})
        self.assertEqual(self.files, {PACKAGED_DEFAULT: self.source})
        self.assertEqual(list(self.bank), ['default'])
        self.assertEqual(self.bank['default']['type'], 'onezeroone')

    def test_default_preset_preserves_stock_tremolo_amp_and_articulation(self):
        doc = self.bank['default']
        self.assertEqual(doc['lfo'], self.source['lfo'])
        self.assertIs(doc['lfo']['active'], True)
        self.assertEqual(doc['lfo']['type'], 'tremolo')
        self.assertEqual(doc['envelope']['amp'], self.source['envelope']['amp'])
        self.assertEqual(doc['envelope']['amp']['sustain'], 32767)
        self.assertEqual(doc['envelope']['amp']['attack'], 0)
        self.assertEqual(doc['envelope']['filter'], self.source['envelope']['filter'])
        self.assertEqual(doc['engine']['playmode'], self.source['engine']['playmode'])
        self.assertEqual(doc['engine']['playmode'], 'legato')
        self.assertEqual(doc['engine']['portamento.amount'], self.source['engine']['portamento.amount'])
        self.assertEqual(doc['engine']['portamento.amount'], 0)
        self.assertEqual(doc['engine']['portamento.type'], 0)
        self.assertEqual(doc['fx'], self.source['fx'])

    def test_default_main_and_shift_defaults_match_the_definition(self):
        doc = self.bank['default']
        controls = self.definition['parameters']
        self.assertEqual(doc['engine']['params'],
                         [math.floor(p['default'] * 32767 + 0.5) for p in controls])
        regions = doc['regions']
        self.assertEqual(len(regions), 24)
        self.assertTrue(all(isinstance(region, dict) and 'sample' not in region for region in regions))
        first = regions[0]
        self.assertEqual(first['model'], 'fm slap')
        shift_words = shift_preset_params(self.definition)
        self.assertEqual(first['params'], shift_words)
        bits = sum(word << (15 * i) for i, word in enumerate(shift_words))
        for i, control in enumerate(self.definition['shift']):
            self.assertEqual((bits >> (7 * i)) & 0x7f,
                             shift_field(control, control['default']), control['id'])


if __name__ == '__main__':
    unittest.main()
