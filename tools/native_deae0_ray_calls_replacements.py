"""Bind the two original DEAE0 CALLs while retaining the active ray child."""

from native_deae0_ray_arguments_replacements import JOIN as FIRST_INGRESS
from native_deae0_followup_ray_arguments_replacements import JOIN as SECOND_INGRESS
from native_deae0_ray_first_result_replacements import CALLER as FIRST_CALLER
from native_deae0_ray_second_result_replacements import CALLER as SECOND_CALLER
from native_model_marker_lookup_replacements import function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "physics/runtime/native_tu15_deae0_ray_calls.hpp"\n'
DETAIL = 'halo2::native_deae0_ray_calls'
CALLS = (
    ('df285', 'df28a', FIRST_INGRESS, FIRST_CALLER, 'ray_first_result'),
    ('df31f', 'df324', SECOND_INGRESS, SECOND_CALLER, 'ray_second_result'),
)


def return_label(continuation):
    return f'L_deae0_ray_call_return_{continuation}'


def retained_call(caller):
    return caller.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,', 1)


def bound_call(site, continuation, ingress, caller):
    label = return_label(continuation)
    return (f'{ingress}:\n'
            f'    if ({DETAIL}::run<0x{site}u, 0x{continuation}u>(s, [&]() {{ run_16c620(s); }}))\n'
            f'        goto {label};\n'
            f'{retained_call(caller)}{label}:\n')


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    if not raw or not owner or output.count(owner) != 1:
        raise ValueError('DEAE0 ray calls require one authenticated parent')
    canonical_calls = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw)
    if any(canonical_calls.count(caller) != 1 for _, _, _, caller, _ in CALLS):
        raise ValueError('Original DEAE0 ray call sites changed')
    new_owner = owner
    installed = INCLUDE in output
    for site, continuation, ingress, caller, child_result in CALLS:
        following = f'    if (halo2::native_deae0_{child_result}::run(s))'
        old = f'{ingress}: {caller}{following}'
        bound = bound_call(site, continuation, ingress, caller) + following
        if installed and new_owner.count(bound) == 1:
            continue
        if installed or new_owner.count(old) != 1:
            raise ValueError(f'Prepared DEAE0 ray call {site} or result {continuation} changed')
        new_owner = new_owner.replace(old, bound, 1)
    names = [row[0] for row in CALLS]
    if installed:
        if output.count(INCLUDE) != 1:
            raise ValueError('Duplicate prepared DEAE0 ray-call include')
        return output, names
    return INCLUDE + output.replace(owner, new_owner, 1), names
