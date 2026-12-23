"""Authenticated TU1.5 update-pass pose axes and character motion output."""
import re


RESUME = {
    '121a90': ('121b3a', '121bc5', '121cf5', '121e1b'),
    '1ed880': ('1ed94a', '1ed957', '1ed963', '1ed99c', '1ed9ab', '1ed9b7', '1ed9c1', '1eda25'),
    '1ede00': ('1ede33',),
    '1f9bf0': (),
    '1f46d0': (),
}


def resume_labels(text, name):
    if name == '121a90':
        # Keep the destination payload when the two scalar operands are
        # distinct NaNs, including when tracing starts in a normalization.
        for op, count in (('mul', 38), ('add', 9)):
            operand = f'_mm_{op}_ss('
            if text.count(operand) != count:
                raise ValueError(f'{name} scalar {op} sites changed')
            text = text.replace(operand, f'halo2::native_move_queries::{op}_ss(')
    if text.startswith('static void run_'):
        for site in RESUME[name]:
            pattern = (rf'^(?:L{site}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                       rf'|s\.instruction_literal|s\.instruction)\(0x{site}u\);)')
            text, count = re.subn(pattern, f'L{site}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'{name} update continuation {site} changed')
    return text


def _update(name, pin, direct=(), dispatched=()):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    if name == '121a90':
        args += ['[](auto &v){{run_32ccd8(v);}}', '[](auto &v){{run_30bd0(v);}}', 'native_fsin', 'native_fcos']
    elif name in ('1ed880', '1ede00'):
        # A branch-table read goes through the unit's exact image resolver.
        # The unit still owns the two flag-dependent body continuations.
        active = ('1f8710', '1ede00') if name == '1ed880' else direct
        cases = ''.join(f'case 0x{child}u:run_{child}(v);return;' for child in active)
        args += ['canonical_branch',
                 '[](auto &v,std::uint32_t target,std::uint32_t site,bool tail){{switch(target){{'
                 + cases + 'default:dispatch(v,target,site,tail);return;}}}}']
    invoke = f'halo2::native_update_axes::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit='void source_run_physics_live_support_tu15(',
                include='#include "physics/runtime/native_tu15_update_axes.hpp"\n',
                bridge=invoke if RESUME[name] else invoke + '==0',
                direct=direct, dispatched=dispatched, continuations=RESUME[name])


def owners():
    return {
        '121a90': _update('121a90', '7384cae8464a31f8d8ef90659438e3eb5bbfe53de4eea5ca9013eff61b197398',
                          ('32ccd8', '30bd0')),
        '1f9bf0': _update('1f9bf0', 'd7b4666eb1c7065186f8fdb290cbee996b56b127574136fe0ce018541df3bf63'),
        '1f46d0': _update('1f46d0', 'e4adec1f273269579f01d3dbf03cef1a529f755537506cbca108af086850b4ab'),
        '1ede00': _update('1ede00', 'ea2d37d09407110706712846bc4c74ff1167f88fe17eae216d462e2b9058dc47',
                          ('1f9bf0', '1f46d0'), ('203170', '2048e0')),
        '1ed880': _update('1ed880', 'a632dde316052f658f8d7ce0ecd64abe8c326ba49555cb9644af828330d453bf',
                          ('1f8710', '1ede00', 'ba7e0', 'b7e50', '1cd620', 'ba630', '2e80d0'),
                          ('202ad0', '1f4970', '1f39d0', '204770', 'b9770', '1cd6a0', 'bbbc0',
                           'b9390', 'bda50', '1d8b90', '1cddb0', 'b4150')),
    }
