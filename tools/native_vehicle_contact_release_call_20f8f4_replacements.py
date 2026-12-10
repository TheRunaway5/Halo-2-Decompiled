"""Bind original 20F8F4 contact-release arguments and the real 20FCB0 call."""

import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_release_call_20f8f4.hpp"\n'
DETAIL = 'halo2::native_vehicle_contact_release_call_20f8f4_detail'
ENTRY = '20aff4'
END = '20b000'
LABEL = f'L{ENTRY}:'
STAGE = re.compile(rf'^{LABEL}[\s\S]*?(?=^L{END}:)', re.M)
SITES = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\)')
HOOK = f'{LABEL}\n    switch ({DETAIL}::bridge(s, [](auto &state, auto target, auto site) {{\n'
RAW_PIN = 'a0fe3e27e26cdd0c044e712842b369f260e4e2395a243d3db7aacc751d72b827'
PREPARED_PIN = '38d948766fd401851fb44eb5aecc3a1065753c09b34a504fe008266948b0bf65'
DATA = (('20b3b0', '20fcb0'), ('20affe', '20f8fe'))


def stage_of(source):
    owner = OWNER.search(source)
    stage = STAGE.search(owner[0]) if owner else None
    if not stage:
        raise ValueError('Vehicle 20F8F4 release call is unavailable')
    return owner, stage


def prepared(canonical):
    owner, stage = stage_of(canonical)
    routes = ('case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
              'instruction(0x20a1b2u);} if(!s.flags.zf)goto L20aff4;',
              'instruction(0x20aff2u);} goto L20b000;',
              *(f'case 0x{old}u:return 0x{new}u;' for old, new in DATA))
    if (digest(stage[0]) != RAW_PIN or any(canonical.count(route) != 1 for route in routes) or
            owner[0].count(f'goto L{ENTRY};') != 1):
        raise ValueError('Vehicle 20F8F4 release call, return or dispatch changed')
    literal = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                     r's.instruction_literal(\1);', stage[0])
    for old, new in DATA:
        literal = literal.replace(f'selected(0x{old}u,s.image)', f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{new}u)')
    if len(SITES.findall(literal)) != 5 or digest(literal) != PREPARED_PIN:
        raise ValueError('Vehicle 20F8F4 prepared release call changed')
    return literal


def reference(canonical):
    body = prepared(canonical)
    for site in ('20aff4', '20aff6', '20aff9'):
        marker = f's.push(0x{site}u,'
        if body.count(marker) != 1:
            raise ValueError(f'Vehicle 20F8F4 missing release stack store at {site}')
        body = body.replace(marker, f'{DETAIL}::push_reference(s,0x{site}u,')
    return body


def bound_stage(canonical):
    body = reference(canonical).removeprefix(f'{LABEL} ')
    start, *sites = SITES.findall(body)
    if start != ENTRY:
        raise ValueError('Vehicle 20F8F4 release call entry changed')
    resumes = ('20aff6', '20aff7', '20affe')
    if set(resumes) - set(sites):
        raise ValueError('Vehicle 20F8F4 release call continuation changed')
    for site in resumes:
        marker = f's.instruction_literal(0x{site}u);'
        body = body.replace(marker, f'L_contact_release_call_{site}: {marker}', 1)
    choices = ''.join(f'    case 0x{site}u: goto L_contact_release_call_{site};\n' for site in resumes)
    return (HOOK + '        dispatch(state, target, site, false);\n'
            '    })) {\n    case 0: break;\n' + choices + f'    case 0x{END}u: goto L{END};\n'
            '    default: throw std::logic_error("Unknown vehicle contact release continuation");\n'
            '    }\n' + body)


def install(canonical, emitted):
    expected = prepared(canonical)
    owner, stage = stage_of(emitted)
    candidate = bound_stage(canonical)
    if stage[0] == candidate and emitted.count(INCLUDE) == 1:
        return emitted, ['20f8f4']
    if stage[0] != expected or INCLUDE in emitted:
        raise ValueError('Vehicle 20F8F4 emitted release call changed')
    start, end = owner.start() + stage.start(), owner.start() + stage.end()
    return INCLUDE + emitted[:start] + candidate + emitted[end:], ['20f8f4']
