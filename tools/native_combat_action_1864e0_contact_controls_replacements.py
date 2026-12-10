"""Bind 1864E0's initial fraction/count gate and floating-point restore."""

import re

from native_combat_action_1864e0_contact_query_replacements import (
    CALLBACK, CANONICAL, CHILD, CHILD_SITE, ORIGINAL_CALLBACK, OWNER, SELECTED, digest, function,
)


ENTRIES = ('18657d', '186744')
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_contact_controls.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_contact_controls'
POST_CALL = 'L_native_combat_action_1864e0_18657d'
POSITIVE = 'L_native_combat_action_1864e0_1865a3'
RESTORE = 'L186744'
EPILOGUE = 'L186770'
CALLER = f'{CHILD}: {CHILD_SITE}\n'
NEXT = 's.instruction_literal(0x1865a3u); w(s.memory,s.observe,0x1865a3u,(0x1cu+s.gp[4]),4,s.reg(1,4,0));'
ORIGINAL_HEAD = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x18657du\);\}'
                           r'[\s\S]+?(?=^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x1865a3u\);\})',re.M)
HEAD = re.compile(rf'^(?:{POST_CALL}:|s\.instruction_literal\(0x18657du\);)[\s\S]+?'
                  rf'(?=^(?:{POSITIVE}:\n|(?:{POSITIVE}: )?s\.instruction_literal\(0x1865a3u\);))',re.M)
TAIL = re.compile(rf'^{RESTORE}:[\s\S]+?(?=^{EPILOGUE}:)',re.M)


def references(canonical):
    owner = function(canonical, 'run_' + OWNER)
    head, tail = ORIGINAL_HEAD.search(owner), TAIL.search(owner)
    if (not head or not tail or digest(owner) != CANONICAL or
            digest(head[0]) != '79d4138bb3f61c1b1eaa4f19dc66042a3ab13fd6f905aefedeabcce73630e730' or
            digest(tail[0]) != 'fb434d83742b771e2557ead8e157050798ccaf11aa82dbbd81601a248104d2c6'):
        raise ValueError('Canonical Combat Action 1864E0 contact controls changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', function(canonical, 'selected')))
    if any(cases.get(value) != value for value in SELECTED.findall(head[0] + tail[0])):
        raise ValueError('1864E0 contact controls TU1.5 operand selection changed')
    return tuple(SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', region[0]))
                 for region in (head, tail))


def bound_stages(head, tail):
    if (digest(head) != '5d3aeb516f0685f45313e4eac69494167df3b13b4c7ffd95346e5717038b3953' or
            digest(tail) != 'e7f67f183c44535f8b28fcb918206b0189d867d223924bdfaee2ecfd5abb7770' or
            len(CALLBACK.findall(head)) != 9 or len(CALLBACK.findall(tail)) != 10 or tail.count('s.push(') != 4):
        raise ValueError('Prepared Combat Action 1864E0 contact controls changed')
    tail = tail.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    return (f'{POST_CALL}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        if ({DETAIL}::initialize_fraction(s)) goto {RESTORE};\n'
            f'        goto {POSITIVE};\n'
            '    }\n'+head,
            f'{RESTORE}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::restore_controls(s, dispatch);\n'
            f'        goto {EPILOGUE};\n'
            '    }\n'+tail.removeprefix(f'{RESTORE}: '))


def install(canonical, output):
    retained = references(canonical)
    owner = function(output, 'run_' + OWNER)
    head, tail = HEAD.search(owner), TAIL.search(owner)
    if not head or not tail or output.count(owner) != 1:
        raise ValueError('Prepared Combat Action 1864E0 contact controls ingress or exit changed')
    before, after = owner[:head.start()], owner[head.end():]
    bound = bound_stages(*retained)
    if (head[0],tail[0]) == bound and output.count(INCLUDE) == 1:
        if not before.endswith(CALLER):
            from native_combat_action_1864e0_mask_call_replacements import BOUND
            if not before.endswith(BOUND):
                raise ValueError('Prepared Combat Action 1864E0 control caller changed')
        if not after.startswith(f'{POSITIVE}: '+NEXT):
            import native_combat_action_1864e0_shape_dispatch_replacements as shape
            initial, _, _ = shape.bound_stages(*shape.references(canonical))
            if not after.startswith(initial):
                raise ValueError('Prepared Combat Action 1864E0 positive-count continuation changed')
        return output, list(ENTRIES)
    if ((head[0],tail[0]) != retained or not before.endswith(CALLER) or not after.startswith(NEXT) or
            INCLUDE in output or POST_CALL in owner or POSITIVE in owner):
        raise ValueError('Prepared Combat Action 1864E0 retained contact controls changed')
    replacement = (owner[:head.start()] + bound[0] + f'{POSITIVE}: ' + owner[head.end():tail.start()] +
                   bound[1] + owner[tail.end():])
    return INCLUDE + output.replace(owner,replacement,1), list(ENTRIES)
