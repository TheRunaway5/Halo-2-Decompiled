"""Bind the TU1.5 DEAE0 effect call at DEF2F and its RET 8."""

import re

from native_deae0_effect_dispatch_arguments_replacements import JOIN
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'def2f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_final_effect_return.hpp"\n'
DETAIL = 'halo2::native_deae0_final_effect_return'
CANONICAL_PIN = 'ae8d6d81d5c5cd40dd98e8e1992817777c012ac9c2f42f550375f80e8d2f9154'
PREPARED_PIN = '93cb43d706dd6f933c1668e7ec8632e88d0e465d9b8539c4b72ced65dee6d42a'
SITES = ('def2f','def34','def35','def36','def37','def38','def3e')
CHILD = '[](auto &v) { run_1ee3d0(v); }'
PREPARED_ENTRY = re.compile(rf'^{JOIN}:(?: |\n)([\s\S]*?)(?=^Ldef41:)',re.M)
ORIGINAL_ENTRY = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0xdef2fu\);\}'
                            r'[\s\S]*?(?=^Ldef41:)',re.M)
REFERENCE_CALL = 's.push(0xdef2fu,0xdef34u);run_1ee3d0(s);'
NATIVE_ROUTE = f'    if ({DETAIL}::run(s,{CHILD})) return;\n'
ATOMIC_PUSH = 'halo2::native_two_bone_solve::push_word(s,0xdef2fu,0xdef34u);'


def install(canonical, output):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return output, []
    original = function(canonical,'run_deae0')
    owner = function(output,'run_deae0')
    raw, prepared = ORIGINAL_ENTRY.search(original), PREPARED_ENTRY.search(owner)
    if (not raw or digest(raw[0]) != CANONICAL_PIN or
            tuple(pc[2:-1] for pc in ORIGINAL_CALLBACK.findall(raw[0])) != SITES or not prepared or
            owner.count(f'{JOIN}:') != 1 or owner.count(f'goto {JOIN};') != 1 or output.count(owner) != 1):
        raise ValueError('Canonical DEAE0 final call or prepared ingress changed')
    current = prepared[1]
    if current.startswith(NATIVE_ROUTE) and output.count(INCLUDE) == 1:
        reference = current.removeprefix(NATIVE_ROUTE).replace(ATOMIC_PUSH,'s.push(0xdef2fu,0xdef34u);',1)
        if digest(reference) == PREPARED_PIN:
            return output, [ENTRY]
    if (digest(current) != PREPARED_PIN or tuple(CALLBACK.findall(current)) != SITES or
            INCLUDE in output or current.count(REFERENCE_CALL) != 1):
        raise ValueError('Prepared DEAE0 grouped final call or return changed')
    reference = current.replace(REFERENCE_CALL,ATOMIC_PUSH + 'run_1ee3d0(s);',1)
    replacement = f'{JOIN}:\n' + NATIVE_ROUTE + reference
    updated = owner[:prepared.start()] + replacement + owner[prepared.end():]
    return INCLUDE + output.replace(owner,updated,1), [ENTRY]
