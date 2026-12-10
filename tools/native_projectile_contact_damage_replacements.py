"""Bind the TU1.5 point, motion and direct-contact damage argument staging."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_contact_material_replacements import bound as DAMAGE_PATH_SCALE
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_damage.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_damage'
PHASES = {
    'ffd65': ('ffd74', 'prepare_damage_record',
              '2cca8c3b20a5bf9825f93472078841d6d397939ac83dbd6bd8934043e5e3eedb',
              '475bc994ab2740165a3280a8c49a023d455b119794c80065d4ff2f5edfd19cc7'),
    'ffd79': ('ffdbd', 'set_damage_record_fields',
              'b96ee8d66b81a94ffc7cd01d120923c3e12f90356671f94e941564050bdcb490',
              'eca63f51b7040868c152b0b32d7751618a52691aea5551bc3bea8f7f2c406bb9'),
    'ffdc2': ('ffe27', 'stage_contact',
              '018006926d83db97984395303fe97425b3fdb5913e470cc1f6b151b3337beac1',
              '86205b5e31447954e1204e7e8ccaf01f86e49ed1fbd4e9a1f4cdd8c08456dd95'),
    'ffe27': ('ffe2c', 'normalize_damage_direction',
              'ed7bf07a78146b100e44b158fedc2720711abeae5c35c31bdceb16a14714c969',
              'c3edb209d88c0f51ac21f589c981ec3ddf2e67d23af3cfa1b45076c17d80c349'),
    'ffe2c': ('ffe4e', 'prepare_direct_damage_arguments',
              '2284016d0842f7a89098f6732501b68d4dc921df762b1eaaf56ba4cbd2225b33',
              'e63e4d51e35816712af083804b52d61fad7163ec121443571e4ae33a644a4453'),
    'ffe53': ('ffe5b', 'prepare_material_validation',
              '757e3a5ad7b4edf5c7ad69376fc137dc0f804b015a6e449d1e7e5c36abfc41da',
              '8f2e6205e94a059b79439f1e89b920b8c97340aebd0ce96a92594a2ad703abeb'),
    'ffe60': ('ffe71', 'apply_validated_material',
              '39ad7bc6c4c6db143c7031cf9262fe8f1bc46bb9bbcc386f49b20d43c78f13e2',
              'b3f63ba258845675a00833961b15a0ce1534f946d70848fb9f2b80880a64195b'),
}


def bound(entry, name):
    label = f'L{entry}:\n' if entry == 'ffd65' else ''
    return f'{label}    {DETAIL}::{name}(s);\n'


def span(entry, end, name):
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end, PHASES[end][1]))
    if end == 'ffe71':
        stop += '|' + re.escape(DAMAGE_PATH_SCALE(end, 'select_damage_path_scale'))
    return re.compile(r'^(?:' + first + '|' + re.escape(bound(entry, name)) + r')[\s\S]*?(?=^(?:' + stop + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, name, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end, name)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile contact-damage phase changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        labels = [entry] if entry == 'ffd65' else []
        if digest(literal) != literal_pin or re.findall(r'^L([0-9a-f]+):', literal, re.M) != labels:
            raise ValueError(f'Original projectile contact-damage entry changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Prepared projectile contact-damage phase changed at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile contact-damage owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
