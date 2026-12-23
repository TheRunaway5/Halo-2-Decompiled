#!/usr/bin/env python3
"""Compare TU1.5 timed action updates to the authenticated LiveSupport bodies."""
from pathlib import Path
import re

import native_frame_misc_replacements as binding
import native_frame_update_actions as actions
import native_tu15_sse_test_oracle as sse
from validate_native_update_common_tu15 import ROOT, literal, run_validation


SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_update_actions_tests.cpp'
REGISTER_PAIRS = {'e9e50': 44, 'bb3e0': 46, '2e81e0': 53, '10eab0': 20, 'ff820': 4, 'bb910': 0,
                  '18c5b0': 28,
                  '1cd7f0': 6,
                  'c0270': 13,
                  '1343e0': 0, '134510': 1, '1dbbd0': 0, '1ce7b0': 0,
                  '2e5a50': 0, '2e5af0': 2,
                  '105010': 0,
                  '1d65a0': 34,
                  '1d9410': 1,
                  '148e20': 26,
                  '1f2280': 0,
                  '156840': 15,
                  '1d2940': 3,
                  '157920': 19,
                  '1d1f30': 0,
                  '1e16e0': 0,
                  'c48e0': 26,
                  'c2cb0': 9,
                  'c2b30': 3,
                  'baf10': 38,
                  'fc040': 0,
                  '16bc80': 6, '1f8080': 18,
                  '100d40': 2,
                  '1578a0': 0,
                  '157d70': 1,
                  '153e10': 10,
                  '118480': 5,
                  '101330': 6,
                  'b96b0': 4,
                  '17b580': 41,
                  '17aae0': 4, '17aba0': 29, '17adf0': 1,
                  '22c7f0': 2,
                  '1dfa80': 4,
                  '1df6b0': 1,
                  '1d7c00': 0,
                  '1df640': 0,
                  'd91d0': 13,
                  'd94e0': 12,
                  'd9a30': 10,
                  '1e2980': 5,
                  '314b20': 5,
                  '170b40': 2, 'e7590': 5, 'fcb00': 51, '170930': 1, '31e760': 4,
                  'f0550': 1, '1cf190': 0, 'fa8c0': 6}


def event_arithmetic(text, image, sites, name):
    # Check the instruction, stack displacement and scale address in the
    # TU1.5 image before forcing m32 operands in the independent oracle.
    encodings = {'17ab86': 'd805c8a04600', '17ab8c': 'd80d60a14600',
                 '17ab93': 'd84c2404', '17ab97': 'd8442408',
                 '17ac2e': 'd805c8a04600', '17ac34': 'd80d60a14600',
                 '17ac47': 'd84c2428'}

    def replace(match):
        pc, op, read = match.groups()
        code = bytes.fromhex(encodings[pc])
        if (image.read(int(pc, 16), len(code)) != code or pc in sites or
                (op == 'mul') != bool(code[1] & 8)):
            raise ValueError(f'Changed TU1.5 extended operand at {pc}')
        sites[pc] = code.hex()
        return (match[0].split(' s.fp.st', 1)[0] + ' {const auto word=' + read +
                '; auto &st=s.fp.st(0); asm volatile("fldt %0; f' + op +
                's %1; fstpt %0" : "+m"(st) : "m"(word) : "st");}')

    text, hits = re.subn(r'instruction\(0x([a-f0-9]+)u\);\} s\.fp\.st\(0\)=(mul|add)\(s\.fp\.st\(0\),'
                         r'ext\(f\((r\(s\.memory,.*?,4\))\)\)\);', replace, text)
    if hits != (4 if name == '17aae0' else 3):
        raise ValueError(f'Changed TU1.5 event arithmetic {name}')
    return text


def mass_arithmetic(text, image, sites, name):
    encodings = {'2e5a68': 'd84c2408', '2e5a6c': 'd800', '2e5a83': 'd84c2408', '2e5a87': 'd84014',
                 '2e5aa0': 'd84c2408', '2e5aa4': 'd84028', '2e5ab2': 'd809', '2e5ab4': 'd84904',
                 '2e5ab7': 'd86804', '2e5ac4': 'd84908', '2e5ac7': 'd84904', '2e5aca': 'd86818',
                 '2e5ad7': 'd809', '2e5ad9': 'd84908', '2e5adc': 'd86820',
                 '2e5b49': 'd8440704', '2e5b6b': 'd80407', '2e5bba': 'd8742414'}

    def replace(match):
        pc, read = match.groups()
        code = bytes.fromhex(encodings[pc])
        if image.read(int(pc, 16), len(code)) != code or pc in sites:
            raise ValueError(f'Changed TU1.5 mass operand at {pc}')
        sites[pc] = code.hex()
        op = {0: 'fadds', 1: 'fmuls', 5: 'fsubrs', 6: 'fdivs'}[(code[1] >> 3) & 7]
        return (match[0].split(' s.fp.st', 1)[0] + ' {const auto word=' + read +
                '; auto &st=s.fp.st(0); asm volatile("fldt %0; ' + op +
                ' %1; fstpt %0" : "+m"(st) : "m"(word) : "st");}')

    text, count = re.subn(r'instruction\(0x([0-9a-f]+)u\);\} s\.fp\.st\(0\)=[^;\n]+?'
                          r'(r\(s\.memory,[^;\n]+?,4\))[^;\n]*;', replace, text)
    if count != (15 if name == '2e5a50' else 3):
        raise ValueError(f'Changed TU1.5 mass arithmetic {name}')
    return text


def memory_arithmetic(text, image, sites, count):
    # Confirm the XBE destination, base register and displacement and force
    # that operand order even when both inputs carry NaN payloads.
    def replace(match):
        pc, dest, op, operand, disp, base = match.groups()
        offset = int(disp, 16)
        prefix = bytes.fromhex('f30f58' if op == 'add' else 'f30f59')
        if base is None:
            encoded = prefix + bytes([int(dest) << 3 | 5]) + offset.to_bytes(4, 'little')
        else:
            base = int(base)
            width = 0 if offset == 0 and base != 5 else 1 if offset < 128 else 4
            modrm = {0: 0, 1: 0x40, 4: 0x80}[width] | int(dest) << 3 | base
            sib = bytes([0x24]) if base == 4 else b''
            encoded = prefix + bytes([modrm]) + sib + offset.to_bytes(width, 'little')
        if image.read(int(pc, 16), len(encoded)) != encoded or pc in sites:
            raise ValueError(f'TU1.5 memory operand changed at {pc}')
        sites[pc] = encoded.hex()
        return (match[0].split(' s.xmm', 1)[0] +
                f' {{ const float rhs = {operand}; asm volatile("{op}ss %1,%0" : "+x"(s.xmm[{dest}]) : "m"(rhs)); }}')
    changed, found = re.subn(
        r'instruction\(0x([0-9a-f]+)u\);\} s.xmm\[(\d)\]=_mm_(add|mul)_ss\(s.xmm\[\2\],'
        r'_mm_set_ss\((f\(r\(s.memory,\(0x([0-9a-f]+)u(?:\+s.gp\[(\d)\])?\),4\)\))\)\);',
        replace, text)
    if found != count:
        raise ValueError('TU1.5 memory arithmetic count changed')
    return changed


def packed_stack(text, image, sites, dest=1, expected=2):
    def replace(match):
        pc, op, operand, disp = match.groups()
        encoded = bytes([0x0f, 0x59 if op == 'mul' else 0x5c, 0x44 | dest << 3, 0x24, int(disp, 16)])
        if image.read(int(pc, 16), len(encoded)) != encoded or pc in sites:
            raise ValueError(f'TU1.5 packed stack operand changed at {pc}')
        sites[pc] = encoded.hex()
        return (match[0].split(' s.xmm', 1)[0] +
                f' {{ const auto rhs = {operand}; asm volatile("{op}ps %1,%0" : "+x"(s.xmm[{dest}]) : "x"(rhs)); }}')
    changed, count = re.subn(
        rf'instruction\(0x([0-9a-f]+)u\);\}} s.xmm\[{dest}\]=_mm_(mul|sub)_ps\(s.xmm\[{dest}\],'
        r'(v\(s.memory,\(0x([0-9a-f]+)u\+s.gp\[4\]\)\))\);', replace, text)
    if count != expected:
        raise ValueError('TU1.5 packed stack arithmetic count changed')
    return changed


def sources(group):
    if group == 'channel_stopped':
        return (ROOT / 'src/campaign/ai/source_ai_actor_tu15_generated.cpp',)
    if group in ('attachment_service', 'impact_event_service', 'proximity_service'):
        return (SOURCE, ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp')
    if group == 'collector_service':
        return (SOURCE, ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',
                ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp')
    if group in ('command_state', 'command_item'):
        return (SOURCE, ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp')
    if group in ('combat_fields', 'combat_contact', 'combat_event', 'combat_priority', 'combat_spin', 'combat_direction', 'combat_feedback'):
        return (ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp',)
    if group == 'collector_release':
        return (ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp',
                ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp')
    if group == 'graph_fallback':
        return (ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp',
                ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',
                SOURCE)
    if group in ('effect_motion', 'effect_records', 'effect_binding', 'effect_rotation', 'constraint_axes', 'constraint_frames', 'point_response', 'effect_impulse'):
        return (ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',)
    if group == 'unit_lifecycle':
        return (ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp',
                ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp')
    return (SOURCE,)


def fixtures(work, image, sites, group=None):
    if group == 'channel_stopped':
        import hashlib
        if hashlib.sha256(image.read(0xe8d50, 39)).hexdigest() != (
                'f103f97e589a1cb1e88160cabfed3d79e56c0150b848987ade75de39d4e8ed25'):
            raise ValueError('TU1.5 channel predicate changed')
    paths = sources(group)
    source = paths[0].read_text()
    code = []
    if not group or group == 'constraint_axes':
        estimate = re.search(r'^std::uint32_t source_estimate\(WorldState .*?\n\}', source, re.M | re.S)[0]
        code.append(estimate.replace('source_estimate(', 'original_estimate('))
    entries = actions.services(group) if group else actions.core_owners()
    if entries.keys() & {'c0270', 'f68c0'}:
        code.append(re.search(r'^std::uint64_t native_read64\(.*?\n\}', source, re.M | re.S)[0])
    if entries.keys() & {'e7590', '1d34e0', 'd94e0', '1d73d0', '1dec80', '1dfa80', '185020', 'cf5a0', '134510'}:
        code.append(re.search(r'^std::uint32_t canonical_branch\([^\n]+', source, re.M)[0])
    if entries.keys() & {'1dfa80', '17aba0', '100d40', '157920', '148e20'}:
        for fn in ('native_fsin', 'native_fcos'):
            code.append(re.search(r'^long double ' + fn + r'\(.*?\n\}', source, re.M | re.S)[0])
    if '17aba0' in entries:
        # LiveState inherits the ordinary world and adds the extended
        # unordered compare. Bind its actual implementation to the same
        # stack and flags used by the harness.
        comparison = re.search(r'^    void unordered_compare_and_pop\(long double other\) \{.*?\n    \}',
                               source, re.M | re.S)[0]
        code.append(comparison.replace('(long double other) {',
                    '(WorldState &state, long double other) { auto &fp=state.fp; auto &flags=state.flags;'))
    copies = [(name, entry, i) for name, entry in entries.items()
              for i, _ in enumerate(binding.alternatives(entry['unit']))]
    arithmetic = {}
    for name, entry, index in copies:
        source = paths[index].read_text() if len(paths) > 1 else source
        owned = binding.body(source, name)
        if binding.OWNERS[name] != entry or not binding.admitted(source, name):
            raise ValueError(f'Missing action binding {name}')
        for changed in ('', owned[0].replace('s.', 'v.', 1)):
            if binding.admitted(source.replace(owned[0], changed), name):
                raise ValueError(f'Accepted changed action {name}')
        installed, names = binding.install(source, source, [name])
        candidate = binding.body(installed, name, complete_cfg=True)[0]
        replay = binding.reference(name, owned)
        if names != [name] or replay not in installed or binding.prefix(name, owned) not in candidate:
            raise ValueError(f'Incomplete action binding {name}')
        suffix = f'_copy{index}' if index else ''
        code.append(f'namespace owner_{name}{suffix} {{')
        if 'native_fpatan(' in owned[0]:
            code.append(re.search(r'^long double native_fpatan\(.*?\n\}', source, re.M | re.S)[0])
        if 'native_single_spill(' in owned[0]:
            code.append(re.search(r'^std::uint32_t native_single_spill\(.*?\n\}', source, re.M | re.S)[0])
        for target in binding.children(name, owned, 'direct'):
            if binding.admitted(source.replace(binding.body(source, target)[0], ''), name):
                raise ValueError(f'Missing action child {target} admitted')
            code.append(f'void run_{target}(WorldState &s){{action_child(s,0x{target}u);}}')
        original = owned[0]
        if entry.get('selected_identity'):
            # Admission authenticated every selector (including child addresses).
            # The differential fixture supplies only the TU1.5 image.
            changed = source.replace(f'case 0x{name}u:return 0x{name}u;', '', 1)
            if binding.admitted(changed, name):
                raise ValueError(f'Accepted changed selector for action {name}')
            def resolve(text):
                return re.sub(r'selected\((0x[a-f0-9]+u),s\.image\)', r'\1', text)
            original, replay, candidate = map(resolve, (original, replay, candidate))
        if '17aba0' in entries:
            original, replay, candidate = (body.replace('s.unordered_compare_and_pop(', 'unordered_compare_and_pop(s,')
                                           for body in (original, replay, candidate))
        code.append(replay)
        if name in REGISTER_PAIRS:
            # Authenticate both compiled copies independently. They must
            # consume the same original bytes at the same addresses.
            local_sites = {}
            original = sse.original_arithmetic(original, image, local_sites, REGISTER_PAIRS[name])
            if name in ('2e5a50', '2e5af0'):
                original = mass_arithmetic(original, image, local_sites, name)
            if name in ('17aae0', '17aba0'):
                original = event_arithmetic(original, image, local_sites, name)
            if name == '2e81e0':
                original = packed_stack(original, image, local_sites)
            elif name == '2e5af0':
                original = packed_stack(original, image, local_sites, dest=0)
            elif name in ('31e760', '314b20', '1d65a0', '1d9410'):
                original = memory_arithmetic(original, image, local_sites, 0)
            else:
                original = memory_arithmetic(original, image, local_sites, sum(actions.SCALARS[name]) - REGISTER_PAIRS[name])
            if index:
                if local_sites != arithmetic[name]:
                    raise ValueError(f'Changed TU1.5 arithmetic across copies of {name}')
            else:
                if sites.keys() & local_sites.keys():
                    raise ValueError(f'Repeated TU1.5 arithmetic site in {name}')
                arithmetic[name] = local_sites
                sites.update(local_sites)
        if name == 'c0270':
            from native_factory_model_queries_replacements import color_fallback
            # Compare the retained entry (including the old empty-bank
            # fast return) independently of the raw TU1.5 implementation.
            code.extend(('namespace fallback {', color_fallback(literal(original)), '}'))
        candidate = literal(candidate).replace('static void run_', 'static bool run_', 1).replace('return;', 'return true;')
        if entry['continuations']:
            candidate = candidate.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        else:
            candidate = candidate.replace('==0)return true;', '==0)return true;else return false;')
        if name in binding.children(name, owned, 'direct'):
            # A recursive entry can decline after a callback activates
            # instruction tracing. Mirror the real bridge's slow path.
            for state in ('s', 'v'):
                call = f'run_{name}({state})'
                candidate = candidate.replace(call + ';', f'if(!{call})original::{call};')
        code.extend(('namespace original {', original, '}', 'namespace candidate {', candidate, '}', '}'))
    if group == 'combat_spin':
        # This kernel has a second owner with literal instruction tracing
        # and no x87 C1 publication at the three single-precision stores.
        import hashlib
        import native_projectile_constructor_replacements as constructor
        support = SOURCE.read_text()
        original = constructor.function(support, '100d40')
        if hashlib.sha256(original.encode()).hexdigest() != constructor.PINS['100d40'][0]:
            raise ValueError('Changed LiveSupport angular motion body')
        motion_sites = {}
        original = sse.original_arithmetic(original, image, motion_sites, 2)
        original = memory_arithmetic(original, image, motion_sites, 1)
        if motion_sites != arithmetic['100d40']:
            raise ValueError('Angular motion multiplications do not match both callers')
        code.append('namespace support_motion {')
        for fn in ('native_fsin', 'native_fcos'):
            code.append(re.search(r'^long double ' + fn + r'\(.*?\n\}', support, re.M | re.S)[0])
        code.extend((literal(original), 'bool candidate(WorldState &s) {',
                     '    halo2::native_tu15_projectile_constructor::angular_motion(s, native_fsin, native_fcos);',
                     '    return true;', '}', '}'))
    (work / ((group or 'update_actions') + '.inc')).write_text('\n'.join(code))


if __name__ == '__main__':
    headers = [ROOT / 'src' / owner['include'].split('"')[1] for owner in actions.core_owners().values()]
    run_validation(__doc__, TEST, fixtures, (SOURCE, Path(actions.__file__), Path(__file__), *headers,
                                             ROOT / 'src/physics/runtime/native_tu15_update_estimates.hpp',
                                             ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp'))
