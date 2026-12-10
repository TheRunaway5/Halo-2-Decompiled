"""Bind the 1864E0 result count and closest-contact scan after the Havok call."""

import re

from native_combat_action_1864e0_contact_query_replacements import (
    CALLBACK, CANONICAL, ORIGINAL_CALLBACK, OWNER, SELECTED, digest, function,
)


ENTRY = '18663d'
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_contact_selection.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_contact_selection'
SUCCESSOR = 'L1866c6'
INGRESS = 'L_native_combat_action_1864e0_18663d'
CALLER = ('s.instruction_literal(0x186636u); {const auto target=r(s.memory,(0x218cu+s.gp[1]+s.gp[0]*4u),4);'
          's.push(0x186636u,0x18663du);dispatch(s,target,0x186636u,false);}\n')
SUCCESSOR_LINE = f'{SUCCESSOR}: s.instruction_literal(0x1866c6u); s.set(0,r(s.memory,(0x58u+s.gp[4]),4),4,0);'
ORIGINAL = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x18663du\);\}'
                      rf'[\s\S]+?(?=^{SUCCESSOR}: )', re.M)
PREPARED = re.compile(rf'^(?:{INGRESS}:|s\.instruction_literal\(0x18663du\);)'
                      rf'[\s\S]+?(?=^{SUCCESSOR}:(?: |\n))', re.M)


def reference(canonical):
    owner = function(canonical, 'run_' + OWNER)
    region = ORIGINAL.search(owner)
    if (digest(owner) != CANONICAL or not region or
            digest(region[0]) != 'c88fda28407b1339ade3164f17e738ec640a61719879e720cfe060f85edc4626'):
        raise ValueError('Canonical Combat Action 1864E0 contact selection changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', function(canonical, 'selected')))
    if any(cases.get(value) != value for value in SELECTED.findall(region[0])):
        raise ValueError('1864E0 contact selection TU1.5 operand selection changed')
    return SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', region[0]))


def bound_stage(retained):
    if (digest(retained) != 'e9cf00dfc3a82bedb01e6c5114b2cadae3450653e83402cf845a68df6171e3e9' or
            len(CALLBACK.findall(retained)) != 38):
        raise ValueError('Prepared Combat Action 1864E0 contact selection changed')
    retained = retained.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    retained = retained.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    return (f'{INGRESS}:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::run(s);\n'
            f'        goto {SUCCESSOR};\n'
            '    }\n'+retained)


def install(canonical, output):
    retained = reference(canonical)
    owner = function(output, 'run_' + OWNER)
    span = PREPARED.search(owner)
    if not span or output.count(owner) != 1:
        raise ValueError('Prepared Combat Action 1864E0 contact selection ingress or exit changed')
    if not owner[span.end():].startswith(SUCCESSOR_LINE):
        from native_combat_action_1864e0_pair_cleanup_replacements import bound_stage as cleanup, reference as cleanup_reference
        if not owner[span.end():].startswith(cleanup(cleanup_reference(canonical))):
            raise ValueError('Prepared Combat Action 1864E0 contact selection exit changed')
    before = owner[:span.start()]
    bound = bound_stage(retained)
    if span[0] == bound and output.count(INCLUDE) == 1:
        if not before.endswith(CALLER):
            from native_combat_action_1864e0_agent_call_replacements import BOUND
            if not before.endswith(BOUND):
                raise ValueError('Prepared Combat Action 1864E0 contact selection caller changed')
        return output, [ENTRY]
    if span[0] != retained or not before.endswith(CALLER) or INCLUDE in output or INGRESS in owner:
        raise ValueError('Prepared Combat Action 1864E0 retained selection shape changed')
    replacement = owner[:span.start()] + bound + owner[span.end():]
    return INCLUDE + output.replace(owner, replacement, 1), [ENTRY]
