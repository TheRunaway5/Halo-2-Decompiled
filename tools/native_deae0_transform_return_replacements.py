"""Bind the TU1.5 DEAE0 transformed-effect publishing return."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df58e'
JOIN = 'L_native_deae0_df58e'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_transform_return.hpp"\n'
DETAIL = 'halo2::native_deae0_transform_return'
SPAN = re.compile(
    rf'^(?:{JOIN}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0xdf58eu\);\}})'
    r'[\s\S]*?(?=^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);)',
    re.M,
)
ORIGINAL = '16023dffc13588b0e2b41d2d2f5fb4cfbf2e59876fb3b49ae85639492a8040c5'
PREPARED = 'de2c47e73b3b554a2ae57bdb327c5003b654551eef651e142ee299ff25214566'
SITES = ('df58e', 'df595', 'df599', 'df59b', 'df5a0', 'df5a7', 'df5a9', 'df5ae',
         'df5b0', 'df5b2', 'df5b3', 'df5b4', 'df5bb', 'df5bd', 'df5bf', 'df5c4',
         'df5c5', 'df5c6', 'df5c7', 'df5c8', 'df5ce')
CALLS = (('df59b', '1d8b20', 'df5a0'), ('df5a9', '1d57c0', 'df5ae'), ('df5bf', '1eeaa0', 'df5c4'))


def prepare(original):
    from specialize_native_operands import group_literal_stack_pops

    prepared, groups = group_literal_stack_pops(ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original))
    if groups != 1 or digest(prepared) != PREPARED:
        raise ValueError('DF58E prepared stack-pop group changed')
    return prepared


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            any(reference.count(f'target=0x{target}u;s.push(0x{site}u,0x{resume}u);dispatch(s,target,0x{site}u,false);') != 1
                for site, target, resume in CALLS)):
        raise ValueError('Prepared DF58E effect transform return changed')
    return (f'{JOIN}:\n'
            f'    if ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            '        dispatch(s,target,site,tail);\n'
            '    })) return;\n'
            + reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            not original[0].startswith('if(s.services.instruction)') or output.count(owner) != 1):
        raise ValueError('Canonical DF58E effect transform return changed')
    reference = prepare(original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{JOIN}: '+reference or INCLUDE in output:
        raise ValueError('Prepared DF58E effect transform continuation changed')
    rewritten = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]
