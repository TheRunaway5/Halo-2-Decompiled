#!/usr/bin/env python3
"""Lower complete TU1.5 command collection, continuation and input mapping."""
import argparse
import json
import os
from pathlib import Path
from types import SimpleNamespace

import native_frame_misc_replacements as frame_misc
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from generate_physics_live_support_tu15 import generate, sha

# Target collection1AD4F0/1AF490 remains in its separately verified native
# module. All other already compiled descendants remain required-owner calls.
BODY_COUNTS = {
    0x1889d0: 999, 0x1898a0: 429, 0xcae40: 49, 0x188920: 54,
    0x18a920: 213, 0x14bb3c: 76, 0x149e96: 9, 0x193ed6: 22,
    0x23bc5b: 12, 0x21e650: 558, 0x193a4c: 82, 0x21ef20: 51,
}

NATIVE_ADAPTERS = ('149e96', '193ed6', '23bc5b', 'cae40', '21ef20', '14bb3c', '193a4c')


def install_native_input(source):
    includes = [
        '#include "input/native_tu15_command_buttons.hpp"',
        '#include "input/native_tu15_command_input_filter.hpp"',
        '#include "input/native_tu15_input_response_curve.hpp"',
        '#include "input/native_tu15_mapped_input.hpp"',
        '#include "input/native_tu15_player_command.hpp"',
    ]
    for name in NATIVE_ADAPTERS:
        if not frame_misc.admitted(source, name):
            raise ValueError(f'Original TU1.5 input body {name} differs from its native adapter pin')
        includes.append(frame_misc.OWNERS[name]['include'].rstrip())

    replacements = {}
    for name in NATIVE_ADAPTERS:
        found = frame_misc.body(source, name)
        bridge = frame_misc.bridge(name, found).format(reference='unused')
        call = bridge.replace('::bridge(s,[](auto &v){unused(v);}', '::run_native(s', 1)
        if call == bridge:
            raise ValueError(f'Cannot derive native input route {name}')
        call = call.replace(',[](auto &v){', ',\n        [](WorldState &state) { ').replace(
            ',[](auto &v,std::uint32_t target,std::uint32_t site){',
            ',\n        [](WorldState &state, std::uint32_t target, std::uint32_t site) { '
        ).replace('(v);}', '(state); }').replace(
            'dispatch(v,target,site,false);}', 'dispatch(state, target, site, false); }'
        ).replace(
            'dispatch(v,0x1060e0u,0xcaeb8u,true);}', 'dispatch(state, 0x1060e0u, 0xcaeb8u, true); }'
        )
        replacements[name] = call
    replacements['188920'] = (
        'native_tu15_input_response_curve::sample(s, native_integer_multiply, native_single_spill)'
    )
    replacements['1889d0'] = (
        'native_tu15_command_collection::collect(s,\n'
        '        [](WorldState &state, std::uint32_t target, std::uint32_t site) { dispatch(state, target, site, false); },\n'
        '        run_188920, run_18a920, native_single_spill)'
    )
    replacements['1898a0'] = (
        'native_tu15_player_command::build(s,\n'
        '        [](WorldState &state, std::uint32_t target, std::uint32_t site) { dispatch(state, target, site, false); },\n'
        '        native_single_spill, native_read64, native_fpatan)'
    )
    replacements['18a920'] = 'native_tu15_command_input_filter::apply(s, native_single_spill)'
    replacements['21e650'] = (
        'native_tu15_mapped_input::publish(s, run_21ef20,\n'
        '        [](WorldState &state, std::uint32_t target) { return canonical_branch(target, state.image); },\n'
        '        {native_read64, native_single_spill, native_double_spill, native_fpatan, native_fsin, native_fcos})'
    )
    for name, call in replacements.items():
        found = frame_misc.body(source, name)
        if found is None:
            raise ValueError(f'Missing TU1.5 input body {name}')
        source = source[:found.start()] + f'static void run_{name}(WorldState &s) {{\n    {call};\n}}' + source[found.end():]
    return '\n'.join(includes) + '\n' + source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path,
        default=Path('src/input/source_input_collection_tu15_generated.cpp'))
    parser.add_argument('--directory', type=Path, required=True)
    parser.add_argument('--translated-reference', action='store_true',
                        help='Emit the legacy lowering for offline comparison')
    args = parser.parse_args()
    assert sha(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    paired = dict(image='English TU1.5', original_sha256=NEW_PIN,
        entries={f'{entry:08x}': entry for entry in BODY_COUNTS}, body_sites={},
        instruction_map={}, address_map={}, routines=[])
    args.directory.mkdir(parents=True, exist_ok=True)
    repeated = []
    for entry, count in BODY_COUNTS.items():
        body = _trace(code, entry, set(BODY_COUNTS))
        assert len(body.code) == count
        assert body.tail_jumps == ({0x1060e0} if entry == 0xcae40 else set())
        assert all(width in (1, 4) for _, width, _ in body.tables)
        paired['body_sites'][f'{entry:08x}'] = sorted(body.code)
        paired['routines'].append(dict(entry=entry,
            tables=[dict(disc=at, count=n) for at, width, n in body.tables if width == 4],
            byte_tables=[dict(address=at, width=width, count=n, raw_hex=image.read(at, width*n).hex())
                         for at, width, n in body.tables if width == 1]))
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
            if instruction.mnemonic in ('rep movsd', 'rep stosd', 'rep movsb', 'rep stosb'):
                repeated.append(pc)
            listing.append(f'{pc:08x} {instruction.bytes.hex()} {instruction.mnemonic} {instruction.op_str}\n')
        (args.directory / f'{entry:08x}.asm').write_text(''.join(listing))
    correspondence = args.directory / 'bodies.json'
    correspondence.write_text(json.dumps(paired, sort_keys=True, indent=2) + '\n')
    manifest = args.directory / 'generation.json'
    generate(SimpleNamespace(output=args.output, manifest=manifest,
        correspondence=correspondence, additional_entries=Path(__file__)), paired)
    source = args.output.read_text()
    source = source.replace('tools/generate_physics_live_support_tu15.py', 'tools/generate_input_collection_tu15.py')
    source = source.replace('halo2/physics_live_support_tu15.hpp', 'halo2/source_input_collection_tu15.hpp')
    attachment_include = '#include "halo2/source_object_attachment_tu15.hpp"\n'
    if attachment_include not in source:
        source = source.replace('#include "halo2/source_projectile_effect_observer.hpp"\n',
                                '#include "halo2/source_projectile_effect_observer.hpp"\n' + attachment_include, 1)
    source = source.replace('source_run_physics_live_support_tu15', 'source_run_input_collection_tu15')
    source = source.replace('source_physics_live_support_tu15_owns_entry', 'source_input_collection_tu15_owns_entry')
    corrections = []
    for pc in repeated:
        old = f'--s.gp[1];if(s.services.instruction)s.services.instruction(0x{pc:x}u);'
        new = f'--s.gp[1];if(s.gp[1]&&s.services.instruction)s.services.instruction(0x{pc:x}u);'
        assert source.count(old) == 1
        source = source.replace(old, new, 1)
        corrections.append(dict(instruction=pc, old=old, new=new,
            scope='Omit only the terminal zero-count observation event; instruction results/flags/writes are unchanged'))
    temporary = args.output.with_name(args.output.name + '.tmp')
    temporary.write_text(source if args.translated_reference else install_native_input(source))
    os.replace(temporary, args.output)
    report = json.loads(manifest.read_text())
    report['generated_cpp_sha256'] = sha(args.output)
    report['hardware_rep_observer'] = corrections
    manifest.write_text(json.dumps(report, sort_keys=True, indent=2) + '\n')


if __name__ == '__main__':
    main()
