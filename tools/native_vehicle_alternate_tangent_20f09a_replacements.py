"""Bind the TU1.5 vehicle alternate tangent and signed projected length."""

import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_alternate_tangent_20f09a.hpp"\n'
DETAIL = 'halo2::native_vehicle_alternate_tangent_20f09a_detail'
ENTRY = '20a79a'
END = '20a887'
LABEL = f'L{ENTRY}:'
STAGE = re.compile(rf'^{LABEL}[\s\S]*?(?=^L{END}:)', re.M)
SITES = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\)')
HOOK = f'{LABEL}\n    switch ({DETAIL}::bridge(s)) {{\n'
RAW_PIN = '388082ce0a4b326583e76f81157345740d20309dccad83ed1bb5547ca99c4f4f'
PREPARED_PIN = 'ee2a169ffb503a13557c842a6bc9cb89d31f431a0b30299d755a8d64f71c8dba'
DATA = (('465030', '46a0d0'), ('46503c', '46a0dc'), ('465048', '46a0e8'))


def stage_of(source):
    body = OWNER.search(source)
    stage = STAGE.search(body[0]) if body else None
    if not stage:
        raise ValueError('Vehicle 20F09A alternate tangent stage missing')
    return body, stage


def prepared_literal(canonical):
    body, stage = stage_of(canonical)
    routes = (
        'case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
        'instruction(0x20a74bu);} if(s.flags.zf)goto L20a79a;',
        'instruction(0x20a795u);} goto L20a887;',
        f'L{END}: if(s.services.instruction){{s.services.instruction(0x{END}u);}}',
        *(f'case 0x{old}u:return 0x{new}u;' for old, new in DATA),
    )
    if (digest(stage[0]) != RAW_PIN or any(canonical.count(route) != 1 for route in routes)
            or body[0].count(f'goto L{ENTRY};') != 1
            or any(body[0].count(f'goto L{pc};') != 1 for pc in ('20a83f', '20a84d'))):
        raise ValueError('Vehicle 20F09A alternate tangent or dispatch boundaries changed')
    literal = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                     r's.instruction_literal(\1);', stage[0])
    for old, new in DATA:
        literal = literal.replace(f'selected(0x{old}u,s.image)', f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{new}u)')
    if len(SITES.findall(literal)) != 46 or digest(literal) != PREPARED_PIN:
        raise ValueError('Vehicle 20F09A prepared alternate tangent changed')
    return literal


def prepared_reference(canonical):
    stage = prepared_literal(canonical)
    for operation, helper in (('mul', 'multiply_reference'), ('add', 'add_reference'), ('sub', 'subtract_reference')):
        stage = stage.replace(f'_mm_{operation}_ss(', f'{DETAIL}::{helper}(s,')
    for offset in ('a4', 'a0', '9c'):
        value = f'r(s.memory,(0x{offset}u+s.gp[4]),4)'
        stage = stage.replace(f's.fp.push(ext(f({value})));', f'{DETAIL}::load_component(s,{value});')
    for offset in ('a4', 'a0', '9c', '38'):
        value = f'r(s.memory,(0x{offset}u+s.gp[4]),4)'
        stage = stage.replace(f's.fp.st(0)=mul(s.fp.st(0),ext(f({value})));', f'{DETAIL}::multiply_component(s,{value});')
    for old, method, count in (
        ('s.fp.st(1)=add(s.fp.st(1),s.fp.st(0));s.fp.pop();', 'add_component', 2),
        ('s.fp.st(0)=root(s.fp.st(0));', 'root_length', 1),
        ('w(s.memory,s.observe,0x20a881u,(0x8cu+s.gp[7]),4,u(spill(s.fp.st(0))));s.fp.pop();', 'publish_length', 1),
    ):
        if stage.count(old) != count:
            raise ValueError(f'Vehicle 20F09A reference {method} changed')
        stage = stage.replace(old, f'{DETAIL}::{method}(s);')
    return stage


def bridge_stage(canonical):
    phase = prepared_reference(canonical).removeprefix(f'{LABEL} ')
    entry, *sites = SITES.findall(phase)
    if entry != ENTRY:
        raise ValueError('Vehicle alternate tangent entry changed')
    routes = ''.join(f'    case 0x{pc}u: goto L_alternate_tangent_{pc};\n' for pc in sites)
    routes += f'    case 0x{END}u: goto L{END};\n'
    for pc in sites:
        marker = f's.instruction_literal(0x{pc}u);'
        phase = phase.replace(marker, f'L_alternate_tangent_{pc}: {marker}', 1)
    return (HOOK + '    case 0: break;\n' + routes +
            '    default: throw std::logic_error("Unknown vehicle alternate tangent continuation");\n'
            '    }\n' + phase)


def install(canonical, emitted):
    reference = prepared_literal(canonical)
    body, phase = stage_of(emitted)
    bound = bridge_stage(canonical)
    if phase[0] == bound and emitted.count(INCLUDE) == 1:
        return emitted, ['20f09a']
    if phase[0] != reference or INCLUDE in emitted:
        raise ValueError('Vehicle 20F09A emitted alternate tangent boundaries changed')
    start, end = body.start() + phase.start(), body.start() + phase.end()
    return INCLUDE + emitted[:start] + bound + emitted[end:], ['20f09a']
