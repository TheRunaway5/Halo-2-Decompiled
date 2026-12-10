"""Bind the integer vehicle contact-matching loop and its descriptor advances."""

from collections import Counter
import re

import native_vehicle_explicit_calls_replacements as vehicle_calls
from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_filter_20f9a0.hpp"\n'
DETAIL = 'halo2::native_vehicle_contact_filter_20f9a0_detail'
SPANS = (
    ('20b0a0', '20b0b5', 5, '867a04d67f60ab2aea3299b30d90228086bad4d1a45501b2a41ea0cf91f70bb1',
     '124806d9cbddee7bbc4f8057c3cf1f022dbb1a641c4ff51de477381629162db1', ('20b1b0', '20b0b5')),
    ('20b193', '20b19d', 3, '530b31f90aee6fdb90c45edaae7253c999251c8e182471c0ca00514e1754e7c7',
     '17cdd203b5a93289f046bd31938e0fcec3bff7206f689247c1b12af837f6c304', ('20b01a',)),
    ('20b19d', '20b24c', 52, '935f05c1d64e0508b99c43e044c55e52d7adc1928888256e21f593df89d5a318',
     'e4a2aaef84a0477d3cdbac33d9948ad3dc94e98a8a7e4fddce81acaad792b9cb', ('20b24c', '20b0b5')),
    ('20b251', '20b25b', 3, '7d223fa2e2425910e56a982093b8300a8460ca6885a47c3add1f83a5ab826648',
     '4a6b97a011f2ff604312a7cb459b4747cb61990122dc163e5ebb7af5f2d00742', ('20b01a',)),
)
EXTRA_ENTRY = '20b1b0'
CALLS = (('20b0f8', '229a90', '20b0fd', '22e390'), ('20b17f', '22b5a0', '20b184', '22fea0'),
         ('20b24c', '22c5b0', '20b251', '230eb0'))
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')


def span(owner, index):
    first, last, *_ = SPANS[index]
    lo = re.search(rf'^.*instruction(?:_literal)?\(0x{first}u\)', owner, re.M).start()
    if index == 3:
        hi = owner.index('L20b25b:', lo)
    else:
        hi = re.search(rf'^.*instruction(?:_literal)?\(0x{last}u\)', owner, re.M).start()
    return slice(lo, hi)


def original(canonical):
    owner = OWNER.search(canonical)[0]
    if canonical.count('case 0x209a50u:return 0x20e350u;') != 1:
        raise ValueError('Vehicle 20F9A0 dispatcher changed')
    for site, target, resume, actual in CALLS:
        edge = (f'const auto target=selected(0x{target}u,s.image);'
                f's.push(0x{site}u,selected(0x{resume}u,s.image));dispatch(s,target,0x{site}u,false);')
        if owner.count(edge) != 1 or canonical.count(f'case 0x{target}u:return 0x{actual}u;') != 1:
            raise ValueError(f'Vehicle 20F9A0 neighboring child {site} changed')
    return owner


def prepared_reference(canonical, index):
    owner = original(canonical)
    interval = span(owner, index)
    stage = owner[interval]
    _, _, sites, raw, prepared, _ = SPANS[index]
    labels = set(re.findall(r'^L([0-9a-f]+):', stage, re.M))
    outer = owner[:interval.start] + owner[interval.stop:]
    inbound = Counter(pc for pc in re.findall(r'goto L([0-9a-f]+);', outer) if pc in labels)
    expected = ({}, {'20b193':2}, {EXTRA_ENTRY:1}, {})[index]
    literal, count = CALLBACK.subn(r's.instruction_literal(\1);', stage)
    if count != sites or digest(stage) != raw or digest(literal) != prepared or inbound != expected:
        raise ValueError(f'Vehicle 20F9A0 native area/fallback {index} changed')
    return literal


def exit_label(pc):
    return 'L_contact_filter_apply_match' if pc == '20b24c' else f'L{pc}'


def bound_stage(canonical, index):
    entry, _, _, _, _, exits = SPANS[index]
    stage = prepared_reference(canonical, index)
    sites = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)', stage)
    entries = (entry, EXTRA_ENTRY) if index == 2 else (entry,)

    def hook(pc):
        cases = ''.join(f'case 0x{site}u: goto L_contact_filter_resume_{site}; ' for site in sites if site != pc)
        cases += ''.join(f'case 0x{site}u: goto {exit_label(site)}; ' for site in exits)
        return (f'switch ({DETAIL}::bridge(s,0x{pc}u)) {{ case 0: break; {cases}'
                'default: throw std::logic_error("Unknown vehicle filter continuation"); } ')

    for pc in sites:
        before = re.compile(rf'^([^\n]*)(s\.instruction_literal\(0x{pc}u\);)', re.M)
        if pc in entries:
            resume = f'L_contact_filter_resume_{pc}: ' if index == 2 else ''
            replacement = rf'\1{hook(pc)}{resume}\2'
        else:
            replacement = rf'L_contact_filter_resume_{pc}:\n\1\2'
        stage, count = before.subn(replacement, stage)
        if count != 1:
            raise ValueError(f'Vehicle 20F9A0 resume PC {pc} changed')
    return stage


def install(canonical, output):
    owner = OWNER.search(output)
    owned = owner[0]
    for site, target, _resume, actual in CALLS:
        edge = vehicle_calls.bound_call(int(site,16),int(target,16),int(actual,16))
        if owned.count(edge) != 1:
            raise ValueError(f'Vehicle 20F9A0 prepared child {site} changed')
    child = re.compile(r'^[^\n]*s\.instruction_literal\(0x20b24cu\);', re.M)
    label = f'{exit_label("20b24c")}: '
    existing = owned.count(DETAIL+'::bridge')
    if existing == 5 and output.count(INCLUDE) == 1:
        bound = [bound_stage(canonical,index) for index in range(len(SPANS))]
        if (child.search(owned)[0].startswith(label)
                and all(owned[span(owned,index)] == stage for index,stage in enumerate(bound))):
            return output, ['20f9a0']
        raise ValueError('Vehicle 20F9A0 bound area changed')
    if existing or INCLUDE in output or output.count(vehicle_calls.INCLUDE) != 1:
        raise ValueError('Vehicle 20F9A0 partially bound')
    for index in reversed(range(len(SPANS))):
        interval = span(owned, index)
        if owned[interval] != prepared_reference(canonical,index):
            raise ValueError(f'Vehicle 20F9A0 selected area {index} changed')
        owned = owned[:interval.start]+bound_stage(canonical,index)+owned[interval.stop:]
    owned, count = child.subn(label + r'\g<0>', owned)
    if count != 1:
        raise ValueError('Vehicle 20FB4C child instruction changed')
    output = output[:owner.start()]+owned+output[owner.end():]
    return output.replace(vehicle_calls.INCLUDE, vehicle_calls.INCLUDE + INCLUDE, 1), ['20f9a0']
