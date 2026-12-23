"""Compose the prepared TU1.5 LiveSupport contact and response phases."""
import re

from native_frame_move_contacts import body, calls, digest

ENTRY = 'ffa60'
HEADER = '#include "physics/runtime/native_tu15_frame_impact.hpp"\n'
DESCRIPTION = 'Contact material, response, incidence and ordered effect submission'
SOURCE = 'e908f3fd83dbd00ab769d7601919083086c1cd652793667ce780cb890a6f1654'
PREPARED = '333c8c0745a00cc6f8590512ba01bc3de492ac6a5115df7e49f9d69410527135'

# Retained phase boundaries following a provider. The other labels are
# either already present, or begin with the original literal instruction.
PHASES = {
    'ffd79': 'contact_damage::set_damage_record_fields',
    'ffdc2': 'contact_damage::stage_contact',
    'ffe2c': 'contact_damage::prepare_direct_damage_arguments',
    'ffe53': 'contact_damage::prepare_material_validation',
    'ffe60': 'contact_damage::apply_validated_material',
    'ffeb9': 'contact_material::prepare_incidence',
    'fff44': 'contact_material::needs_speed_jitter',
    '1007ec': 'effect_frame::prepare_transform',
    '100803': 'effect_packet::clamp_scales',
}
EXISTING = {'100192', '100533', '10070c', '100b85', '100c21'}


def authenticate(canonical):
    import native_projectile_impact_presentation_replacements as presentation
    callee = presentation.function(canonical, 'run_1027d0')
    if presentation.digest(callee) != presentation.RAW_PIN:
        raise ValueError('Changed TU1.5 impact presentation callee')
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        raise ValueError('Expected TU1.5 LiveSupport contact source')
    raw = body(canonical, ENTRY)
    if digest(raw) != SOURCE:
        raise ValueError('Changed TU1.5 contact source at FFA60')
    for route in ('break', 'return'):
        if canonical.count(f'case 0xffa60u:run_ffa60(s);{route};') != 1:
            raise ValueError('Changed TU1.5 contact dispatch')
    direct, external, required, after = calls(raw)
    if (len(after) != 26 or len(direct) != 15 or required != ['178e30'] or
            external != ['18b480', '18bbc0', '18cdd0', 'bbbc0']):
        raise ValueError('Changed TU1.5 contact provider edges')
    for name in direct:
        body(canonical, name)
    return direct, external, after


def boundaries(after):
    # The incumbent rotation helper owns 100530, and the finalization
    # helper owns every instruction after 100CF1. MOVSD can enable a trace
    # in a repeat callback and must hand off to the following instruction.
    return sorted((set(after) - {'100530', '100cf6'}) | {'100533', '100ad8'},
                  key=lambda pc: int(pc, 16))


def hook(direct, external, sites):
    choices = ''.join(f'case 0x{name}u:run_{name}(v);return;' for name in direct)
    choices += ('case 0x18b1d0u:if(pc!=0x102850u)throw std::logic_error("Unexpected impact emission");'
                'dispatch(v,target,pc,false);return;')
    choices += ''.join(f'case 0x{name}u:' for name in external)
    choices += 'dispatch(v,target,pc,false);return;case 0x178e30u:v.required(pc,target,false);return;'
    route = ('[](auto &v, std::uint32_t target, std::uint32_t pc){switch(target){' + choices +
             'default:throw std::logic_error("Unknown TU1.5 impact child");}}')
    branches = ''.join(f'case 0x{site}u:goto L{site};' for site in sites)
    return ('switch(halo2::native_update_common::actions::impact::bridge(s,' + route +
            ',canonical_branch)){case 0u:return;case 0xffffffffu:break;' + branches +
            'default:throw std::logic_error("Unknown TU1.5 contact continuation");}\n')


def label(current, sites):
    for pc in sites:
        if pc in EXISTING:
            if current.count(f'\nL{pc}:') != 1:
                raise ValueError(f'Changed TU1.5 contact label {pc}')
            continue
        if pc in PHASES:
            matcher = rf'^    (?:if \(!?)?halo2::native_projectile_{PHASES[pc]}\(s\)'
        else:
            matcher = rf'^s\.instruction_literal\(0x{pc}u\);'
        current, count = re.subn(matcher, rf'L{pc}:\n\g<0>', current, flags=re.M)
        if count != 1:
            raise ValueError(f'Changed TU1.5 contact continuation {pc}')
    return current


def install(canonical, prepared):
    direct, external, after = authenticate(canonical)
    sites = boundaries(after)
    bridge = hook(direct, external, sites)
    current = body(prepared, ENTRY)
    prior = current
    if HEADER in prepared:
        if prepared.count(HEADER) != 1 or current.count(bridge) != 1:
            raise ValueError('Incomplete TU1.5 contact owner')
        prior = prior.replace(bridge, '', 1)
        for site in set(sites) - EXISTING:
            prior = prior.replace(f'\nL{site}:\n', '\n', 1)
    if digest(prior) != PREPARED:
        raise ValueError('Changed TU1.5 contact phases at FFA60')
    expected = label(prior, sites).replace('{\n', '{\n' + bridge, 1)
    if HEADER in prepared:
        if current != expected:
            raise ValueError('Inconsistent TU1.5 contact owner')
    else:
        prepared = HEADER + prepared.replace(current, expected, 1)
    return prepared, {ENTRY: DESCRIPTION}
