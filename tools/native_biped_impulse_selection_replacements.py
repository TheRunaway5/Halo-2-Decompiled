"""Install the original inactive wake gate and all-component selection."""

import hashlib

from native_biped_impulse_component_replacements import INCLUDE as ANCHOR
from native_biped_impulse_receiver_replacements import marker

HEADER = 'src/gameplay/units/native_tu15_biped_impulse_selection.hpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_impulse_selection.hpp"\n'
REFERENCE = '#if 0  // Retained reference for the biped impulse activation audit.\n'
END = '#endif\n'
WAKE = ('    native_tu15_biped_impulse_selection::wake_inactive_component(s,\n'
        '        [](auto &v) { run_1d9f10(v); });\n')
SELECT = ('L1cd99a:\n'
          '    native_tu15_biped_impulse_selection::select_all_component_rows(s);\n')
SLICES = (
    (marker(0x1cd966), 'L1cd96f: ', WAKE,
     ('f859c37ee37b3a01421cd4599afbbc91123f04741cd6aba47d5fdee123bcdd65',
      '5ecf8b41cd66e93af9ed42836d7a556354bd20968cdb20e962a513d4d1ec76e6')),
    ('L1cd99a: ', 'L1cd9b0: ', SELECT,
     ('4cced4b9b39726f95ffce553e1877faf5a7714aaa13f7e4fccc84b3fa4257c09',
      '3e40cc9def87c2e22d9daef25f03626dd20cd0980569038bd494ebde48fb44f2')),
)


def authenticate(source, beginning, pins):
    assert source.startswith(beginning) and hashlib.sha256(source.encode()).hexdigest() in pins


def strip(source):
    if INCLUDE not in source:
        return source
    assert source.count(INCLUDE) == 1
    for beginning, finish, bound, pins in SLICES:
        wrapper = bound + REFERENCE
        assert source.count(wrapper) == 1
        before, archive = source.split(wrapper, 1)
        raw, continuation = archive.split(END, 1)
        authenticate(raw, beginning, pins)
        assert continuation.startswith(finish)
        source = before + raw + continuation
    return source.replace(INCLUDE, '', 1)


def install(source):
    if INCLUDE in source:
        assert strip(source) != source
        return source
    assert source.count(ANCHOR) == 1
    for beginning, finish, bound, pins in SLICES:
        assert source.count(beginning) == source.count(finish) == 1
        first, last = source.index(beginning), source.index(finish)
        original = source[first:last]
        authenticate(original, beginning, pins)
        source = source[:first] + bound + REFERENCE + original + END + source[last:]
    return source.replace(ANCHOR, ANCHOR + INCLUDE, 1)
