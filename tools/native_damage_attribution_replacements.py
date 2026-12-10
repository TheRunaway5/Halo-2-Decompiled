"""Bind paired damage-attribution code in the checked-in damage-delivery owner."""

import argparse
import hashlib
from pathlib import Path
import re


UNIT = 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
HEADER = 'src/gameplay/units/native_tu15_damage_attribution.hpp'
ORIGINAL_BODY_PIN = '3334a7c0544aa72b6805465d8578fd263609678d097aeddc65ce80fad382704e'
OWNER = 'static void run_d7cd0(ObservedDamageState &s)'
OPEN = OWNER + ' {\n'
INCLUDE = ('// BEGIN native damage attribution include\n'
           '#include "gameplay/units/native_tu15_damage_attribution.hpp"\n'
           '// END native damage attribution include\n')
LOCATION = '#include "halo2/source_damage_delivery_runtime.hpp"\n'
ROUTE = OPEN + '''    // Native paired attribution owns both images.
    native_tu15_damage_attribution::DamageAttribution{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.resolve();
#if 0  // Retained source reference for the paired observation audit.
'''
REFERENCE_END = '#endif\n}'
SELECTOR = 'return state.selected_observation_pcs && state.image==SourcePhysicsContactImage::TitleUpdate15?tu15:disc;'
OPERANDS = {0x46e8c0: 0x473980, 0x4e78d0: 0x4ecbd0, 0xd7cd0: 0xd8c20}


def owner(source):
    return re.search(r'^' + re.escape(OWNER) + r' \{.*?^\}', source, re.M | re.S)


def verify_routing(source):
    if (source.count(LOCATION) != 1 or source.count(SELECTOR) != 1 or
            source.count('case 0xd7cd0u:run_d7cd0(s);break;') != 1 or
            any(source.count(f'case 0x{old:x}u:return 0x{new:x}u;') != 1 for old, new in OPERANDS.items())):
        raise ValueError('Paired damage attribution entry, image operands, or observer selection changed')


def strip(source):
    if INCLUDE not in source and ROUTE not in source:
        return source
    original = owner(source)
    if (not original or source.count(INCLUDE) != 1 or not original[0].startswith(ROUTE) or
            not original[0].endswith(REFERENCE_END)):
        raise ValueError('Native paired damage attribution hook changed')
    reference = OPEN + original[0][len(ROUTE):-len(REFERENCE_END)] + '}'
    if hashlib.sha256(reference.encode()).hexdigest() != ORIGINAL_BODY_PIN:
        raise ValueError('Retained paired damage attribution reference changed')
    restored = source[:original.start()] + reference + source[original.end():]
    return restored.replace(INCLUDE, '')


def install(source):
    verify_routing(source)
    if strip(source) != source:
        return source
    original = owner(source)
    if (not original or source.count(OPEN) != 1 or
            hashlib.sha256(original[0].encode()).hexdigest() != ORIGINAL_BODY_PIN):
        raise ValueError('Original paired damage attribution owner changed')
    native = ROUTE + original[0][len(OPEN):-1] + REFERENCE_END
    replaced = source[:original.start()] + native + source[original.end():]
    return replaced.replace(LOCATION, LOCATION + INCLUDE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    args.output.write_text(install(args.source.read_text()))


if __name__ == '__main__':
    main()
