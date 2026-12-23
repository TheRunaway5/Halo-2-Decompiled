#!/usr/bin/env python3
"""Keep both complete LiveSupport component tick listings authenticated."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import native_object_component_tick_replacements as tick
from native_sphere_ray_cast_replacements import SINGLE_SPILL


class ComponentTickBindings(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = (ROOT / 'src/physics/physics_live_support_tu15_generated.cpp').read_text()
        generator = (ROOT / 'tools/generate_physics_live_support_tu15.py').read_text()
        cls.child = tick.VEHICLE.search(source)[0]
        cls.helper = SINGLE_SPILL.search(generator)[0].replace('\\\\', '\\')
        body = tick.canonical_body(tick.BODY.search(source)[0])
        cls.original = body.replace('s.fp.status&=~0x200u;', '').replace(
            'native_single_spill(s.fp.st(0),s.fp.status)', 'u(spill(s.fp.st(0)))')
        # Reconstruct only the exact original instruction sites, independently
        # of the generator. Changes at any other PC must fail the full hash.
        lines = cls.original.splitlines()
        for i, line in enumerate(lines):
            if 's.fp.push(' in line:
                lines[i] += 's.fp.status&=~0x200u;'
            elif 's.fp.st(0)=s.fp.st(0);s.fp.pop();' in line:
                lines[i] = line.replace('s.fp.pop();', 's.fp.status&=~0x200u;s.fp.pop();')
            elif 'u(spill(s.fp.st(0)))' in line:
                lines[i] = line.replace('u(spill(s.fp.st(0)))',
                                        'native_single_spill(s.fp.st(0),s.fp.status)')
        cls.fresh = '\n'.join(lines)

    def test_whole_owners(self):
        self.assertEqual(self.fresh.count('s.fp.status&=~0x200u;'), 10)
        self.assertEqual(self.fresh.count('native_single_spill('), 6)
        for helper, body in (('', self.original), (self.helper, self.fresh)):
            source = '\n'.join((helper, body, self.child))
            bound = tick.replace_object_component_tick(source)
            self.assertEqual(tick.replace_object_component_tick(bound), bound)
            self.assertEqual(bound.replace(tick.INCLUDE, '').replace(tick.PREFIX, ''), source)
            for bad in (source.replace('0x1d713du', '0x1d713cu', 1),
                        source.replace('0xfa431u', '0xfa432u', 1)):
                self.assertNotEqual(bad, source)
                with self.assertRaises(ValueError):
                    tick.replace_object_component_tick(bad)

    def test_status_and_spill_drift(self):
        for helper in ('', self.helper + '\n' + self.helper, self.helper.replace('fstps', 'fsts')):
            with self.assertRaises(ValueError):
                tick.replace_object_component_tick('\n'.join((helper, self.fresh, self.child)))
        for bad in (self.fresh.replace('s.fp.status&=~0x200u;', '', 1),
                    self.fresh.replace('native_single_spill(s.fp.st(0),s.fp.status)',
                                       'u(spill(s.fp.st(0)))', 1)):
            with self.assertRaises(ValueError):
                tick.replace_object_component_tick('\n'.join((self.helper, bad, self.child)))


if __name__ == '__main__':
    unittest.main()
