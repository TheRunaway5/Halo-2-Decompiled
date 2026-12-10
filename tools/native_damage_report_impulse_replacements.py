"""Install the paired report impulse direction between the two normalizer calls."""

import hashlib

from native_damage_attribution_replacements import LOCATION

HEADER = 'src/gameplay/units/native_tu15_damage_report_impulse.hpp'
INCLUDE = ('// BEGIN native damage report impulse include\n'
           '#include "gameplay/units/native_tu15_damage_report_impulse.hpp"\n'
           '// END native damage report impulse include\n')
START = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdaf51u,0xdbea1u,s));}'
END = 'if(s.services.instruction){s.services.instruction(damage_observation_pc(0xdafa1u,0xdbef1u,s));}'
RAW_PIN = '5cb41018bccbcd82eff7c2819d1eee20640fd11f3a34fb25a5a13249b60395e3'
WRAPPER = '''    native_tu15_damage_report_impulse::DamageReportImpulse{s, [&](auto canonical, auto actual) {
        return damage_observation_pc(canonical, actual, s);
    }, damage_mulss, damage_addss}.prepare_second_direction([](auto &value) {
        dispatch(value, 0x30bd0u, 0xdaf9cu, false);
    });
#if 0  // Retained source reference for the paired observation audit.
'''
REFERENCE_END = '#endif\n'


def strip(source):
    before, marker, archived = source.partition(WRAPPER)
    if not marker:
        if INCLUDE in source:
            raise ValueError('Paired impulse include has no owner')
        return source
    raw, tail = archived.split(REFERENCE_END, 1)
    if source.count(INCLUDE) != 1 or WRAPPER in tail or not tail.startswith(END):
        raise ValueError('Paired impulse owner or continuation changed')
    verify_raw(raw)
    return before.replace(INCLUDE, '') + raw + tail


def verify_raw(raw):
    if not raw.startswith(START) or hashlib.sha256(raw.encode()).hexdigest() != RAW_PIN:
        raise ValueError('Original paired report impulse source changed')


def install(source):
    baseline = strip(source)
    if source != baseline:
        return source
    if source.count(LOCATION) != 1 or source.count(START) != 1 or source.count(END) != 1:
        raise ValueError('Original paired report impulse markers changed')
    start, end = source.index(START), source.index(END)
    raw = source[start:end]
    verify_raw(raw)
    return (source[:start] + WRAPPER + raw + REFERENCE_END + source[end:]).replace(LOCATION, LOCATION + INCLUDE)
