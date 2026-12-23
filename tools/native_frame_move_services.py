"""TU1.5 movement services dispatched into the Death Cycle unit."""
import re


RESUME = {
    '1ce4d0': (),
    '1fa0b0': (),
    'e7e30': (),
    '1e2c90': ('1e2d73', '1e2dad', '1e2e46', '1e2e5a', '1e2e7e', '1e2e85', '1e2e8f'),
}


def resume_labels(text, name):
    if name == '1e2c90':
        # Preserve the destination NaN payload in the verifier and in an
        # observed continuation after any of the seven external calls.
        for op, count in (('mul', 2), ('add', 1)):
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
                raise ValueError(f'{name} service continuation {site} changed')
    return text


def _service(name, pin, dispatched=()):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    if dispatched:
        args += ['[](auto &v,std::uint32_t target,std::uint32_t site){{dispatch(v,target,site,false);}}']
    invoke = f'halo2::native_move_services::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit='void source_run_death_cycle_runtime_tu15(',
                include='#include "gameplay/units/native_tu15_move_services.hpp"\n',
                bridge=invoke if RESUME[name] else invoke + '==0',
                direct=(), dispatched=dispatched, continuations=RESUME[name], selected_identity=True)


def owners():
    return {
        '1ce4d0': _service('1ce4d0', '907faaa1d4938a9147ed5e806f9f0c9ef8ee7f28e3c547c555a187cc76928245'),
        '1fa0b0': _service('1fa0b0', 'ec0fc167b42588f42eaddc520d443a7732893db702ea9dfc006d16580b11ac63'),
        'e7e30': _service('e7e30', '317beec1776d184109033e3c7f4085f42b90b4f9045b89fb9349ac92cfcec5b1'),
        '1e2c90': _service('1e2c90', '56b66388044c36500b6290e3afe47b1c144b1051e9851c9eea0b248d168d3742',
                           ('1e2eb0', 'd8bb0', 'd8c20', 'da0d0', '1d80a0', '1d80e0')),
    }
