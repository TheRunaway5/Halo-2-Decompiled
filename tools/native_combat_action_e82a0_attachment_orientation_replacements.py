"""Bind nine E82A0 orientation argument sites and retain both external children."""

import re

import native_combat_action_e82a0_effect_delta_replacements as delta
from native_combat_action_e82a0_effect_attachment_replacements import JOIN as INGRESS
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e8397'
JOIN = 'L_native_e82a0_e83b0'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_attachment_orientation.hpp"\n'
DETAIL = 'halo2::native_e82a0_attachment_orientation'
ORIGINAL = 'e098c23e5cca6558032c2874d52054482eea4d1cd0be5ca88493b20913b87dde'
PREPARED = 'b81fe8dc91284b566b99041885897eb0730687fd3f7c41d2f57eb8a2e94f6712'
SITES = ('e8397', 'e839c', 'e839e', 'e839f', 'e83a3', 'e83a4', 'e83a8', 'e83a9', 'e83ab')
CALLS = (('e8397', '11fa50', 'e839c'), ('e83ab', 'e18d0', 'e83b0'))
ORIGINAL_CALLBACK_SITE = r'if\(s\.services\.instruction\)\{s\.services\.instruction'
DELTA_START = '    if (halo2::native_e82a0_effect_delta::run(s))'
SPAN = re.compile(
    rf'^(?:{INGRESS}:|{ORIGINAL_CALLBACK_SITE}\(0xe8397u\);)[\s\S]*?'
    rf'(?=^(?:{JOIN}:|{ORIGINAL_CALLBACK_SITE}\(0xe83b0u\);|{re.escape(DELTA_START)}))', re.M,
)


def prepare(raw):
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw)
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', reference)


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('s.push(') != 5 or
            any(reference.count(f'target=0x{target}u;s.push(0x{site}u,0x{resume}u);dispatch(s,target,0x{site}u,false);') != 1
                for site, target, resume in CALLS)):
        raise ValueError('Prepared E8397 orientation sites or external children changed')
    return (f'{INGRESS}:\n'
            f'    if ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            '        dispatch(s,target,site,tail);\n'
            f'    }})) goto {JOIN};\n'
            + reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    delta_raw = delta.SPAN.search(raw)
    if (not original or not current or not delta_raw or digest(original[0]) != ORIGINAL or
            digest(delta_raw[0]) != delta.ORIGINAL or output.count(owner) != 1 or
            owner.count(f'\n{INGRESS}:') != 1):
        raise ValueError('Canonical E8397 orientation or E83B0 continuation changed')
    reference = prepare(original[0])
    bound = bound_stage(reference)
    after = owner[current.end():]
    next_phase = delta.bound_stage(delta.prepare(delta_raw[0]))
    if (current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1 and
            after.startswith(f'{JOIN}:\n' + next_phase)):
        return output, [ENTRY]
    if current[0] != f'{INGRESS}: ' + reference or INCLUDE in output or not after.startswith(next_phase):
        raise ValueError('Prepared E8397 orientation needs its E83B0 native continuation')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + f'{JOIN}:\n' + after, 1), [ENTRY]
