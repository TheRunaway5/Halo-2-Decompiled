"""Bind pair contact-buffer release and both original shape-loop advances."""

import re

import native_combat_action_1864e0_contact_controls_replacements as controls
import native_combat_action_1864e0_contact_query_replacements as query
import native_combat_action_1864e0_contact_selection_replacements as selection
import native_combat_action_1864e0_shape_dispatch_replacements as shape


ENTRIES = ('1866c6', '186727')
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_pair_cleanup.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_pair_cleanup'
PAIR_DONE = selection.SUCCESSOR
FIRST_ADVANCE = shape.OUTER_INCREMENT
SPAN = re.compile(rf'^{PAIR_DONE}:[\s\S]*?(?=^{controls.RESTORE}:)', re.M)
CANONICAL = '853688bec26e31244f8e978ba1744215586eb5151d9d1ab4f21085f2a9fc9d0a'
PREPARED = '8d6c02cffe2555e42380fdeaafb33917db9c613d6f6c3260bb2ca7328a739375'
ORIGINAL_SITES = (
    '1866c6', '1866ca', '1866cc', '1866d4', '1866d6', '1866dc', '1866de', '1866e3', '1866e6',
    '1866e8', '1866eb', '1866ec', '1866ed', '1866f0', '1866f4', '1866f8', '1866fc', '1866ff',
    '186702', '186703', '186705', '186707', '186709', '18670d', '186711', '186719', '18671d', '186723',
    '186727', '18672b', '18672f', '186732', '186733', '186737', '18673a', '18673e',
)


def reference(canonical):
    owner = query.function(canonical, 'run_' + query.OWNER)
    span = SPAN.search(owner)
    if query.digest(owner) != query.CANONICAL or not span or query.digest(span[0]) != CANONICAL:
        raise ValueError('Canonical Combat Action pair cleanup changed')
    operands = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', query.function(canonical, 'selected')))
    if any(operands.get(word) != word for word in query.SELECTED.findall(span[0])):
        raise ValueError('Combat Action pair cleanup TU1.5 operand selection changed')
    result = query.SELECTED.sub(r'\1', query.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', span[0]))
    if query.digest(result) != PREPARED or tuple(query.CALLBACK.findall(result)) != ORIGINAL_SITES:
        raise ValueError('Prepared Combat Action pair cleanup changed')
    return result


def bound_stage(retained):
    pair, outer = retained.split(f'{FIRST_ADVANCE}: ', 1)
    pair = pair.removeprefix(f'{PAIR_DONE}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    pair = pair.replace('s.flags.shift(s.reg(0,4,0),0x4u,4)',
                        'halo2::native_e82a0_effect_attachment::index_shift<4>(s.flags,s.reg(0,4,0))')
    return (f'{PAIR_DONE}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        if ({DETAIL}::finish_pair(s, dispatch)) goto {shape.PAIR};\n'
            f'        goto {FIRST_ADVANCE};\n'
            '    }\n' + pair
            + f'{FIRST_ADVANCE}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        if ({DETAIL}::advance_first_shape(s)) goto {shape.ROWS};\n'
            f'        goto {controls.RESTORE};\n'
            '    }\n' + outer)


def install(canonical, output):
    retained = reference(canonical)
    bound = bound_stage(retained)
    owner = query.function(output, 'run_' + query.OWNER)
    span = SPAN.search(owner)
    head, restore = controls.bound_stages(*controls.references(canonical))
    before = selection.bound_stage(selection.reference(canonical))
    if (output.count(owner) != 1 or not span or not owner[:span.start()].endswith(before)
            or not owner[span.end():].startswith(restore)):
        raise ValueError('Prepared Combat Action pair cleanup entry or exit changed')
    if span[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if span[0] != retained or INCLUDE in output:
        raise ValueError('Prepared Combat Action pair cleanup reference changed')
    return INCLUDE + output.replace(owner, owner[:span.start()] + bound + owner[span.end():], 1), list(ENTRIES)
