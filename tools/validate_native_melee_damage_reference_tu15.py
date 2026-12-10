#!/usr/bin/env python3
"""Compare production melee damage reference selection and locate the original local damage call."""

import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from inspect_multiplayer import Cache
from native_frame_misc_replacements import body
import validate_native_melee_action_tu15 as action
import validate_native_melee_contact_tu15 as contact


impact = contact.impact
HEADER = 'src/gameplay/units/native_tu15_melee_damage_reference.hpp'
START, END = 0xd1cf8, 0xd1da3
CHECK_PRIMARY, CHECK_TARGET, LOCAL_DAMAGE = 0xd1e3b, 0xd1e44, 0xd2180
RANGE_PIN = '82810bc86b53638fef7e067d8d05cd27b2ae3666cb0b7673b46ec1ea1f2f91b4'
CACHE_PIN = '14c54046f259842bdac765526e7fe2d991369502041647f47db409ce845987a9'
SOURCES = (HEADER, 'tools/validate_native_melee_damage_reference_tu15.py',
           'tools/inspect_multiplayer.py', *contact.SOURCES)
COMPARE = contact.COMPARE.replace('native_tu15_melee_contact.hpp', 'native_tu15_melee_damage_reference.hpp')
COMPARE = COMPARE[:COMPARE.index('    @INSTALLED@')] + r'''    @INSTALLED@
Ld1e44:
    return 0xd1e44;
Ld1e3b:
    return 0xd1e3b;
}
''' + COMPARE[COMPARE.index('unsigned compare(const json &fixture)'):]
COMPARE = (COMPARE.replace('Melee grid exit', 'Damage reference exit')
           .replace('Melee contact', 'Damage reference')
           .replace('physical melee contacts', 'physical damage reference cases'))


def capture(cpu, image, code, records, seed, name, semantic, control=None):
    sizes, _ = impact.setup(cpu, image, code, seed, forward=(1, 0, 0), dims=(0, 0, 2.0))
    cpu.write(contact.PARENT + 0x64, struct.pack('<3f', -1, 0.25, 0.25))
    settings, game_mode = contact.DYNAMIC + 0x23000, contact.DYNAMIC + 0x23500
    cpu.write(0x4ecc1c, impact.words(settings))
    cpu.write(settings + 0x150, impact.words(0))
    cpu.write(0x4f3218, impact.words(game_mode))
    cpu.write(game_mode + 0xc, b'\0')
    contact.static_geometry(cpu, image)
    contact.dynamic_geometry(cpu, image, sizes, 'promoted')
    for offset, raw in records.items():
        cpu.write(impact.WEAPON_TAG + offset, raw)
    if control == 'weapon_defaults':
        cpu.write(impact.WEAPON_TAG + 0x190, records[0x1bc][4:8])
        cpu.write(impact.WEAPON_TAG + 0x198, records[0x1bc][12:16])
    elif control == 'unit_default':
        cpu.write(impact.UNIT_TAG + 0x168, records[0x1bc][4:8])
    cpu.write(impact.UNIT + 0x440 + 0x2c, impact.words(semantic))
    cpu.write(impact.UNIT + 0x440 + 0x30, b'\0')
    cpu.prepare(0xe8d80, action.STACK - seed % 4 * 4, {})
    try:
        registers = impact.run_until(cpu, START)
    except RuntimeError as error:
        actual = cpu.registers()
        raise RuntimeError(f'{name}: original caller stopped at {actual.rip:#x} before {START:#x}') from error
    assert contact.word(cpu, registers.rsp + 0x194) == semantic
    assert contact.word(cpu, registers.rsp + 0x18) == impact.PARENT_DATUM
    before = contact.frame(cpu, registers)
    initial = {at: cpu.read(at, size) for at, size in sizes.items()}
    sites, stores = [], []
    while START <= registers.rip < END:
        pc = registers.rip
        assert len(sites) < 45
        sites.append(pc)
        writes = [(at, n, cpu.read(at, n).hex()) for at, n in contact.destinations(code.at(pc), registers)]
        registers = impact.step(cpu, registers, code)
        stores.extend([pc, at, old, cpu.read(at, n).hex()] for at, n, old in writes)
    assert registers.rip in (CHECK_PRIMARY, CHECK_TARGET)
    row = dict(name=name, before=before, after=contact.frame(cpu, registers), exit=registers.rip,
               sites=sites, stores=stores, semantic=semantic, expected_primary=registers.rbp,
               expected_secondary=contact.word(cpu, registers.rsp + 0x1c),
               banks=[[at, raw.hex(), cpu.read(at, len(raw)).hex()] for at, raw in initial.items()])
    if control is None and registers.rbp != 0xffffffff:
        registers = impact.run_until(cpu, LOCAL_DAMAGE)
        edge = struct.unpack('<4I', cpu.read(registers.rsp, 16))
        assert edge[:3] == (0xd1f60, impact.UNIT_DATUM, row['expected_primary'])
        assert contact.word(cpu, edge[-1]) == impact.PARENT_DATUM
        row['original_local_damage_edge'] = list(edge)
        row['original_damage_target'] = contact.word(cpu, edge[-1])
    return row


def installed_source(scratch):
    output = scratch / 'combat-production.cpp'
    command = [sys.executable, impact.SPECIALIZER, '--source', impact.CANONICAL, '--output', str(output)]
    subprocess.run(command, cwd=contact.ROOT, check=True, stdout=subprocess.DEVNULL)
    text = output.read_text()
    receipt = json.loads(output.with_suffix('.operands.json').read_text())
    assert {'d18c0', 'd1b89', 'd1cf8'} <= set(receipt['native_spatial_owners'])
    assert text.count('case 0xd18c0u:run_d18c0(s);break;') == 1
    owner = body(text, 'd18c0')[0]
    selector = 'halo2::native_tu15_melee_damage_reference::MeleeDamageReference{s}.select()'
    assert owner.count(selector) == 1
    start = owner.rindex('\n', 0, owner.index(selector))
    end = owner.index('\nLd1da3:', start)
    binding = owner[start:end].strip()
    assert 'goto Ld1e44;' in binding and 'goto Ld1e3b;' in binding
    assert '0xd1cf8u' not in owner and '0xd1d9eu' not in owner
    actual = contact.sha(output.read_bytes())
    assert actual == receipt['specialized_sha256']
    return COMPARE.replace('@INSTALLED@', binding), dict(
        specialized_sha256=actual, specialized_owner_sha256=contact.sha(owner.encode()), command=command,
        same_d18c0_public_entry=True, retained_exits=[CHECK_PRIMARY, CHECK_TARGET])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    sources = {name: contact.sha((contact.ROOT / name).read_bytes()) for name in SOURCES}
    image = contact.Xbe(contact.NEW_DEFAULT)
    assert contact.sha(image.data) == contact.NEW_PIN and contact.sha(image.read(START, END - START)) == RANGE_PIN
    code = contact._Code(image, '.text')
    cache = Cache(contact.ROOT / 'assets/disc/maps/lockout.map')
    assert contact.sha(cache.data) == CACHE_PIN
    smg = next(tag for tag in cache.tags.values() if tag['group'] == 'weap' and tag['name'].endswith('\\smg\\smg'))
    records = {offset: bytes(cache.data[smg['offset'] + offset:smg['offset'] + offset + size])
               for offset, size in ((0x18c, 16), (0x1bc, 16), (0x1cc, 16), (0x1dc, 16), (0x1ec, 16))}
    references = [cache.reference(struct.unpack_from('<I', raw, field)[0])
                  for raw in records.values() for field in (4, 12)]
    assert all(tag is None or tag['group'] == 'jpt!' for tag in references)
    cache.data.close()
    cache.stream.close()
    cases = (
        ('lunge', 0x0e000607, None), ('lunge_last', 0x0e00060a, None),
        ('primary_0500000a', 0x0500000a, None), ('primary_0c000073', 0x0c000073, None),
        ('second_pair', 0x0c000075, None), ('third_pair', 0x0c000077, None),
        ('absent_fourth_pair_low', 0x0b0005b2, None), ('absent_fourth_pair_high', 0x140005b3, None),
        ('unknown_between', 0x0e000606, None), ('unknown_high', 0x140005b4, None),
        ('signed_unknown_low', 0x80000001, None),
        ('weapon_defaults', 0x0b0005b2, 'weapon_defaults'),
        ('unit_default', 0x140005b4, 'unit_default'),
    )
    with contact.OriginalAudioCpu(image, scratch / 'original-melee.elf', 0x27f, 0x1f80,
                                  [(contact.STATIC, 0x6000), (contact.DYNAMIC, 0x30000)]) as cpu:
        rows = [capture(cpu, image, code, records, seed, *case) for seed, case in enumerate(cases)]
    assert rows[0]['original_local_damage_edge'][2] == 0xe28c0117
    assert rows[5]['original_local_damage_edge'][2] == 0xe28e0119
    assert rows[-2]['exit'] == CHECK_TARGET and rows[-2]['expected_secondary'] == 0xe28d0118
    assert rows[-1]['exit'] == CHECK_PRIMARY and rows[-1]['expected_primary'] == 0xe28c0117
    fixture = scratch / 'damage-reference.json'
    fixture.write_text(json.dumps(rows))
    native, production = installed_source(scratch)
    source = scratch / 'native-melee-damage-reference.cpp'
    source.write_text(native)
    compilers, commands = {}, []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Iinclude', '-Isrc', str(source), '-o', str(binary)]
        subprocess.run(command, cwd=contact.ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        commands.append(command)
        print(compilers[compiler], flush=True)
    assert all(contact.sha((contact.ROOT / path).read_bytes()) == pin for path, pin in sources.items())
    report = dict(passed=True, original_sha256=contact.NEW_PIN, reference_cpu='hardware Linux IA-32',
                  original_range=[START, END, RANGE_PIN], cache_sha256=CACHE_PIN, weapon=smg,
                  weapon_reference_sha256={offset: contact.sha(raw) for offset, raw in records.items()},
                  reference_tags=references, source_pins=sources, compilers=compilers, commands=commands,
                  rows=[{k: v for k, v in row.items() if k not in ('before', 'after', 'banks')}
                        for row in rows],
                  production_bound=True, production=production, local_damage_call=LOCAL_DAMAGE,
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
