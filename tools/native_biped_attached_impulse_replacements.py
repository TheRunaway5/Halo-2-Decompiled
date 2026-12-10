"""Bind the linked biped's native continuation after the real root lookup."""

import hashlib

from native_biped_impulse_receiver_replacements import INCLUDE as ANCHOR, marker

HEADER = 'src/gameplay/units/native_tu15_biped_attached_impulse.hpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_attached_impulse.hpp"\n'
START, CONTINUE = marker(0x1cd833), marker(0x1cd88e)
BOUND = '''    if (native_tu15_biped_attached_impulse::AttachedImpulse{s}.root_has_no_dependency()) goto L1cdb43;
'''
REFERENCE = '#if 0  // Retained source reference for the linked biped impulse audit.\n'
END = '#endif\n'
PINS = frozenset(('b5429ae198b782718bcc9bd6512ee8a5370f2613d13033516141a6321fd1e46b',
                  '4102a46a00c52bc38abacb15f64e0a7be98896b2df829f5c4eac1fb584ab3c75'))


def authenticate(raw):
    if not raw.startswith(START) or hashlib.sha256(raw.encode()).hexdigest() not in PINS:
        raise ValueError('Authenticated linked biped impulse continuation changed')


def strip(source):
    if INCLUDE not in source:
        return source
    wrapper = BOUND + REFERENCE
    if source.count(INCLUDE) != 1 or source.count(wrapper) != 1:
        raise ValueError('Linked biped impulse binding changed')
    before, archive = source.split(wrapper, 1)
    raw, continuation = archive.split(END, 1)
    authenticate(raw)
    if not continuation.startswith(CONTINUE):
        raise ValueError('Linked biped force entry changed')
    return (before + raw + continuation).replace(INCLUDE, '', 1)


def install(source):
    if source != strip(source):
        return source
    if any(source.count(marker) != 1 for marker in (ANCHOR, START, CONTINUE)):
        raise ValueError('Linked biped impulse owner or continuation missing')
    start, finish = source.index(START), source.index(CONTINUE)
    raw = source[start:finish]
    authenticate(raw)
    bound = source[:start] + BOUND + REFERENCE + raw + END + source[finish:]
    return bound.replace(ANCHOR, ANCHOR + INCLUDE, 1)
