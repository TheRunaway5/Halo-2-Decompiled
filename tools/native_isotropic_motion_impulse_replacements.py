"""Route the two authenticated DeathCycle motion vtable call sites."""

import hashlib

from native_biped_impulse_body_replacements import INCLUDE as ANCHOR
from native_biped_impulse_receiver_replacements import marker

HEADER = 'src/physics/runtime/native_tu15_isotropic_motion_impulse.hpp'
INCLUDE = '#include "physics/runtime/native_tu15_isotropic_motion_impulse.hpp"\n'
NATIVE = 'native_tu15_isotropic_motion_impulse'
SITES = (
    (0x1d93fa, 'dispatch(s,target,0x1d93fau,false);', 'secondary_entry', 'accumulate_secondary',
     ('925ff4eff7bb9f6c66cf67d51d5cced939a6f376a3e4f94d6a8acfc819c3a9b9',
      'fc6426420d2bc0eaf5fe3d9a56b7c98178fa1c619bb5d9e186073bd7ebe4df98')),
    (0x1d94ce, 's.required(0x1d94ceu,target,false);', 'point_entry', 'apply_point',
     ('55841d2b149beda5e3627fb331c6b58236502201a4886dcf9aa40405372fe76c',
      'a4b8b948a2417a1f8e402632ea786dedc01c777c2a2c055ffe96faeba12eef0a')),
)


def binding(entry, method, continuation):
    return f'if(target=={NATIVE}::{entry}) {{{NATIVE}::MotionImpulse{{s}}.{method}();}} else {continuation}'


def source_line(source, site):
    found = [line for line in source.splitlines(keepends=True) if line.startswith(marker(site))]
    if len(found) != 1:
        raise ValueError(f'DeathCycle motion call changed at {site:x}')
    return found[0]


def authenticate(raw, pins):
    if hashlib.sha256(raw.encode()).hexdigest() not in pins:
        raise ValueError('Authenticated motion call preimage changed')


def strip(source):
    if INCLUDE not in source:
        return source
    assert source.count(INCLUDE) == 1
    for site, continuation, entry, method, pins in SITES:
        current = source_line(source, site)
        bound = binding(entry, method, continuation)
        assert current.count(bound) == 1
        raw = current.replace(bound, continuation, 1)
        authenticate(raw, pins)
        source = source.replace(current, raw, 1)
    return source.replace(INCLUDE, '', 1)


def install(source):
    if strip(source) != source:
        return source
    assert source.count(ANCHOR) == 1
    for site, continuation, entry, method, pins in SITES:
        raw = source_line(source, site)
        authenticate(raw, pins)
        assert raw.count(continuation) == 1
        source = source.replace(raw, raw.replace(continuation, binding(entry, method, continuation), 1), 1)
    return source.replace(ANCHOR, ANCHOR + INCLUDE, 1)
