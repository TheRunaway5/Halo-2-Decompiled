"""Bind the parent return-word commits for the two original DEAE0 response calls."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_tu15_deae0_response_calls.hpp"\n'
DETAIL = 'halo2::native_deae0_response_calls'
OWNER_PIN = '5d69d3a21a2f7b7a6450d2a91dbf64e110e1427e97d0af3e8bf6d057e22bd77d'
CALLS = (('dee73', 'e65a0', 'dee78'), ('deec5', '1ede60', 'deeca'))


def ingress(site):
    return f'L_native_deae0_{site}:'


def child_statement(target):
    return f'run_{target}(s);'


def prepared_call(site, target, resume):
    return (f'{ingress(site)} s.instruction_literal(0x{site}u); '
            f's.push(0x{site}u,0x{resume}u);{child_statement(target)}\n')


def bound_call(site, target, resume):
    return (f'{ingress(site)}\n'
            f'    if (!{DETAIL}::push_return<0x{site}u, 0x{resume}u>(s)) {{\n'
            f'        s.instruction_literal(0x{site}u);\n'
            f'        halo2::native_two_bone_solve::push_word(s, 0x{site}u, 0x{resume}u);\n'
            '    }\n'
            f'    {child_statement(target)}\n')


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    if digest(original) != OWNER_PIN or output.count(owner) != 1:
        raise ValueError('Canonical DEAE0 response calls changed')
    entries = [site for site, _, _ in CALLS]
    if output.count(INCLUDE) == 1 and all(owner.count(bound_call(*edge)) == 1 for edge in CALLS):
        return output, entries
    changed = owner
    for site, target, resume in CALLS:
        edge = site, target, resume
        literal = (f'if(s.services.instruction){{s.services.instruction(0x{site}u);}} '
                   f's.push(0x{site}u,0x{resume}u);{child_statement(target)}\n')
        if (original.count(literal) != 1 or owner.count(ingress(site)) != 1 or
                changed.count(prepared_call(*edge)) != 1 or INCLUDE in output):
            raise ValueError(f'Prepared DEAE0 response call changed at {site}')
        changed = changed.replace(prepared_call(*edge), bound_call(*edge), 1)
    return INCLUDE + output.replace(owner, changed, 1), entries
