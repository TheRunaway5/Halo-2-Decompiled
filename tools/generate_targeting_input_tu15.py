#!/usr/bin/env python3
"""Lower the complete TU1.5 local weapon-target producer and position helper."""
import argparse
import json
import os
from pathlib import Path
from types import SimpleNamespace

import native_frame_misc_replacements as frame_misc
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from generate_physics_live_support_tu15 import generate, sha


ENTRIES = (0x1ad4f0, 0x1af490)
BODY_INSTRUCTIONS = (208, 129)


def install_native_targeting(source):
    dispatch_child = (
        '[](WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {\n'
        '            dispatch(state, target, site, tail);\n'
        '        }'
    )
    calls = {
        '1ad4f0': (
            'native_targeting_input_update_detail::run_native(s,\n'
            f'        {dispatch_child}, run_1af490)'
        ),
        '1af490': (
            'native_biped_targeting_velocity_detail::run_native(s,\n'
            f'        {dispatch_child})'
        ),
    }
    includes = []
    replacements = []
    for name, call in calls.items():
        if not frame_misc.admitted(source, name):
            raise ValueError(f'Original TU1.5 targeting body {name} differs from its native adapter pin')
        found = frame_misc.body(source, name)
        includes.append(frame_misc.OWNERS[name]['include'])
        replacements.append((found, f'static void run_{name}(WorldState &s) {{\n    {call};\n}}'))
    for found, body in sorted(replacements, key=lambda replacement: replacement[0].start(), reverse=True):
        source = source[:found.start()] + body + source[found.end():]
    return ''.join(includes) + source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path,
        default=Path('src/gameplay/units/source_targeting_input_tu15_generated.cpp'))
    parser.add_argument('--directory', type=Path, required=True)
    parser.add_argument('--translated-reference', action='store_true',
                        help='Emit the original lowering for offline comparison')
    args = parser.parse_args()
    assert sha(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    paired = dict(image='English TU1.5', original_sha256=NEW_PIN,
        entries={f'{entry:08x}': entry for entry in ENTRIES}, body_sites={},
        instruction_map={}, address_map={}, routines=[])
    args.directory.mkdir(parents=True, exist_ok=True)
    for entry, count in zip(ENTRIES, BODY_INSTRUCTIONS):
        body = _trace(code, entry, set(ENTRIES))
        assert len(body.code) == count and not body.tables and not body.tail_jumps
        paired['body_sites'][f'{entry:08x}'] = sorted(body.code)
        paired['routines'].append(dict(entry=entry, tables=[], byte_tables=[]))
        listing = []
        for pc in sorted(body.code):
            instruction = code.at(pc)
            assert image.read(pc, instruction.size) == bytes(instruction.bytes)
            paired['instruction_map'][f'{pc:08x}'] = pc
            for at in (pc, pc + instruction.size):
                paired['address_map'][f'{at:08x}'] = at
            for operand in instruction.operands:
                if operand.type in (2, 3):
                    at = (operand.imm if operand.type == 2 else operand.mem.disp) & 0xffffffff
                    paired['address_map'][f'{at:08x}'] = at
            listing.append(f'{pc:08x} {instruction.bytes.hex()} {instruction.mnemonic} {instruction.op_str}\n')
        (args.directory / f'{entry:08x}.asm').write_text(''.join(listing))
    correspondence = args.directory / 'bodies.json'
    correspondence.write_text(json.dumps(paired, sort_keys=True, indent=2) + '\n')
    manifest = args.directory / 'generation.json'
    generate(SimpleNamespace(output=args.output, manifest=manifest,
        correspondence=correspondence, additional_entries=Path(__file__)), paired)
    source = args.output.read_text()
    source = source.replace('tools/generate_physics_live_support_tu15.py', 'tools/generate_targeting_input_tu15.py')
    source = source.replace('halo2/physics_live_support_tu15.hpp', 'halo2/source_targeting_input_tu15.hpp')
    source = source.replace('source_run_physics_live_support_tu15', 'source_run_targeting_input_tu15')
    source = source.replace('source_physics_live_support_tu15_owns_entry', 'source_targeting_input_tu15_owns_entry')
    source = source.replace(
        '#include "halo2/source_projectile_effect_observer.hpp"\nnamespace halo2 {',
        '#include "halo2/source_projectile_effect_observer.hpp"\n'
        '#include "halo2/source_object_attachment_tu15.hpp"\nnamespace halo2 {',
        1,
    )
    if not args.translated_reference:
        source = install_native_targeting(source)
    temporary = args.output.with_name(args.output.name + '.tmp')
    temporary.write_text(source)
    os.replace(temporary, args.output)
    report = json.loads(manifest.read_text())
    report['generated_cpp_sha256'] = sha(args.output)
    manifest.write_text(json.dumps(report, sort_keys=True, indent=2) + '\n')


if __name__ == '__main__':
    main()
