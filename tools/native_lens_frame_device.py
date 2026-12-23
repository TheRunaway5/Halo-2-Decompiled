"""Bind TU1.5 display texture state against the complete Lens Draw owners."""
from native_lens_draw_device_state_replacements import PUBLIC_PIN, SELECTED_PIN
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_frame_device.hpp"\n'
DETAIL = 'halo2::native_lens_frame_device'
PINS = {
    '1cf30': ('21b04174d7dca3a464eadd6034e0ed0df8ef260d1e5daee93d478cbb3bb3c756',
              '822cf42a26c897ca13b29f27e280f334cba50971e0f1082c5f784da231ba14c5'),
    '409ee0': ('e6d681793b9639c83c6665226b02a0672a01bb84bd65851a5f4c178395a41b68',
               '432f5ff7ff05011ce88a27e807da6e42bebfb82d0590dcd89725601983e575c2'),
    '402400': ('7d2b7b715898020ed8c41eca082e8dfcf482ea913edda87d60be3f441c180942',
               '70ed6cd0420c2f88a2d4d896793bda1b29f732ac35e1a20864c9426ec6632c4a'),
    '4054c0': ('9d5f007afb0a47f2e36925c4c9d27d17da87aa79b8680ac7174999d8a5a518ad',
               'be3e9b57eebc0625d36d7d2f3612ca9bd0604f1ce2206177d725906500ef5dd4'),
    '409b60': ('d594224fdabb7552e32fe8ab1805b207c96732f584d84fa7f1828ab88df69824',
               '86e48e8b66297546a399442a49f3ea4cac39d5e9149cd5e08d887d0d2608a013'),
    '40d4e0': ('5e49c308ffa9a3cab321143bb1b71428e79dc15ceaa93aa5278dd11978968a48',
               'e3924e20f7d72e30c0bb5b9b5785827101c389776cab2e69f11238cecf9c1730'),
    '406fe0': ('0f91ce37ff91c524e1d2776a37d5d9aa9ffd593bb338e35a678a879ef1e888e1',
               'c0cfe3dac22be1bbec6317bed2f4077c390463eb51b044f37fa643f7d44c93fd'),
}
DISPATCH = '[&s](std::uint32_t target, std::uint32_t site) { dispatch(s,target,site,false); }'
CALLS = {
    '1cf30': 'commit_textures(s, [&s] { run_402400(s); })',
    '409ee0': 'emit_samplers(s, [&s] { run_406fe0(s); }, native_single_spill, ' + DISPATCH + ')',
    '402400': 'bind_texture(s, ' + DISPATCH + ')',
    '4054c0': 'emit_color(s, ' + DISPATCH + ')',
    '409b60': 'emit_stage_program(s, ' + DISPATCH + ')',
    '40d4e0': 'program_mask(s)',
    '406fe0': 'truncate_bias(s)',
}
# The programmable path consumes a ready stage program. Fixed-function
# synthesis and enabled program rewrites keep their original continuations.
CONTINUATIONS = {'409b60': ('409b6f', '409cd5'), '40d4e0': ('40d504',)}


def install(canonical, prepared):
    if INCLUDE in prepared or digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN:
        raise ValueError('Lens device public owner changed or already bound')
    for key, (original_pin, prepared_pin) in PINS.items():
        name = 'run_' + key
        raw = function(canonical, name)
        owner = function(prepared, name)
        start = f'static void {name}(WorldState &s) {{\n'
        if digest(raw) != original_pin:
            raise ValueError(f'Canonical lens device owner {key} changed')
        require_selected_identity(canonical, raw, (SELECTED_PIN,))
        if digest(owner) != prepared_pin or not owner.startswith(start):
            raise ValueError(f'Prepared lens device owner {key} changed')
        call = DETAIL + '::' + CALLS[key]
        replacement = owner
        if key in CONTINUATIONS:
            lines = [f'switch ({call}) {{', 'case 0: break;', 'case 1: return;']
            for pc in CONTINUATIONS[key]:
                site = f's.instruction_literal(0x{pc}u);'
                if replacement.count(site) != 1:
                    raise ValueError(f'Missing lens device continuation {pc}')
                if f'L{pc}: ' + site not in replacement:
                    replacement = replacement.replace(site, f'L{pc}: ' + site, 1)
                lines.append(f'case 0x{pc}u: goto L{pc};')
            lines += ['default: throw std::logic_error("Unexpected lens device continuation");', '}']
            prefix = '\n    '.join(lines)
        else:
            prefix = f'if ({call}) return;'
        replacement = replacement.replace(start, start + '    ' + prefix + '\n', 1)
        prepared = prepared.replace(owner, replacement, 1)
    return INCLUDE + prepared
