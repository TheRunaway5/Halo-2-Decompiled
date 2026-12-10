"""Bind both authored projectile vector rotations at TU1.5 FECD3."""

import re

from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK, OWNER, digest


ENTRY = 'fecd3'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_vector_rotation.hpp"\n'
DETAIL = 'halo2::native_projectile_vector_rotation'
MARK = 'L_projectile_rotate_vectors:'
SPAN = re.compile(
    rf'^(?:{MARK}|[^\n]*instruction(?:_literal)?\(0x{ENTRY}u\);)[\s\S]+?(?=^Lfeef3:)', re.M)
CANONICAL = '20e74ed09360a59c31b99fd6c745dee29da43dc73f26c698c0ef7272681026ca'
PREPARED = 'a4a8f0fc1830c79621f9bdbc1de786b1b13b5584ed8645e548c20d862d9f5933'


def bound_stage(reference):
    sites = CALLBACK.findall(reference)
    if len(sites) != 103 or sites[0] != ENTRY:
        raise ValueError('Original projectile vector rotation sites changed')
    for intrinsic, ordered in (
        ('_mm_mul_ss', 'ordered_mul_ss'),
        ('_mm_add_ss', 'ordered_add_ss'),
        ('_mm_sub_ss', 'ordered_difference_ss'),
    ):
        reference = reference.replace(intrinsic, f'{DETAIL}::{ordered}')
    routes = ['    case 0: break;\n', '    case 0xfeef3u: goto Lfeef3;\n']
    for pc in sites[1:]:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_vector_rotation_resume_{pc}'
        if reference.count(marker) != 1:
            raise ValueError('Original projectile rotation resume site changed')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{MARK}\n    switch ({DETAIL}::run(s)) {{\n'+''.join(routes)
            +'    default: throw std::logic_error("Unexpected projectile rotation continuation");\n'
            +'    }\n'+reference)


def install(canonical, output):
    original = OWNER.search(canonical)
    prepared = OWNER.search(output)
    if not original or not prepared:
        raise ValueError('Projectile vector rotation owner missing')
    phase = SPAN.search(original[0])
    current = SPAN.search(prepared[0])
    # The call-free rotation has a single fallthrough from the original
    # material flag branch and joins the common path at FEEF3.
    admission = ('if(s.services.instruction){s.services.instruction(0xfeccdu);}'
                 ' if(s.flags.zf)goto Lfeef3;\n')
    if (not phase or not current or digest(phase[0]) != CANONICAL or
            not original[0][:phase.start()].endswith(admission) or
            re.search(r'^L[0-9a-f]+:', phase[0], re.M)):
        raise ValueError('Canonical projectile vector rotation changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile rotation source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output:
        raise ValueError('Prepared projectile vector rotation changed')
    start, end = prepared.start()+current.start(), prepared.start()+current.end()
    return INCLUDE+output[:start]+bound+output[end:], [ENTRY]
