"""Bind the post-query vehicle result and the following original child frame."""

import re

import native_vehicle_contact_filter_20f9a0_replacements as contact_filter
import native_vehicle_descriptor_query_20f9b5_replacements as first_query
import native_vehicle_explicit_calls_replacements as calls
from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_descriptor_result_20f9fd.hpp"\n'
DETAIL = 'halo2::native_vehicle_descriptor_result_20f9fd_detail'
ENTRY, CALL = '20b0fd', '20b17f'
RAW_PIN = 'f59eda281eb4aab3a4e9945d4a5cf7809381df2479c364200ed3d3a1a1daa130'
PREPARED_PIN = '379d53b1caca5903e3c8db178c0ba1f6f628831fd386064abe5257273d8cabdd'
DATA = (('518444','51df54'),('4650cc','46a16c'),('4652bc','46a35c'))
STAGE = re.compile(r'^.*instruction(?:_literal)?\(0x20b0fdu\)[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x20b17fu\))', re.M)
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
SITE = re.compile(r's\.instruction_literal\(0x([0-9a-f]+)u\);')
PUSH = re.compile(r's\.push\((0x20b17[abc]u),')
CHILD = re.compile(r'^[^\n]*s\.instruction_literal\(0x20b17fu\);', re.M)
CHILD_LABEL = 'L_vehicle_descriptor_result_child'


def prepared_reference(canonical):
    owner = contact_filter.original(canonical)
    stage = STAGE.search(owner)
    if not stage or digest(stage[0]) != RAW_PIN:
        raise ValueError('Original vehicle descriptor result region changed')
    labels = set(re.findall(r'^L([0-9a-f]+):',stage[0],re.M))
    outer = owner[:stage.start()]+owner[stage.end():]
    if labels.intersection(re.findall(r'goto L([0-9a-f]+);',outer)):
        raise ValueError('Original vehicle descriptor result gained an incoming jump')
    text, count = CALLBACK.subn(r's.instruction_literal(\1);',stage[0])
    for old,actual in DATA:
        if canonical.count(f'case 0x{old}u:return 0x{actual}u;') != 1:
            raise ValueError(f'Vehicle descriptor result operand {old} changed')
        text = text.replace(f'selected(0x{old}u,s.image)',
                            f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{actual}u)')
    if count != 33 or digest(text) != PREPARED_PIN:
        raise ValueError('Prepared vehicle descriptor result region changed')
    return text


def retained_reference(prepared):
    pairs = (
        ('s.fp.push(ext(f(r(s.memory,(0x94u+s.gp[4]),4))));',
         f'{DETAIL}::load_duration(s,r(s.memory,(0x94u+s.gp[4]),4));'),
        ('w(s.memory,s.observe,0x20b141u,(0x14u+s.gp[4]),4,integer_spill(s.fp.st(0)));s.fp.pop();',
         f'{DETAIL}::store_rounded_duration(s,(0x14u+s.gp[4]));'),
    )
    for before,after in pairs:
        if prepared.count(before) != 1:
            raise ValueError('Vehicle descriptor result x87 fallback changed')
        prepared = prepared.replace(before,after,1)
    if prepared.count('_mm_mul_ss(s.xmm[1],') != 2:
        raise ValueError('Vehicle descriptor result scalar multiplier changed')
    prepared = prepared.replace('_mm_mul_ss(s.xmm[1],',f'{DETAIL}::multiply_reference(s,s.xmm[1],')
    prepared,count = PUSH.subn(r'halo2::native_two_bone_solve::push_word(s,\1,',prepared)
    if count != 3:
        raise ValueError('Vehicle descriptor result child argument order changed')
    return prepared


def bound_stage(canonical):
    prepared = retained_reference(prepared_reference(canonical))
    sites = SITE.findall(prepared)
    cases = ''.join(f'    case 0x{pc}u: goto L_descriptor_result_resume_{pc};\n' for pc in sites[1:])
    hook = (f'    switch ({DETAIL}::bridge(s)) {{\n'
            f'    case 0: break;\n    case 0x{CALL}u: goto {CHILD_LABEL};\n{cases}'
            '    default: throw std::logic_error("Unknown vehicle descriptor result continuation");\n    }\n')
    for pc in sites[1:]:
        marker = f's.instruction_literal(0x{pc}u);'
        if prepared.count(marker) != 1:
            raise ValueError('Vehicle descriptor result resume label changed')
        prepared = prepared.replace(marker,f'L_descriptor_result_resume_{pc}: {marker}',1)
    return hook+prepared


def install(canonical,output):
    owner = OWNER.search(output)
    if not owner:
        raise ValueError('Vehicle descriptor result owner is missing')
    owned = owner[0]
    stage = STAGE.search(owned)
    both_edges = tuple(calls.bound_call(*edge) for edge in calls.DESCRIPTOR_CALLS)
    if not stage or any(owned.count(edge)!=1 for edge in both_edges) or output.count(first_query.INCLUDE)!=1:
        raise ValueError('Vehicle descriptor result adjacent child ABI changed')
    converted = bound_stage(canonical)
    if output.count(INCLUDE)==1:
        offset = stage.start()-converted.index(f's.instruction_literal(0x{ENTRY}u);')
        if owned[offset:stage.end()]==converted and CHILD.search(owned)[0].startswith(CHILD_LABEL+': '):
            return output, ['20f9fd']
        raise ValueError('Bound vehicle descriptor result changed')
    if output.count(INCLUDE) or stage[0]!=prepared_reference(canonical):
        raise ValueError('Prepared vehicle descriptor result changed')
    owned = owned[:stage.start()]+converted+owned[stage.end():]
    owned,count = CHILD.subn(CHILD_LABEL+r': \g<0>',owned)
    if count != 1:
        raise ValueError('Vehicle descriptor result genuine child continuation changed')
    output = output[:owner.start()]+owned+output[owner.end():]
    return output.replace(first_query.INCLUDE,first_query.INCLUDE+INCLUDE,1), ['20f9fd']
