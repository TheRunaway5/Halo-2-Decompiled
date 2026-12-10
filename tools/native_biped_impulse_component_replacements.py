"""Bind the authentic Havok component lookup to the linked biped impulse."""

import hashlib

from native_biped_attached_impulse_replacements import INCLUDE as ANCHOR
from native_biped_impulse_receiver_replacements import marker

HEADER = 'src/gameplay/units/native_tu15_biped_impulse_component.hpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_impulse_component.hpp"\n'
START, CONTINUE = marker(0x1cd894), marker(0x1cd8ac)
BOUND = '    if (native_tu15_biped_impulse_component::resolve(s)) goto L1cd961;\n'
REFERENCE = '#if 0  // Retained source reference for the Havok component lookup.\n'
END = '#endif\n'
PINS = frozenset(('e0cac9a2de013e3ad52263b6d97c599f59a57003376431349cbb7db4926df56f',
                  '572ae0611221898d097fafcb554cd55c0d07d0cf44eb5e0c6a81b4fdce2ccf9c'))


def authenticate(raw):
    if not raw.startswith(START) or hashlib.sha256(raw.encode()).hexdigest() not in PINS:
        raise ValueError('Authenticated Havok component lookup changed')


def strip(source):
    if INCLUDE not in source:
        return source
    wrapper = BOUND + REFERENCE
    if source.count(INCLUDE) != 1 or source.count(wrapper) != 1:
        raise ValueError('Havok component lookup binding changed')
    before, archive = source.split(wrapper, 1)
    raw, continuation = archive.split(END, 1)
    authenticate(raw)
    if not continuation.startswith(CONTINUE):
        raise ValueError('Linked biped mass continuation changed')
    return (before + raw + continuation).replace(INCLUDE, '', 1)


def install(source):
    if source != strip(source):
        return source
    if any(source.count(anchor) != 1 for anchor in (ANCHOR, START, CONTINUE)):
        raise ValueError('Havok component owner or continuation missing')
    start, finish = source.index(START), source.index(CONTINUE)
    raw = source[start:finish]
    authenticate(raw)
    bound = source[:start] + BOUND + REFERENCE + raw + END + source[finish:]
    return bound.replace(ANCHOR, ANCHOR + INCLUDE, 1)
