"""Bind E82A0 result stores, the early return, and the orientation call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'Le8787'
JOIN = 'L_native_e82a0_e87fe'
ENTRIES = ('e8787',)
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_result_publication.hpp"\n'
DETAIL = 'halo2::native_e82a0_result_publication'
SPAN = re.compile(
    rf'^{ENTRY}:[\s\S]*?(?=^(?:{JOIN}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0xe87feu\);|'
    r's\.instruction_literal\(0xe87feu\);))', re.M,
)
CANONICAL_SHA = '29fab0c80bab2b387c1afed7c9f7be0b9ba301240f4f1100bf3b776ebe249ae6'
PREPARED_SHA = '6c940d86a31e9efe5466c44c3268034ce3685a9c372b616c6061cadd6d2da3db'
SITES = ('e8787', 'e878e', 'e8791', 'e8792', 'e8795', 'e879a', 'e879c', 'e87a4', 'e87a5',
         'e87aa', 'e87ae', 'e87af', 'e87b0', 'e87b1', 'e87b7', 'e87ba', 'e87c0', 'e87c4',
         'e87c7', 'e87cc', 'e87ce', 'e87d1', 'e87d8', 'e87dd', 'e87df', 'e87e2', 'e87e6',
         'e87e9', 'e87ed', 'e87f1', 'e87f5', 'e87f9')
CALLS = (('e87f9', '11fa50', 'e87fe'),)
NEXT = 's.instruction_literal(0xe87feu); s.set(2,r(s.memory,(0x18u+s.gp[4]),4),4,0);\n'


def prepare(raw):
    if digest(raw) != CANONICAL_SHA:
        raise ValueError('Canonical E8787 result publication changed')
    normalized = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                        ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw))
    if digest(normalized) != PREPARED_SHA or tuple(CALLBACK.findall(normalized)) != SITES:
        raise ValueError('Prepared E8787 result publication changed')
    return normalized


def binding(reference):
    rollback = reference.removeprefix(f'{ENTRY}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    rollback = rollback.replace('_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss(')
    rollback = rollback.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    return (f'{ENTRY}:\n'
            f'    if ({DETAIL}::enabled(s)) {{\n'
            f'        const auto exit = {DETAIL}::run(s,\n'
            '            [](WorldState& child) { dispatch(child, 0x11fa50u, 0xe87f9u, false); });\n'
            f'        if (exit == {DETAIL}::Exit::returned) return;\n'
            f'        goto {JOIN};\n'
            '    }\n' + rollback)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1
            or owner.count(f'\n{ENTRY}:') != 1):
        raise ValueError('E8787 result publication owner changed')
    reference = prepare(original[0])
    bound = binding(reference)
    after = owner[current.end():]
    if (current[0] == bound and output.count(INCLUDE) == 1
            and after.startswith((f'{JOIN}: {NEXT}', f'{JOIN}:\n'))):
        return output, list(ENTRIES)
    if current[0] != reference or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('E8787 result publication or legacy continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + f'{JOIN}: ' + after, 1), list(ENTRIES)
