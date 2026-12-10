"""Bind the descriptor, original child calls and E82A0 attachment coordinates."""

import re

from native_combat_action_e82a0_opening_replacements import NEXT as PREVIOUS_CALL
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e82c1'
ENTRIES = (ENTRY, 'e82fb', 'e8307')
JOIN = 'L_native_e82a0_e8397'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_effect_attachment.hpp"\n'
DETAIL = 'halo2::native_e82a0_effect_attachment'
SPAN = re.compile(
    rf'^(?:L_native_e82a0_{ENTRY}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0x{ENTRY}u\);\}}|'
    rf's\.instruction_literal\(0x{ENTRY}u\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xe8397u\);))', re.M,
)
NEXT = ('s.instruction_literal(0xe8397u); {const auto target=0x11fa50u;'
        's.push(0xe8397u,0xe839cu);dispatch(s,target,0xe8397u,false);}\n')
PARTS = (
    ('88c961a3d45fc2f2bdd6d862283dc7bcae843ac8f29eec455327d77fa54bcfad',
     '92b2a5bbed6fd06a761110180a3035fa2da4d2d2f4e619c3c65fcc8a971dc073',
     ('e82c1', 'e82c7', 'e82c9', 'e82ce', 'e82d1', 'e82d4', 'e82da', 'e82dd', 'e82e1', 'e82e4',
      'e82ea', 'e82ed', 'e82f1', 'e82f5', 'e82f9')),
    ('ff8528432864409eb83f074ebcc47302b91d2583acdb6e66adba4429f3720553',
     '71003060217943c4a6971f0fb34d8604ba771ee861bddf629bad2b7ac505b4b9',
     ('e82fb', 'e8300', 'e8302')),
    ('9b39f5d4ac77d4d9de03de4d3b4d3bd5403e7fedb453b4987bcd708298e1fc81',
     '001d91a5bdc661dfebad9a6da97bccb67cbeda0a03bad340f751deba97a6af7a',
     ('e8307', 'e8309', 'e830c', 'e830e', 'e8316', 'e831a', 'e8322', 'e832a', 'e832e', 'e8332',
      'e8336', 'e833e', 'e8342', 'e8346', 'e834e', 'e8354', 'e835a', 'e835e', 'e8364', 'e8368',
      'e836b', 'e836f', 'e8372', 'e8376', 'e8379', 'e837d', 'e8381', 'e8385', 'e8389', 'e8393')),
)
SITES = tuple(pc for _, _, sites in PARTS for pc in sites)
CALLS = (('e82fb', 'bbe00', 'e8300'), ('e8302', 'e3310', 'e8307'))
DESCRIPTOR_RESUMES = ('e82c7', 'e82d4', 'e82da', 'e82e1', 'e82e4', 'e82f1', 'e82f5')
ATTACHMENT_RESUMES = ('e8316', 'e831a', 'e8322', 'e832a', 'e832e', 'e8332', 'e833e', 'e834e', 'e8354',
                      'e835a', 'e835e', 'e8368', 'e836b', 'e836f', 'e8372', 'e8376', 'e8379', 'e837d',
                      'e8381', 'e8393')


def prepare(raw):
    references = []
    lines = raw.splitlines(keepends=True)
    for original, prepared, sites in PARTS:
        section = ''.join(lines[:len(sites)])
        del lines[:len(sites)]
        if digest(section) != original:
            raise ValueError(f'Canonical E82A0 phase {sites[0]} changed')
        reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', section)
        reference = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', reference)
        if digest(reference) != prepared or tuple(CALLBACK.findall(reference)) != sites:
            raise ValueError(f'Prepared E82A0 phase {sites[0]} changed')
        references.append(reference)
    if lines:
        raise ValueError('Canonical E82A0 attachment has an unexpected continuation')
    return references


def branch_stage(entry, target, name, body, resumes):
    routes = []
    for pc in resumes:
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Original E82A0 attachment resume changed at {pc}')
        if pc == 'e8316':
            label = 'Le8316'
            if body.count(f'{label}: {marker}') != 1:
                raise ValueError('Original E8316 shared branch entry changed')
        else:
            label = f'L_e82a0_attachment_resume_{pc}'
            body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'L_native_e82a0_{entry}:\n'
            f'    switch ({DETAIL}::{name}(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0x{target}u: goto L_native_e82a0_{target};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected E82A0 attachment continuation");\n'
            '    }\n' + body)


def bound_stages(references):
    descriptor, calls, attachment = references
    if any(calls.count(f'target=0x{target}u;s.push(0x{site}u,0x{resume}u);dispatch(s,target,0x{site}u,false);') != 1
           for site, target, resume in CALLS):
        raise ValueError('Prepared E82A0 genuine child edges changed')
    for register, count in ((3, 2), (1, 4)):
        operand = f's.reg({register},4,0)'
        shift = f's.flags.shift({operand},0x{count:x}u,4)'
        if descriptor.count(shift) != 1:
            raise ValueError('Prepared E82A0 descriptor index shift changed')
        descriptor = descriptor.replace(shift, f'{DETAIL}::index_shift<{count}>(s.flags,{operand})', 1)
    attachment = attachment.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    attachment = attachment.replace('_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss(')
    return (
        branch_stage(ENTRY, 'e82fb', 'descriptor', descriptor, DESCRIPTOR_RESUMES),
        ('L_native_e82a0_e82fb:\n'
         f'    if ({DETAIL}::invoke_calls(s, [&](auto target, auto site, bool tail) {{\n'
         '        dispatch(s,target,site,tail);\n'
         '    })) goto L_native_e82a0_e8307;\n'
         + calls.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')),
        branch_stage('e8307', 'e8397', 'attachment', attachment, ATTACHMENT_RESUMES),
    )


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if not original or not current or output.count(owner) != 1:
        raise ValueError('Canonical E82A0 attachment owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    before, after = owner[:current.start()], owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        if after.startswith((f'{JOIN}: ' + NEXT, f'{JOIN}:\n')):
            return output, list(ENTRIES)
    if (current[0] != ''.join(references) or INCLUDE in output or
            not before.endswith(PREVIOUS_CALL) or not after.startswith(NEXT)):
        raise ValueError('Prepared E82A0 attachment children or continuation changed')
    return INCLUDE + output.replace(owner, before + bound + f'{JOIN}: ' + after, 1), list(ENTRIES)
