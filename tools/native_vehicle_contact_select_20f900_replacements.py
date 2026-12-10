"""Bind TU1.5 wheel advancement and the following descriptor selection."""

from collections import Counter
import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_select_20f900.hpp"\n'
BRIDGE = 'halo2::native_vehicle_contact_select_20f900_detail::bridge'
ENTRIES = ('20b000', '20b018', '20b01a')
FALLTHROUGH = '20b0a0'
EXITS = ('20a190', '20b193', '20b25b')
RAW_PIN = 'ef95951ec99802752868f33eab45369e8f649b969aad041f8fe38b977884e564'
PREPARED_PIN = 'a17a2717cc7dfc53d990459b4d1a1b2517bdc29556b44f20a5f4e976e99f384e'
DATA = (('526490', '52d690'), ('52648c', '52d68c'))
STAGE = re.compile(r'^L20b000:[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x20b0a0u\))', re.M)


def stage_of(source):
    owner = OWNER.search(source)
    stage = STAGE.search(owner[0]) if owner else None
    if stage is None:
        raise ValueError('Vehicle 20F900 descriptor region missing')
    return stage, owner


def prepared_reference(canonical):
    stage, owner = stage_of(canonical)
    raw = stage[0]
    outer = owner[0][:stage.start()] + owner[0][stage.end():]
    labels = set(re.findall(r'^L([0-9a-f]+):', raw, re.M))
    inbound = Counter(pc for pc in re.findall(r'goto L([0-9a-f]+);', outer) if pc in labels)
    outbound = Counter(pc for pc in re.findall(r'goto L([0-9a-f]+);', raw) if pc not in labels)
    routes = ('case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
              'const auto target=selected(0x20b3b0u,s.image);s.push(0x20aff9u,selected(0x20affeu,s.image));dispatch(s,target,0x20aff9u,false);',
              *(f'case 0x{old}u:return 0x{new}u;' for old, new in DATA))
    if (digest(raw) != RAW_PIN or inbound != {ENTRIES[0]:4, ENTRIES[1]:1, ENTRIES[2]:2} or
            outbound != dict.fromkeys(EXITS, 1) or any(canonical.count(route) != 1 for route in routes)):
        raise ValueError('Vehicle 20F900 entry, continuation, or operand mapping changed')
    text, count = re.subn(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                          r's.instruction_literal(\1);', raw)
    for old, new in DATA:
        text = text.replace(f'selected(0x{old}u,s.image)',
                            f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{new}u)')
    if count != 44 or digest(text) != PREPARED_PIN:
        raise ValueError('Vehicle 20F900 prepared descriptor instructions changed')
    return text


def bound_stage(canonical):
    stage = prepared_reference(canonical)
    sites = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)', stage)
    for pc in sites:
        line = re.compile(rf'^([^\n]*instruction_literal\(0x{pc}u\);)', re.M)
        stage, count = line.subn(rf'L_contact_select_resume_{pc}:\n\1', stage)
        if count != 1:
            raise ValueError(f'Vehicle 20F900 exact resume changed at {pc}')
    for pc in ENTRIES:
        original = f'L_contact_select_resume_{pc}:\nL{pc}: '
        if stage.count(original) != 1:
            raise ValueError(f'Vehicle 20F900 descriptor entry changed at {pc}')
        stage = stage.replace(original, f'L{pc}: contact_select_entry=0x{pc}u; goto L_contact_select_dispatch;\n'
                              f'L_contact_select_resume_{pc}:\n', 1)
    cases = ''.join(f'    case 0x{pc}u: goto L_contact_select_resume_{pc};\n' for pc in sites)
    cases += ''.join(f'    case 0x{pc}u: goto L{pc};\n' for pc in EXITS)
    return (stage + '    goto L_contact_select_fallthrough;\nL_contact_select_dispatch:\n'
            f'    switch ({BRIDGE}(s,contact_select_entry)) {{\n'
            '    case 0: switch (contact_select_entry) {\n' +
            ''.join(f'        case 0x{pc}u: goto L_contact_select_resume_{pc};\n' for pc in ENTRIES) +
            '        default: throw std::logic_error("Unknown vehicle contact selection entry");\n    }\n' + cases +
            f'    case 0x{FALLTHROUGH}u: goto L_contact_select_fallthrough;\n'
            '    default: throw std::logic_error("Unknown vehicle contact selection continuation");\n'
            '    }\nL_contact_select_fallthrough:\n')


def install(canonical, emitted):
    reference = prepared_reference(canonical)
    stage, owner = stage_of(emitted)
    conversion = bound_stage(canonical)
    if stage[0] == conversion and emitted.count(INCLUDE) == 1:
        return emitted, ['20f900']
    if stage[0] != reference or INCLUDE in emitted:
        raise ValueError('Vehicle 20F900 emitted descriptor instructions changed')
    start, end = owner.start() + stage.start(), owner.start() + stage.end()
    emitted = emitted[:start] + conversion + emitted[end:]
    open_owner = owner.start() + owner[0].index('{') + 1
    return (INCLUDE + emitted[:open_owner] + '\n    std::uint32_t contact_select_entry;' + emitted[open_owner:],
            ['20f900'])
