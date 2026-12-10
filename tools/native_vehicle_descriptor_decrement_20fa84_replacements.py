"""Bind the source-pinned vehicle descriptor DEC, reread, and loop edge."""

import re

import native_vehicle_contact_filter_20f9a0_replacements as contact_filter
import native_vehicle_descriptor_result_20f9fd_replacements as neighbor
import native_vehicle_explicit_calls_replacements as calls
from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_descriptor_decrement_20fa84.hpp"\n'
DETAIL = 'halo2::native_vehicle_descriptor_decrement_20fa84_detail'
ENTRY, REREAD, BRANCH = '20b184', '20b188', '20b18d'
ADVANCE, RETRY = '20b193', '20b0c0'
RAW_PIN = '48e3eb22975e409dc2c08f2cdd372e7988599390464154aa98002957ee74c5dd'
PREPARED_PIN = '0d7334373d816a10f8115949fe9e344a805775cc7af7e16a52169efb5737e816'
STAGE = re.compile(r'^L20b184:[\s\S]*?(?=^L20b193:)',re.M)
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
SITE = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\);')
LEGACY_DEC = 'w(s.memory,s.observe,0x20b184u,(0x8u+s.gp[7]),2,s.flags.increment(r(s.memory,(0x8u+s.gp[7]),2),2,true));'


def prepared_reference(canonical):
    owner = contact_filter.original(canonical)
    raw = STAGE.search(owner)
    if not raw or digest(raw[0]) != RAW_PIN:
        raise ValueError('Original vehicle descriptor decrement changed')
    outer = owner[:raw.start()]+owner[raw.end():]
    if outer.count('goto L20b184;') != 2 or raw[0].count('goto L20b0c0;') != 1:
        raise ValueError('Original vehicle descriptor decrement joins changed')
    prepared,count = CALLBACK.subn(r's.instruction_literal(\1);',raw[0])
    if count != 3 or digest(prepared) != PREPARED_PIN:
        raise ValueError('Prepared vehicle descriptor decrement changed')
    return prepared


def retained_reference(prepared):
    if prepared.count(LEGACY_DEC) != 1:
        raise ValueError('Vehicle descriptor DEC fault boundary changed')
    decrement = (f'if(s.image==SourcePhysicsContactImage::TitleUpdate15) {DETAIL}::decrement_count(s); '
                 f'else {LEGACY_DEC}')
    return prepared.replace(LEGACY_DEC,decrement,1)


def bound_stage(canonical):
    prepared = retained_reference(prepared_reference(canonical))
    head = f'L{ENTRY}: '
    hook = (f'{head}\n    switch ({DETAIL}::bridge(s)) {{\n'
            f'    case 0: break;\n    case 0x{REREAD}u: goto L_descriptor_decrement_reread;\n'
            f'    case 0x{BRANCH}u: goto L_descriptor_decrement_branch;\n'
            f'    case 0x{RETRY}u: goto L{RETRY};\n    case 0x{ADVANCE}u: goto L{ADVANCE};\n'
            '    default: throw std::logic_error("Unknown vehicle descriptor count continuation");\n    }\n')
    fallback = prepared.removeprefix(head)
    for pc,label in ((REREAD,'L_descriptor_decrement_reread'),(BRANCH,'L_descriptor_decrement_branch')):
        marker = f's.instruction_literal(0x{pc}u);'
        if fallback.count(marker) != 1:
            raise ValueError('Vehicle descriptor decrement resume changed')
        fallback = fallback.replace(marker,f'{label}: {marker}',1)
    return hook+fallback


def install(canonical,output):
    owner = OWNER.search(output)
    if not owner:
        raise ValueError('Vehicle descriptor decrement owner is missing')
    owned = owner[0]
    stage = STAGE.search(owned)
    child = calls.bound_call(*calls.DESCRIPTOR_CALLS[1])
    if not stage or owned.count(child) != 1 or output.count(neighbor.INCLUDE) != 1:
        raise ValueError('Vehicle descriptor decrement child boundary changed')
    converted = bound_stage(canonical)
    if output.count(INCLUDE)==1:
        if stage[0]==converted:
            return output, ['20fa84']
        raise ValueError('Bound vehicle descriptor decrement changed')
    if output.count(INCLUDE) or stage[0]!=prepared_reference(canonical):
        raise ValueError('Prepared vehicle descriptor decrement changed')
    owned = owned[:stage.start()]+converted+owned[stage.end():]
    output = output[:owner.start()]+owned+output[owner.end():]
    return output.replace(neighbor.INCLUDE,neighbor.INCLUDE+INCLUDE,1), ['20fa84']
