"""Bind the TU1.5 selected-body filter and its actual vector providers."""

import hashlib

from native_biped_impulse_selection_replacements import INCLUDE as ANCHOR

HEADER = 'src/gameplay/units/native_tu15_biped_impulse_body.hpp'
ACTIVATION_KEYS = 'src/physics/native_tu15_activation_services.cpp'
INCLUDE = '#include "gameplay/units/native_tu15_biped_impulse_body.hpp"\n'
START, CONTINUE = 'L1cd9c2: ', 'L1cda5a: '
BOUND = '''L1cd9c2: {
    native_tu15_biped_impulse_body::BodyImpulse body{s,
        [](auto &v, auto target, auto site) { dispatch(v, target, site, false); }};
    if (!body.admit_row()) goto L1cdb32;
    body.apply_vectors([](auto &v) { run_1d9410(v); }, [](auto &v) { run_1d9360(v); });
}
'''
REFERENCE = '#if 0  // Retained source reference for the Marine body impulse audit.\n'
END = '#endif\n'
PINS = frozenset(('47469f06d341cd6e3f8020dbae7e1d4448e29cc4a71576479cb7a380f46a0393',
                  'b17fa9cdb230ea783354205aef1a1417f649c832daca09c8704221a7afed2e7f'))


def authenticate(raw):
    if not raw.startswith(START) or hashlib.sha256(raw.encode()).hexdigest() not in PINS:
        raise ValueError('Authenticated Marine body impulse changed')


def strip(source):
    if INCLUDE not in source:
        return source
    wrapper = BOUND + REFERENCE
    assert source.count(INCLUDE) == source.count(wrapper) == 1
    before, archive = source.split(wrapper, 1)
    raw, continuation = archive.split(END, 1)
    authenticate(raw)
    assert continuation.startswith(CONTINUE)
    return (before + raw + continuation).replace(INCLUDE, '', 1)


def install(source):
    if source != strip(source):
        return source
    assert all(source.count(anchor) == 1 for anchor in (ANCHOR, START, CONTINUE))
    start, finish = source.index(START), source.index(CONTINUE)
    raw = source[start:finish]
    authenticate(raw)
    bound = source[:start] + BOUND + REFERENCE + raw + END + source[finish:]
    return bound.replace(ANCHOR, ANCHOR + INCLUDE, 1)
