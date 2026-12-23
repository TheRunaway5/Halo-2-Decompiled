"""Native movement trigger queries in the fixed TU1.5 live support unit."""

import re


# A child may enable a trace or replace the callback. Rejoin immediately
# after the call in that case. The point query may also rejoin before the
# first matrix operand when a complete ordinary read view is unavailable.
RESUME = {
    '11eab0': ('11eb35', '11eb4c', '11eb72', '11eb88'),
    '11eba0': ('11ebb5', '11ebcb'),
    '11ece0': ('11ed0a',),
}


def resume_labels(text, name):
    if name == '11eba0':
        # Both the translated tail and the verification replay must retain
        # the Xbox destination operand when two NaNs carry different bits.
        for op, count in (('mul', 12), ('add', 6)):
            operand = f'_mm_{op}_ss('
            if text.count(operand) != count:
                raise ValueError(f'{name} scalar {op} sites changed')
            text = text.replace(operand, f'halo2::native_move_11ece0::{op}_ss(')
    if text.startswith('static void run_'):
        for site in RESUME[name]:
            pattern = (rf'^(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                       rf'|s\.instruction_literal|s\.instruction)\(0x{site}u\);)')
            text, count = re.subn(pattern, f'L{site}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'{name} movement continuation {site} changed')
    return text


def owners():
    def binding(name, pin, method, direct, dispatched=()):
        args = ['s', '[](auto &v){{{reference}(v);}}']
        args += [f'[](auto &v){{{{run_{target}(v);}}}}' for target in direct]
        if dispatched:
            args += ['[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}}']
        return dict(pin=pin, unit='void source_run_physics_live_support_tu15(',
                    include='#include "physics/runtime/native_tu15_move_11ece0.hpp"\n',
                    bridge=f'halo2::native_move_11ece0::{method}(' + ','.join(args) + ')',
                    direct=direct, dispatched=dispatched, continuations=RESUME[name])

    return {
        '11eab0': binding('11eab0', 'a72f26456b9f472adc635b0a76263c11340ad7e1659caad3860bc391599e18df',
                          'volume_matrix', ('1708f0', '145560'), ('144bf0',)),
        '11eba0': binding('11eba0', 'db2a6800b9fea01d2cf972ea0d5d9facd0c026efde18938cc7212d760a10951f',
                          'contains_point', ('11eab0',)),
        '11ece0': binding('11ece0', 'bb5845f3217eb2be5f411c4acc99aa7684c212c254adc8dc4442a4b7ed9e89a8',
                          'contains_object', ('11eba0',)),
    }
