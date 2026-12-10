"""Bind the authenticated TU1.5 lens device-state prefix."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_device_state.hpp"\n'
DETAIL = 'halo2::native_lens_draw_device_state'
OWNER = 'run_4044b0'
DECLARATION = f'static void {OWNER}(WorldState &s) {{\n'
POSITIVE = 'L404532'
ZERO = 'L_lens_draw_state_4044cc'
FALLTHROUGH = 's.instruction_literal(0x4044ccu);'
SITES = ('4044b0','4044b1','4044b3','4044b4','4044ba','4044c0','4044c4','4044ca')
RESUMES = ('4044b1','4044b4','4044ba','4044c0','4044c4','4044ca')
SELECTED_PIN = 'c46e4119795ccb58f93b2bf923c7c0e418cd3d270ab6a48eee974724e624dce4'
PUBLIC_PIN = 'a5b49359f913b645732b23f179a566b5dae4cc140f99102ce6670be82ab00afb'
CANONICAL_PIN = 'e889f882eb23a625f9ce89f2199c882e01cc6990d3269d862fd596b63496e3f9'
PREPARED_PREFIX_PIN = 'fd22e1c03e358454200b4d292cb7d7b1c5dc33798cc08655fd345fe5d279b31e'
CALLBACK = re.compile(r's\.instruction_literal\(0x([a-f0-9]+)u\);')


def bound(prefix):
    if digest(prefix) != PREPARED_PREFIX_PIN or tuple(CALLBACK.findall(prefix)) != SITES:
        raise ValueError('Prepared lens device-state prefix changed')
    body = prefix.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = {'4044cc':ZERO,'404532':POSITIVE}
    for pc in RESUMES:
        callback = f's.instruction_literal(0x{pc}u);'
        label = f'L_lens_draw_state_resume_{pc}'
        body = body.replace(callback,f'{label}: {callback}',1)
        routes[pc] = label
    return (
        f'    switch ({DETAIL}::run(s)) {{\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
        + '    default: throw std::logic_error("Unexpected lens state continuation");\n'
        + '    }\n' + body
    )


def install(canonical, source):
    original = function(canonical,OWNER)
    if digest(original) != CANONICAL_PIN:
        raise ValueError('Original lens device-state owner changed')
    require_selected_identity(canonical,original,(SELECTED_PIN,))
    owner = function(source,OWNER)
    if (not owner.startswith(DECLARATION) or source.count(owner) != 1 or INCLUDE in source or
            digest(function(source,'source_run_lens_draw_tu15')) != PUBLIC_PIN or
            owner.count(FALLTHROUGH) != 1 or owner.count(f'\n{POSITIVE}:') != 1 or
            owner.count(f'goto {POSITIVE};') != 1):
        raise ValueError('Prepared lens device-state owner or entry changed')
    prefix,tail = owner.removeprefix(DECLARATION).split(FALLTHROUGH,1)
    replacement = DECLARATION + bound(prefix) + f'{ZERO}: ' + FALLTHROUGH + tail
    return INCLUDE + source.replace(owner,replacement,1)
