"""Bind the original TU1.5 FE197 projectile separation calculation."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe197'
RETURN = 'fe1ab'
JOIN = 'L_projectile_contact_separation_return'
DETAIL = 'halo2::native_projectile_contact_separation'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_separation.hpp"\n'
SPAN = re.compile(r'^Lfe197:[\s\S]*?(?=^Lfe283:)', re.M)
RAW_PIN = 'f8b7915c4046fea9f4870dbe0092e2bb0672cd581c2994bd4e42cd23d66a8c22'
PREPARED_PIN = '58cb475fbb499bd2e33d75347b32bab19949d51e2965a46b2b9e43877c7c859f'
HEAD_RESUMES = ('fe19e','fe19f')
TAIL_RESUMES = (
    'fe1b4','fe1b9','fe1c2','fe1c7','fe1cc','fe1d1','fe1d5','fe1de','fe1e3','fe1e9',
    'fe1fb','fe200','fe20b','fe214','fe21a','fe223','fe23a','fe243','fe24c','fe252',
    'fe259','fe262','fe26a','fe27d',
)


def bound(reference):
    sites = CALLBACK.findall(reference)
    edge = f's.instruction_literal(0xfe1a6u); s.push(0xfe1a6u,0x{RETURN}u);run_fd7f0(s);\n'
    if (digest(reference) != PREPARED_PIN or len(sites) != 47 or sites[:5] !=
            [ENTRY,'fe19e','fe19f','fe1a6',RETURN] or reference.count(edge) != 1 or
            not set(HEAD_RESUMES + TAIL_RESUMES).issubset(sites)):
        raise ValueError('Prepared projectile separation calculation changed')
    head,tail = reference.removeprefix('Lfe197: ').split(edge)
    head += edge
    head = head.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    shift = 's.set(1,s.flags.right(s.reg(1,4,0),0x8u,4,false),4,0);'
    if tail.count(shift) != 1:
        raise ValueError('Prepared projectile separation shift changed')
    tail = tail.replace(shift,f'{DETAIL}::shift_contact_flags(s);',1)
    # Preserve the encoded SSE destination operand when a trace resumes with NaNs.
    for intrinsic,exact,count in (
        ('_mm_mul_ss','ordered_mul_ss',9),
        ('_mm_sub_ss','ordered_difference_ss',6),
        ('_mm_add_ss','ordered_add_ss',2),
    ):
        if tail.count(intrinsic+'(') != count:
            raise ValueError('Prepared projectile separation SSE operation changed')
        tail = tail.replace(intrinsic+'(',f'{DETAIL}::{exact}(')

    def resumes(body, points):
        for pc in points:
            marker = f's.instruction_literal(0x{pc}u);'
            if body.count(marker) != 1:
                raise ValueError(f'Prepared projectile separation resume changed at {pc}')
            body = body.replace(marker,f'L_projectile_contact_separation_resume_{pc}: {marker}',1)
        return body

    def gate(start, labels):
        invoke = '[&]() { run_fd7f0(s); }' if start == ENTRY else '[]() {}'
        return (
            f'    switch ({DETAIL}::run(s,0x{start}u,{invoke})) {{\n'
            '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in labels.items())
            + '    default: throw std::logic_error("Unexpected projectile separation continuation");\n'
            + '    }\n'
        )

    tail_routes = {'fe283':'Lfe283','fe4d7':'Lfe4d7'}
    tail_routes.update({pc:f'L_projectile_contact_separation_resume_{pc}' for pc in TAIL_RESUMES})
    head_routes = {RETURN:JOIN, **tail_routes}
    head_routes.update({pc:f'L_projectile_contact_separation_resume_{pc}' for pc in HEAD_RESUMES})
    return ('Lfe197:\n' + gate(ENTRY,head_routes) + resumes(head,HEAD_RESUMES)
            + f'{JOIN}:\n' + gate(RETURN,tail_routes) + resumes(tail,TAIL_RESUMES))


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fe283','fe4d7'))):
        raise ValueError('Original projectile separation owner or label changed')
    before = raw[:original.start()]
    outside = before + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([a-f0-9]+)u\);\}[^\n]*goto Lfe197;',outside)
    fallthrough = ('if(s.services.instruction){s.services.instruction(0xfe191u);} '
                   'w(s.memory,s.observe,0xfe191u,(0x40u+s.gp[4]),4,u(_mm_cvtss_f32(s.xmm[0])));\n')
    if (set(re.findall(r'^L([0-9a-f]+):',original[0],re.M)) != {ENTRY} or
            ingress != ['fe17c','fe184'] or outside.count('goto Lfe197;') != len(ingress) or
            not before.endswith(fallthrough)):
        raise ValueError('Original projectile separation incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile separation calculation')
    return INCLUDE + prepared.replace(owner,owner[:current.start()] + replacement + owner[current.end():],1), [ENTRY]
