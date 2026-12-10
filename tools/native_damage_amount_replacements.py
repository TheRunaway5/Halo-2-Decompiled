"""Install paired native damage amount stages against the retained reference."""

import argparse
import hashlib
from pathlib import Path
import re

from native_damage_attribution_replacements import LOCATION, SELECTOR, UNIT


HEADER = 'src/gameplay/units/native_tu15_damage_amount.hpp'
ATTACKER_HEADER = 'src/gameplay/units/native_tu15_damage_attacker_amount.hpp'
ENGINE_HEADER = 'src/gameplay/units/native_tu15_damage_engine_amount.hpp'
ORIGINAL_BODY_PIN = 'cab828ff934102a7ba63824da330a9cbc41a1e4db435a51a96b2570638098bcf'
OPEN = 'static void run_db160(ObservedDamageState &s) {\n'
INCLUDE = ('// BEGIN native damage amount include\n'
           '#include "gameplay/units/native_tu15_damage_amount.hpp"\n'
           '// END native damage amount include\n')
ATTACKER_INCLUDE = ('// BEGIN native damage attacker amount include\n'
                    '#include "gameplay/units/native_tu15_damage_attacker_amount.hpp"\n'
                    '// END native damage attacker amount include\n')
ENGINE_INCLUDE = ('// BEGIN native damage engine amount include\n'
                  '#include "gameplay/units/native_tu15_damage_engine_amount.hpp"\n'
                  '// END native damage engine amount include\n')
ENTRY = '''    native_tu15_damage_amount::DamageAmount amount{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }, damage_mulss, damage_addss};
    if (amount.needs_sample()) goto Ldb177;
    goto Ldb1c3;
#if 0  // Retained source reference for the paired observation audit.
'''
SAMPLING = '''Ldb177:
    amount.sample();
#if 0  // Retained source reference for the paired observation audit.
'''
SCALE = '''Ldb1c3:
    if (amount.stage_amount()) goto Ldb297;
#if 0  // Retained source reference for the paired observation audit.
'''
ATTACKER = '''    native_tu15_damage_attacker_amount::DamageAttackerAmount{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }}.apply([](auto &value) { run_bbcb0(value); }, [](auto &value) { run_1cbe30(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
ENGINE = '''Ldb297:
    native_tu15_damage_engine_amount::DamageEngineAmount{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }, damage_mulss}.finish([](auto &value) { run_d90e0(value); }, [](auto &value) { run_15f520(value); },
                            [](auto &value) { run_12c740(value); }, [](auto &value) { run_1ed090(value); });
#if 0  // Retained source reference for the paired observation audit.
'''
REFERENCE_END = '#endif\n'
SAMPLER_START = 'Ldb177: '
SCALE_START = 'Ldb1c3: '
SCALE_END = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdb1f5u,0xdc145u,s));}'
ATTACKER_END = 'Ldb297: '


def owner(source):
    return re.search(r'^' + re.escape(OPEN) + r'.*?^\}', source, re.M | re.S)


def check_routing(source):
    if (source.count(LOCATION) != 1 or source.count(SELECTOR) != 1 or
            source.count('case 0xdb160u:run_db160(s);break;') != 1 or
            source.count('case 0xdb160u:return 0xdc0b0u;') != 1 or
            source.count('case 0x465030u:return 0x46a0d0u;') != 1):
        raise ValueError('Paired damage amount entry and image mapping changed')


def strip(source):
    if INCLUDE not in source and ENTRY not in source and SAMPLING not in source and SCALE not in source:
        return source
    found = owner(source)
    if not found:
        raise ValueError('Paired native damage amount owner missing')
    prefixes = (ENTRY, SAMPLING, SCALE) if SAMPLING in found[0] else (ENTRY, SCALE)
    if ATTACKER in found[0]:
        prefixes += (ATTACKER,)
    if ENGINE in found[0]:
        prefixes += (ENGINE,)
    if (source.count(INCLUDE) != 1 or source.count(ATTACKER_INCLUDE) != int(ATTACKER in prefixes) or
            source.count(ENGINE_INCLUDE) != int(ENGINE in prefixes) or
            any(found[0].count(part) != 1 for part in prefixes)):
        raise ValueError('Paired native damage amount hook changed')
    restored = found[0]
    for prefix in prefixes:
        start = restored.index(prefix)
        end = restored.index(REFERENCE_END, start + len(prefix))
        restored = restored[:start] + restored[start + len(prefix):end] + restored[end + len(REFERENCE_END):]
    if hashlib.sha256(restored.encode()).hexdigest() != ORIGINAL_BODY_PIN:
        raise ValueError('Retained paired damage amount reference changed')
    restored_source = source[:found.start()] + restored + source[found.end():]
    return restored_source.replace(INCLUDE, '').replace(ATTACKER_INCLUDE, '').replace(ENGINE_INCLUDE, '')


def install(source):
    check_routing(source)
    baseline = strip(source)
    if ENGINE in source:
        return source
    found = owner(baseline)
    if not found or hashlib.sha256(found[0].encode()).hexdigest() != ORIGINAL_BODY_PIN:
        raise ValueError('Original paired damage amount owner changed')
    _, first, sampler, scale, tail = amount_parts(found[0])
    attacker, engine = tail.split(ATTACKER_END, 1)
    if not engine.endswith('\n}'):
        raise ValueError('Original paired damage amount return changed')
    native = (OPEN + ENTRY + first + REFERENCE_END + SAMPLING + sampler + REFERENCE_END +
              SCALE + scale + REFERENCE_END + ATTACKER + attacker + REFERENCE_END +
              ENGINE + ATTACKER_END + engine.removesuffix('}') + REFERENCE_END + '}')
    replaced = baseline[:found.start()] + native + baseline[found.end():]
    return replaced.replace(LOCATION, LOCATION + INCLUDE + ATTACKER_INCLUDE + ENGINE_INCLUDE)


def amount_parts(original):
    """Return the two bounded stages and the original sampler and continuation."""
    sampler, scale, tail = (original.index(marker) for marker in (SAMPLER_START, SCALE_START, SCALE_END))
    if not (len(OPEN) < sampler < scale < tail):
        raise ValueError('Original amount branch order changed')
    return OPEN, original[len(OPEN):sampler], original[sampler:scale], original[scale:tail], original[tail:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    args.output.write_text(install(args.source.read_text()))


if __name__ == '__main__':
    main()
