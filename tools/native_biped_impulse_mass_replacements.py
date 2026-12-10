"""Bind the original attached-object impulse scaling in its engine callers."""

import hashlib
import re

from native_biped_impulse_receiver_replacements import marker
from native_biped_marker_selection_replacements import INCLUDE as ANCHOR

HEADER = 'src/gameplay/units/native_tu15_biped_impulse_mass.hpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_impulse_mass.hpp"\n'
START, CONTINUE = marker(0x1cd8ae), 'L1cd961: '
BOUND = '    native_tu15_biped_impulse_mass::AttachedImpulse{s}.scale();\n'
REFERENCE = '#if 0  // Retained original attached impulse scaling for comparison.\n'
END = '#endif\n'
PINS = frozenset(('d76f0ecb8bd19b76d23c2020687b25cd8f8061b31031b585537790dd278b88c7',
                  '7e0008e218c21dabd5dc991949a210584933b0daa9880fad6d1c6368ef3a399b'))
LIVE_PREFIX = 's.instruction_literal(0x1cd8aeu);'
LIVE_CALLER = 's.push(0xb98dbu,0xb98e0u);run_1cd7f0(s);'
INSTRUCTION = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')


def authenticate(raw):
    if not raw.startswith(START) or hashlib.sha256(raw.encode()).hexdigest() not in PINS:
        raise ValueError('Authenticated attached impulse scaling changed')


def strip(source):
    if INCLUDE not in source:
        return source
    wrapper = BOUND + REFERENCE
    if source.count(INCLUDE) != 1 or source.count(wrapper) != 1:
        raise ValueError('Attached impulse scaling binding changed')
    before, archive = source.split(wrapper, 1)
    raw, continuation = archive.split(END, 1)
    authenticate(raw)
    if not continuation.startswith(CONTINUE):
        raise ValueError('Real Phantom continuation missing')
    return (before + raw + continuation).replace(INCLUDE, '', 1)


def install(source):
    if source != strip(source):
        return source
    if any(source.count(anchor) != 1 for anchor in (ANCHOR, START, CONTINUE)):
        raise ValueError('Attached impulse scaling owner or continuation missing')
    start, finish = source.index(START), source.index(CONTINUE)
    raw = source[start:finish]
    authenticate(raw)
    bound = source[:start] + BOUND + REFERENCE + raw + END + source[finish:]
    return bound.replace(ANCHOR, ANCHOR + INCLUDE, 1)


def install_live_support(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, None
    if any(canonical.count(anchor) != 1 for anchor in (START, CONTINUE, LIVE_CALLER)) or any(
            prepared.count(anchor) != 1 for anchor in (LIVE_PREFIX, CONTINUE, LIVE_CALLER)):
        raise ValueError('Live Support attached impulse caller or continuation changed')
    raw = canonical[canonical.index(START):canonical.index(CONTINUE)]
    authenticate(raw)
    start, finish = prepared.index(LIVE_PREFIX), prepared.index(CONTINUE)
    selected = prepared[start:finish]
    if selected != INSTRUCTION.sub(r's.instruction_literal(\1);', raw):
        raise ValueError('Prepared Live Support attached impulse scaling changed')
    return INCLUDE + prepared[:start] + BOUND + prepared[finish:], hashlib.sha256(selected.encode()).hexdigest()
