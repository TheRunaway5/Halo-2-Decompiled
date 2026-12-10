"""Bind 1864E0 admission, contact-data setup, and shared RET12."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


OWNER = '1864e0'
ENTRIES = (OWNER, '186770')
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_contact_query'
CHILD = 'L_native_combat_action_1864e0_186578'
CHILD_SITE = 's.instruction_literal(0x186578u); s.push(0x186578u,0x18657du);run_1ce080(s);'
CANONICAL = 'd91aa986face70d47a5bb9f0f9fe4ea01c30b99abb3629a9ee3100e5e178fc36'
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')
CALLBACK_START = 'if(s.services.instruction){s.services.instruction(0x186'
ORIGINAL_HEAD = re.compile(r'^'+re.escape(CALLBACK_START+'4e0u);}')+r'[\s\S]*?(?=^'+re.escape(CALLBACK_START+'578u);}')+')',re.M)
PREPARED_HEAD = re.compile(r'^(?:    if \('+re.escape(DETAIL+'::enabled(s.image)) {')+r'|s\.instruction_literal\(0x1864e0u\);)'
                           r'[\s\S]*?(?=^(?:'+CHILD+r':|s\.instruction_literal\(0x186578u\);))',re.M)
TAIL = re.compile(r'^L186770:[\s\S]*?(?=^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);)',re.M)


def references(canonical):
    owner = function(canonical, 'run_' + OWNER)
    public = function(canonical, 'source_run_combat_action_tu15')
    head, tail = ORIGINAL_HEAD.search(owner), TAIL.search(owner)
    if (digest(owner) != CANONICAL or not head or not tail or
            digest(head[0]) != 'd603e0314c638b16c35ba23a3a37f747e83a5f078722c0b04e49bdf87ea246fd' or
            digest(tail[0]) != 'eb86af8e2b46fe822bf5a8acbf6c9306720580c94e659d63377df00b69d5dcd4' or
            'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
            'case 0x1864e0u:run_1864e0(s);break;' not in public):
        raise ValueError('Canonical Combat Action 1864E0 contact query changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', function(canonical,'selected')))
    if any(cases.get(value) != value for value in SELECTED.findall(head[0] + tail[0])):
        raise ValueError('1864E0 contact query TU1.5 operand selection changed')
    return tuple(SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', fragment[0]))
                 for fragment in (head, tail))


def bound_stages(head, tail):
    if (digest(head) != '69d67768fb084289adb01373f0da3013a5d0720f27fef5ba419f38287091bbd5' or
            digest(tail) != '3eb698deeca5a3cd831bc091ca72c44f08a7a52590547f1c11419b76893b6988' or
            len(CALLBACK.findall(head)) != 43 or len(CALLBACK.findall(tail)) != 7):
        raise ValueError('Prepared Combat Action 1864E0 admission or RET12 changed')
    head = head.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    head = re.sub(r's\.flags\.shift\((s\.reg\([67],4,0\)),0x5u,4\)', DETAIL+r'::shift_five<false>(s,\1)', head)
    head = re.sub(r's\.flags\.right\((s\.reg\([01],4,0\)),0x5u,4,false\)', DETAIL+r'::shift_five<true>(s,\1)', head)
    if head.count('push_word(s,') != 4 or head.count('shift_five<') != 4:
        raise ValueError('1864E0 retained frame or source shifts changed')
    return (f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        if ({DETAIL}::prepare(s)) goto {CHILD};\n'
            '        goto L186770;\n'
            '    }\n'+head,
            'L186770:\n'
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::finish(s);\n'
            '        return;\n'
            '    }\n'+tail.removeprefix('L186770: '))


def install(canonical, output):
    head, tail = references(canonical)
    owner = function(output,'run_' + OWNER)
    entry, end = PREPARED_HEAD.search(owner), TAIL.search(owner)
    if not entry or not end or output.count(owner) != 1:
        raise ValueError('Prepared Combat Action 1864E0 body changed')
    child = owner[entry.end():]
    new_head, new_tail = bound_stages(head,tail)
    if (entry[0], end[0]) == (new_head, new_tail) and output.count(INCLUDE)==1:
        if not child.startswith(f'{CHILD}: {CHILD_SITE}\n'):
            from native_combat_action_1864e0_mask_call_replacements import BOUND
            if not child.startswith(BOUND):
                raise ValueError('Prepared Combat Action 1864E0 direct child changed')
        return output, list(ENTRIES)
    if ((entry[0], end[0]) != (head, tail) or not child.startswith(CHILD_SITE+'\n') or
            INCLUDE in output or CHILD in owner):
        raise ValueError('Prepared Combat Action 1864E0 retained shapes changed')
    replacement = owner[:entry.start()] + new_head + CHILD + ': ' + owner[entry.end():end.start()] + new_tail + owner[end.end():]
    return INCLUDE + output.replace(owner,replacement,1), list(ENTRIES)
