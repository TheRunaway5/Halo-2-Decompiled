"""Bind E8110's choice of genuine E82A0 and E8900 calls."""

import re

import native_combat_action_melee_admission_e8110_replacements as admission
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e8187'
INGRESS = admission.JOIN
JOIN = 'L_native_e8110_e8202'
REJECTED = 'Le828a'
INCLUDE = '#include "gameplay/units/native_tu15_combat_action_melee_queries.hpp"\n'
DETAIL = 'halo2::native_combat_action_melee_queries'
ORIGINAL = 'a5f1a103beb06c64b24771c6c2275ba2e8266625fb577382f1121225fc8dacd1'
PREPARED = '15748f1934582618616098a68610ddd4b9665c00fd347fd1d978aebe92c698c0'
PREPARED_GROUPED = '4899c2580ba1f2fb05f1430cb23e29a26f32f25605c6ce9ff4328ff92c03bd18'
SPAN = re.compile(rf'^{INGRESS}:[\s\S]*?(?=^(?:{JOIN}:|if\(s\.services\.instruction\)\{{s\.services\.instruction'
                  r'\(0xe8202u\);|s\.instruction_literal\(0xe8202u\);))', re.M)
SITES = ('e8187', 'e818c', 'e818e', 'e8192', 'e8193', 'e8199', 'e819a', 'e819b', 'e819d', 'e81a2',
         'e81a4', 'e81a8', 'e81ad', 'e81af', 'e81b5', 'e81b6', 'e81ba', 'e81bc', 'e81bd', 'e81be',
         'e81c1', 'e81c4', 'e81ca', 'e81ce', 'e81cf', 'e81d0', 'e81d1', 'e81d3', 'e81d8', 'e81dc',
         'e81dd', 'e81de', 'e81e2', 'e81e3', 'e81e5', 'e81ea', 'e81ec', 'e81f0', 'e81f5', 'e81f9', 'e81fd')
NEXT = 's.instruction_literal(0xe8202u); s.set(1,r(s.memory,(0x2cu+s.gp[4]),1),1,0);\n'


def prepare(canonical):
    admission.prepare(canonical)
    owner = function(canonical, 'run_e8110')
    original = SPAN.search(owner)
    if not original or digest(original[0]) != ORIGINAL:
        raise ValueError('Canonical E8187 Combat Action child selection changed')
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                  ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0]))


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES
            or reference.count(f'goto {REJECTED};') != 1 or reference.count('s.pop();s.gp[4]+=8u;return;') != 1):
        raise ValueError('Prepared E8187 Combat Action child selection changed')
    return (f'{INGRESS}:\n'
            f'    switch ({DETAIL}::run(s, run_e82a0, run_e8900)) {{\n'
            f'    case {DETAIL}::Continuation::original: break;\n'
            f'    case {DETAIL}::Continuation::compare: goto {JOIN};\n'
            f'    case {DETAIL}::Continuation::rejected: goto {REJECTED};\n'
            f'    case {DETAIL}::Continuation::returned: return;\n'
            '    }\n'
            + reference.removeprefix(f'{INGRESS}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    reference = prepare(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_e8110')
    current = SPAN.search(owner)
    if (not current or output.count(owner) != 1 or owner.count(f'\n{INGRESS}:') != 1
            or owner.count(f'\n{REJECTED}:') != 1):
        raise ValueError('Prepared E8187 Combat Action child selection owner changed')
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        if after.startswith((f'{JOIN}: ' + NEXT, f'{JOIN}:\n')):
            return output, [ENTRY]
    if digest(current[0]) not in (PREPARED, PREPARED_GROUPED) or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('Prepared E8187 child selection or its original successor changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + f'{JOIN}: ' + after, 1), [ENTRY]
