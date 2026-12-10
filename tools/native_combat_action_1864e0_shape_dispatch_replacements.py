"""Stage the positive pair setup and both original shape type calls."""

import re

import native_combat_action_1864e0_contact_controls_replacements as controls
import native_combat_action_1864e0_contact_query_replacements as query
import native_combat_action_1864e0_contact_selection_replacements as selection


ENTRIES = ('1865a3', '1865b0', '1865c1')
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_shape_dispatch.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_shape_dispatch'
ROWS = 'L1865b0'
PAIR = 'L1865c1'
OUTER_INCREMENT = 'L186727'
NARROWPHASE = 'L_native_combat_action_1864e0_186636'
END = rf'^(?:{NARROWPHASE}:|s\.instruction_literal\(0x186636u\);)'
ORIGINAL = (
    re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x1865a3u\);\}'
               rf'[\s\S]+?(?=^{ROWS}:)',re.M),
    re.compile(rf'^{ROWS}:[\s\S]+?(?=^{PAIR}:)',re.M),
    re.compile(rf'^{PAIR}:[\s\S]+?(?=^if\(s\.services\.instruction\)\{{s\.services\.instruction\(0x186636u\);\}})',re.M),
)
PREPARED = (
    re.compile(rf'^{controls.POSITIVE}:[\s\S]+?(?=^{ROWS}:)',re.M),
    re.compile(rf'^{ROWS}:[\s\S]+?(?=^{PAIR}:)',re.M),
    re.compile(rf'^{PAIR}:[\s\S]+?(?={END})',re.M),
)
ORIGINAL_DIGESTS = (
    '01d6bb1f09e0b8c954f05647e694b8ebf1146b6464f3c886b855c4b4de658c37',
    'c3064ff249ab4a525834cece7cba596011f00af59d71ba5d756847d28f744877',
    '4eefbe7dc13e96c0912fdb6c931d650c9b955107df881a0d86715a3b85795e6c',
)
PREPARED_DIGESTS = (
    'a569548fc52d11dd0358c721ba004e70d51c5649171af8a9c9a0467e8bce88a0',
    '00628761ea9b835dfa0e9f68b716678e92c915ef9bd92318ecb37a68b86e2c6c',
    'ee997bce3d165b2d3b4e85601f068e6b1050d56d1d63253ceab9c5c2ece9ad9b',
)


def references(canonical):
    owner = query.function(canonical, 'run_' + query.OWNER)
    matches = [pattern.search(owner) for pattern in ORIGINAL]
    if (query.digest(owner) != query.CANONICAL or not all(matches) or
            tuple(query.digest(match[0]) for match in matches) != ORIGINAL_DIGESTS):
        raise ValueError('Canonical Combat Action 1864E0 shape dispatch changed')
    values = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', query.function(canonical,'selected')))
    if any(values.get(value) != value for match in matches for value in query.SELECTED.findall(match[0])):
        raise ValueError('1864E0 shape dispatch TU1.5 operands changed')
    output = tuple(query.SELECTED.sub(r'\1',query.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',match[0]))
                   for match in matches)
    if tuple(map(query.digest,output)) != PREPARED_DIGESTS:
        raise ValueError('Prepared Combat Action 1864E0 shape dispatch changed')
    return (f'{controls.POSITIVE}: '+output[0],*output[1:])


def bound_stages(initial,rows,pair):
    pair = pair.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    pair = pair.replace('s.flags.shift(s.reg(0,4,0),0x5u,4)',
                        f'{query.DETAIL}::shift_five<false>(s,s.reg(0,4,0))')
    return (f'{controls.POSITIVE}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::start_rows(s);\n'
            f'        goto {ROWS};\n'
            '    }\n'+initial.removeprefix(f'{controls.POSITIVE}: '),
            f'{ROWS}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        if ({DETAIL}::has_other_rows(s)) goto {PAIR};\n'
            f'        goto {OUTER_INCREMENT};\n'
            '    }\n'+rows.removeprefix(f'{ROWS}: '),
            f'{PAIR}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::prepare_pair(s, dispatch);\n'
            f'        goto {NARROWPHASE};\n'
            '    }\n'+pair.removeprefix(f'{PAIR}: '))


def install(canonical, output):
    retained = references(canonical)
    owner = query.function(output, 'run_' + query.OWNER)
    spans = [pattern.search(owner) for pattern in PREPARED]
    if not all(spans) or output.count(owner) != 1:
        raise ValueError('Prepared Combat Action 1864E0 shape dispatch continuation changed')
    after = owner[spans[-1].end():]
    bound = bound_stages(*retained)
    actual = tuple(span[0] for span in spans)
    if actual == bound and output.count(INCLUDE) == 1:
        if not after.startswith(f'{NARROWPHASE}: '+selection.CALLER):
            from native_combat_action_1864e0_agent_call_replacements import BOUND
            if not after.startswith(BOUND):
                raise ValueError('Prepared Combat Action 1864E0 shape agent continuation changed')
        return output, list(ENTRIES)
    if actual != retained or not after.startswith(selection.CALLER) or INCLUDE in output or NARROWPHASE in owner:
        raise ValueError('Prepared Combat Action 1864E0 retained shape dispatch changed')
    new_owner = owner[:spans[0].start()] + ''.join(bound) + f'{NARROWPHASE}: ' + owner[spans[-1].end():]
    return INCLUDE + output.replace(owner,new_owner,1), list(ENTRIES)
