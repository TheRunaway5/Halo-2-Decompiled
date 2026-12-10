"""Bind the source-pinned query gate before the vehicle's 22E390 child."""

from collections import Counter
import re

import native_vehicle_contact_filter_20f9a0_replacements as contact_filter
import native_vehicle_explicit_calls_replacements as calls
from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_descriptor_query_20f9b5.hpp"\n'
DETAIL = 'halo2::native_vehicle_descriptor_query_20f9b5_detail'
ENTRY, RECHECK, CALL = '20b0b5', '20b0c0', '20b0f8'
EXITS = ('20b193', '20b184', CALL)
RAW_PIN = '99dc82163edf9338532f436408de12d6395c8fd675cfce956e735356f393e310'
PREPARED_PIN = 'bc94103d8c0038a4a060e14f3f33386f7c2fa3d4ab27cbf411e3a7aaba177fcd'
STAGE = re.compile(r'^L20b0b5:[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x20b0f8u\))', re.M)
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
PUSH = re.compile(r's\.push\((0x20b0(?:f0|f5|f6|f7)u),')
SITE = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\);')
CHILD = re.compile(r'^[^\n]*s\.instruction_literal\(0x20b0f8u\);', re.M)
CHILD_LABEL = 'L_vehicle_descriptor_query_child'


def exit_label(pc):
    return CHILD_LABEL if pc == CALL else f'L{pc}'


def prepared_reference(canonical):
    owner = contact_filter.original(canonical)
    stage = STAGE.search(owner)
    if stage is None:
        raise ValueError('Vehicle query gate is missing')
    labels = set(re.findall(r'^L([0-9a-f]+):', stage[0], re.M))
    outer = owner[:stage.start()] + owner[stage.end():]
    inbound = Counter(pc for pc in re.findall(r'goto L([0-9a-f]+);', outer) if pc in labels)
    outbound = Counter(pc for pc in re.findall(r'goto L([0-9a-f]+);', stage[0]) if pc not in labels)
    prepared, count = CALLBACK.subn(r's.instruction_literal(\1);', stage[0])
    if (digest(stage[0]) != RAW_PIN or digest(prepared) != PREPARED_PIN or count != 21
            or inbound != {ENTRY: 1, RECHECK: 1} or outbound != {'20b193': 1, '20b184': 2}):
        raise ValueError('Vehicle query gate source or joins changed')
    return prepared


def atomic_fallback(prepared):
    retained, count = PUSH.subn(r'halo2::native_two_bone_solve::push_word(s,\1,', prepared)
    if count != 4:
        raise ValueError('Vehicle query gate push frame changed')
    return retained


def bound_stage(canonical):
    prepared = prepared_reference(canonical)
    sites = SITE.findall(prepared)
    entries = (ENTRY, RECHECK)

    def hook(pc):
        cases = ''.join(f'case 0x{site}u: goto L_descriptor_query_resume_{site}; ' for site in sites if site != pc)
        cases += ''.join(f'case 0x{site}u: goto {exit_label(site)}; ' for site in EXITS)
        return (f'switch ({DETAIL}::bridge(s,0x{pc}u)) {{ case 0: break; {cases}'
                'default: throw std::logic_error("Unknown vehicle descriptor query continuation"); } ')

    def insert_label(match):
        line, marker = match[0], match[1]
        pc = SITE.search(marker)[1]
        resume = f'L_descriptor_query_resume_{pc}: '
        if pc in entries:
            # Keep the entry and callback on the same line for the neighboring filter's exact boundary.
            return line.replace(marker, hook(pc) + resume + marker, 1)
        return resume + line

    prepared = atomic_fallback(prepared)
    labeled, count = re.subn(r'^[^\n]*(s\.instruction_literal\(0x[0-9a-f]+u\);)', insert_label, prepared, flags=re.M)
    if count != len(sites):
        raise ValueError('Vehicle query gate continuation sites changed')
    return labeled


def install(canonical, output):
    owner = OWNER.search(output)
    if not owner:
        raise ValueError('Vehicle query gate owner is missing')
    owned = owner[0]
    prepared = STAGE.search(owned)
    converted = bound_stage(canonical)
    edge = calls.bound_call(*calls.DESCRIPTOR_CALLS[0])
    if prepared is None or owned.count(edge) != 1 or output.count(contact_filter.INCLUDE) != 1:
        raise ValueError('Vehicle query gate filter or retained child changed')
    if output.count(INCLUDE) == 1:
        if prepared[0] == converted and CHILD.search(owned)[0].startswith(CHILD_LABEL+': '):
            return output, ['20f9b5']
        raise ValueError('Bound vehicle query gate changed')
    if output.count(INCLUDE) or prepared[0] != prepared_reference(canonical):
        raise ValueError('Prepared vehicle query gate changed')
    owned = owned[:prepared.start()]+converted+owned[prepared.end():]
    owned, count = CHILD.subn(CHILD_LABEL+r': \g<0>', owned)
    if count != 1:
        raise ValueError('Vehicle query child continuation changed')
    output = output[:owner.start()]+owned+output[owner.end():]
    return output.replace(contact_filter.INCLUDE,contact_filter.INCLUDE+INCLUDE,1), ['20f9b5']
