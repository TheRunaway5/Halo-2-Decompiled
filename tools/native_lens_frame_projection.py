"""Bind the complete fixed-image TU1.5 lens sampler, flare and projection owners."""

from native_lens_draw_device_state_replacements import PUBLIC_PIN, SELECTED_PIN
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_frame_projection.hpp"\n'
DETAIL = 'halo2::native_lens_frame_projection'
CANONICAL = 'fe7fd6b301a6fd0e9f958b0d4dcd14e0a47c41c821df81657f96240670d2025f'
# The complete canonical unit also authenticates the selected operand and
# branch resolvers, dispatch ownership and external call sites. Each pin
# below is for the actual prepared body before inserting a native route.
OWNERS = {
    '12310': ('0e48ab783fcc8355c18251190a831aab2e5ba14f03ed265f1e879bbb7b7b7815',
              'resource<3>(dispatch)', ('1234c', '1235b')),
    '12360': ('e66bb0cd15b5f8808ae802c6c47273e83c238d6e751a599619bc1dc6a329e37b',
              'resource<2>(dispatch)', ('1239c', '123ab')),
    '14370': ('8f80ba11535069d3c1b024b874e2fb403ead2194ff7d8977860f81e777093e83',
              'publish_bitmap(run_12310)', ('1437e',)),
    '14540': ('9dfe85750f11f9326a2810f5f17fe72b4331ab5ed16d248cdd4110ae3559efaf',
              'select_bitmap(run_13a030,run_12360,run_14370)', ('1457d', '14587', '145ab', '145b9')),
    '47fc0': ('bed938ddc8f093d11479377fd6960a0f5fed1626a0596528a4f72e3897f23c58',
              'set_stage(run_14540,run_14460,run_47e90)', ('47fd2', '47fe2', '47ff4')),
    '47e90': ('8f02fece991e196a819766f8412112a21e1988603b21c0255ae019e956db4b6b',
              'sampler()', ()),
    '2e3d0': ('1079a0627ead3df3c0f1e882f83348d68bddf4a9edbc338ed63aa9d8b5c4086a',
              'unpack_flare(run_1346c0)', ('2e4cb',)),
    '134a50': ('9e2de313b3a0c23b92fedd02f1d67c0185809afcfcb7d416428448a998b4ef11',
               'pack_argb()', ()),
    '2f2b0': ('deeb80e9b6023289925347cf75f6093acecdf94b5f7096a0b17a9da3c6738c96',
              'rotation(canonical_branch,native_fpatan,native_single_spill)', ()),
}


def bind(owner, name, method, resumes):
    declaration = f'static void run_{name}(WorldState &s) {{\n'
    if not owner.startswith(declaration):
        raise ValueError(f'Lens projection declaration changed at {name}')
    body = owner[len(declaration):]
    # Intrinsics allow a compiler to swap two NaN operands. The retained
    # path follows the Xbox destination order too.
    if name in ('2f2b0', '2e3d0'):
        for op in ('mul', 'add'):
            body = body.replace(f'_mm_{op}_ss(', f'{DETAIL}::{op}_ss(')
    routes = []
    for pc in resumes:
        instruction = f's.instruction_literal(0x{pc}u);'
        label = f'L{pc}: '
        if body.count(instruction) != 1:
            raise ValueError(f'Lens projection return site {pc} changed')
        if label + instruction not in body:
            body = body.replace(instruction, label + instruction, 1)
        routes.append(f'    case 0x{pc}u: goto L{pc};\n')
    return (declaration + f'    switch ({DETAIL}::Frame<WorldState>{{s}}.{method}) {{\n'
            '    case 0u: return;\n'
            '    case 0xffffffffu: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected TU1.5 lens projection continuation");\n'
            '    }\n' + body)


def install(canonical, prepared):
    if (digest(canonical) != CANONICAL or INCLUDE in prepared or
            digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN):
        raise ValueError('TU1.5 lens projection unit or public entry changed')
    for name, (pin, method, resumes) in OWNERS.items():
        original = function(canonical, 'run_' + name)
        require_selected_identity(canonical, original, (SELECTED_PIN,))
        owner = function(prepared, 'run_' + name)
        if digest(owner) != pin or prepared.count(owner) != 1:
            raise ValueError(f'Prepared lens projection owner {name} changed')
        prepared = prepared.replace(owner, bind(owner, name, method, resumes), 1)
    return INCLUDE + prepared
