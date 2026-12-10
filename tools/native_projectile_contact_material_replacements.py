"""Bind the TU1.5 projectile impact material and incidence phases."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_material.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_material'
PHASES = {
    'ffe71': ('ffe7d', 'select_damage_path_scale',
              '0a39e39b7f43018b44892930c621930e6da1efc674ca4278caf8e6e2cc738873',
              '86f4673d58b42f13928751f233f97738dac9b07c0799139287cff367d3bd99ed'),
    'ffe7d': ('ffe83', 'save_damage_path_scale',
              '2e884472c4a0c4019153118056cd7e41d941e0eff17a987e261f083db7db5ad9',
              'b408ad787e9d6178de4a8958d912b6e4f6a2650d6cb9fc5def7c3fd181c8d8f2'),
    'ffe83': ('ffeb4', 'publish_and_prepare_lookup',
              'ce578aac19e5a84a03d594ec2d79deb5eaebf1b71ab8c4d8264edb11a6e2ea0a',
              '52c2d7351bc577412a89a66edfb65ef2f90492fe73a18c2ac7bfa47dd833ccf3'),
    'ffeb9': ('ffef8', 'prepare_incidence',
              '2753bcd92e532b97a38ec6319355992e22c03533438468a2fe61939ac783c974',
              '0a59ed74bdc58ee9c58de435398780fafd7ae2c9b8d0946201786b868bb85431'),
    'fff39': ('fff3f', 'prepare_contact_angle',
              '2ab26f56650dcacd9e498f27353e7ed0ed37ffa113ef7dbe6039dbe5adb14082',
              '5b856347701e535e79dc843d58a1ae0535cb78f137a9874de1da73fda1a8054f'),
    'fff44': ('fff64', 'needs_speed_jitter',
              '168f30cc224540e66f328b2cc66fced405ea8ad60c64b09d370d6c449f077f2d',
              'e040f1b91b1005565ae2314748a1f444f785e1f98d7089c50f24f461557cb78d'),
}
LABELS = ('ffe71', 'ffe7d', 'ffe83', 'fff39')


def bound(entry, name):
    label = f'L{entry}:\n' if entry in LABELS else ''
    call = f'{DETAIL}::{name}(s)'
    statement = f'if ({call}) goto Lfff39;' if entry == 'ffeb9' else f'{call};'
    if entry == 'fff44':
        statement = f'if (!{call}) goto Lfffb0;'
    return f'{label}    {statement}\n'


def span(entry, end, name):
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end, PHASES[end][1]))
    return re.compile(r'^(?:' + first + '|' + re.escape(bound(entry, name)) +
                      r')[\s\S]*?(?=^(?:' + stop + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, name, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end, name)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile contact material phase changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        labels = set(re.findall(r'^L([0-9a-f]+):', literal, re.M))
        if digest(literal) != literal_pin or labels != ({entry} if entry in LABELS else set()):
            raise ValueError(f'Original projectile contact material entry changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Prepared projectile contact material phase changed at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile contact material owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
