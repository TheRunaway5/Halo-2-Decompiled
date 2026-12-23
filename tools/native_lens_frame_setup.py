"""Specialize the TU1.5 Lens Draw setup after its existing world-pass handoff."""

from native_lens_draw_device_state_replacements import PUBLIC_PIN, SELECTED_PIN
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_frame_setup.hpp"\n'
DETAIL = 'halo2::native_lens_frame_setup'
# Full canonical and prepared owner pins. 13660 includes the already installed
# 13756 world-pass call. No prepared operand or selected identity is assumed.
PINS = {
    '13660': ('6c3a6ec5947eb1f1912691a71f6a4ec1dccac930e7671281a075e04949c66063',
              '345eb8a2d24f64ff3baad448448975a318beeb927f1687415739c07c7869ec77'),
    '1bdd0': ('1f538b49c074271e11fb5171de5935f086b93f6fea029c12d372cfed864ae362',
              '3823076743edcd03298888b63e4615bd254b78b2a06d2c2843f9b22aec8881d5'),
    '1ccd0': ('8516f79c3a287eec7a4c55ceaad2babb2697e940703e09acb5ef8c52621852df',
              '3684a28781b37d8847978df41d8c54246c0508b6186bd70d6706fbcacf01e40b'),
    '1fd00': ('b7970068cb83df700e8ca0e2498423afcdd308a021b951e34aa82a40ca360bde',
              'e5f3104e7f12ea81c5c4d733e5a73755514110b90145e1063b81e6993d2b451e'),
    '226f0': ('0cb324ce50b00179b52c00ec68b153c59f3a317690ff92c6ed20f94de1745282',
              'd33a85c058be163d2d28610f7697fc12a0e8ef881524dad9c310413eb07cfa6c'),
    '16aa0': ('d6f5cc286c9e7e2dfd23123f253cb1d39c95b0c2543bf2c0f41305a87eb7b2a0',
              'a07b653450e8b1713ed6425ce0c7e935e86c193248eca91a09cecb93a396e48b'),
}
PREFIX = {
    '13660': f'''switch ({DETAIL}::prepare(s,
            [&s] {{ run_1bdd0(s); }},
            [&s] {{ run_1fd00(s); }},
            [&s] {{ run_226f0(s); }},
            [&s] {{ run_16aa0(s); }},
            [&s] {{ run_1de00(s); }},
            [&s](std::uint32_t target, std::uint32_t site) {{ dispatch(s,target,site,false); }})) {{
    case 0: break;
    case 1: return;
    case 0x13756u: goto L13756;
    default: throw std::logic_error("Unexpected lens frame continuation");
    }}''',
    '1bdd0': f'if ({DETAIL}::merge_masks(s)) return;',
    '1ccd0': f'if ({DETAIL}::bind_state(s, [&s] {{ run_4044b0(s); }})) return;',
    '1fd00': f'''switch ({DETAIL}::begin_curve(s)) {{
    case 0: break;
    case 1: return;
    case 0x1fd1du: goto L_lens_curve_1fd1d;
    default: throw std::logic_error("Unexpected lens curve continuation");
    }}''',
    '226f0': f'if ({DETAIL}::full_viewport(s)) return;',
    '16aa0': f'if ({DETAIL}::special_mode(s)) return;',
}


def install(canonical, prepared):
    if INCLUDE in prepared or digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN:
        raise ValueError('Lens setup public owner changed or already bound')
    for key, (original_pin, prepared_pin) in PINS.items():
        name = 'run_' + key
        raw = function(canonical, name)
        owner = function(prepared, name)
        start = f'static void {name}(WorldState &s) {{\n'
        if digest(raw) != original_pin:
            raise ValueError(f'Canonical lens setup owner {key} changed')
        require_selected_identity(canonical, raw, (SELECTED_PIN,))
        if digest(owner) != prepared_pin or not owner.startswith(start):
            raise ValueError(f'Prepared lens setup owner {key} changed')
        replacement = owner.replace(start, start + '    ' + PREFIX[key] + '\n', 1)
        if key == '1fd00':
            # The active curve owns the already-pushed ECX slot and CL result.
            first = 's.instruction_literal(0x1fd1du);'
            if replacement.count(first) != 1:
                raise ValueError('Lens curve continuation changed')
            replacement = replacement.replace(first, 'L_lens_curve_1fd1d: ' + first, 1)
        prepared = prepared.replace(owner, replacement, 1)
    return INCLUDE + prepared
