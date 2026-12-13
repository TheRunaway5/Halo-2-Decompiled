"""Bind the TU1.5 CRT floor, control-word, rounding and classification owners."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDES = ('#include "physics/runtime/native_tu15_crt_floor.hpp"\n',
            '#include "physics/runtime/native_tu15_crt_double_category.hpp"\n')
LENS_RESOLVER = 'a7bd76b9b8bd28d78dc6b7de16182c64d7643a9236d4818749515d964494ac31'
LIVE_PINS = {
    '32b199': ('ff9a52d5434c986d87a9525b7b308f91a828044f4b073e9e34448052922fd30a',
               'bc3e8fbfb7930936b99b62ad2828859d731bb135c3c0d2c781a7a42f1a4fc0e2'),
    '32ece9': ('e29cc3f020c4d53a4ff65e9e8b0e0880df0622b24f45cf785bf3a5e7d2d69276',
               '3ce9c77be22e5ff36db425148c251d060591630cd17b749bff50ebb5fead3ea8'),
    '32eb88': ('35aea9b1fa8540d960ddd48ce37247c30fc009d34c6dec35d504a899443e8186',
               'c0b5a3d5df11ba8cd804facbbf222a79bc4de410b4c5337d74c23ce2425e49ed'),
    '32ebc3': ('c9a2c60363741c5f80bad152357f1d5a3794436bf2fe8a46b21e16ac3be735c8',
               '620435b20d521273cf41851500ae2745429bca9a7c4a4b62bd989c292a2e24e3'),
}
LENS_PINS = {
    '32b199': ('fa2633946b6c0a233cfcab7fe6dc0e0944d37d3b8c1adf7b6c246050b198dc7d',
               'e5f4ba6cf7a042309a170bf2611b349aecb21939ea785839afcfd3f98686fbcb'),
    '32ece9': ('cfab4c957926152e06939e8c074530280a55713e497b5592f1163295b6a9ae1d',
               '3ce9c77be22e5ff36db425148c251d060591630cd17b749bff50ebb5fead3ea8'),
    '32eb88': ('1e31c8964dc89fe80caeaca55948502b64034ac110c4ddf07bf3182a60910645',
               '3df4ec71a3f302f4b2f9ea8aba5644dd5ce0fbcb39dce07c507ae78e74c2d69d'),
    '32ebc3': ('c2ebf437bd1bbd0258888b93ca548496fe40020fd0360e4014a28da33921d377',
               '620435b20d521273cf41851500ae2745429bca9a7c4a4b62bd989c292a2e24e3'),
}


def replacement(name, updates_spill_c1, *, literal=True):
    if name == '32ebc3':
        return (f'static void run_{name}(WorldState &s) {{\n'
                '    halo2::native_tu15_crt_double_category::'
                f'classify<{str(literal).lower()}>(s);\n'
                + PARTITIONED_NATIVE_OWNER_END)
    # LiveSupport and LensQuery preserve their distinct x87 store policies.
    spill = ('native_double_spill' if updates_spill_c1 else
             '[](long double value, std::uint16_t &) { return native_double_spill(value); }')
    overrides = {
        '32b199': (f'floor(s, native_read64, {spill},\n'
                   '        run_32ece9, run_32eb88, run_32ebc3, run_32ea95, run_32eae8);'),
        '32ece9': ('set_control' + ('' if literal else '<false>') +
                   '(s, native_control_word, native_load_control_word);'),
        '32eb88': f'round_current(s, native_read64, {spill}, native_frndint);',
    }
    return (f'static void run_{name}(WorldState &s) {{\n'
            f'    halo2::native_tu15_crt_floor::{overrides[name]}\n'
            + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output, *, lens_query, literal=True):
    pins = LENS_PINS if lens_query else LIVE_PINS
    if not literal:
        pins = {name: pins[name] for name in ('32ece9', '32ebc3')}
    for name, (original_pin, prepared_pin) in pins.items():
        entry = 'run_' + name
        original = function(canonical, entry)
        prepared = function(output, entry)
        if digest(original) != original_pin:
            raise ValueError(f'Canonical TU1.5 CRT floor owner {name} changed')
        if lens_query:
            require_selected_identity(canonical, original, {LENS_RESOLVER})
        native = replacement(name, lens_query, literal=literal)
        if prepared == native:
            continue
        if digest(prepared) != (prepared_pin if literal else original_pin):
            raise ValueError(f'Prepared TU1.5 CRT floor owner {name} changed')
        output = output.replace(prepared, native, 1)
    for include in INCLUDES:
        if include not in output:
            output = include + output
    return output, list(pins)
