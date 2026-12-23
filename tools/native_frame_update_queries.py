"""Bind TU1.5 update-pass geometry, cache and sampled curve queries."""
import re


RESUME = {
    '171980': ('171a0f', '171a1e'),
    '12f4a0': ('12f522', '12f586', '12f599', '12f59e', '12f5b8'),
    '306890': (),
    '17f790': ('17f7ca',),
    'e1fb0': ('e20b3',),
}


def resume_labels(text, name):
    # SSE uses the destination operand's payload for two distinct NaNs.
    if name in ('17f790', 'e1fb0'):
        for op, count in zip(('mul', 'add'), (7, 3) if name == '17f790' else (4, 1)):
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
                raise ValueError(f'{name} query continuation {site} changed')
    return text


def _query(name, pin, direct=(), dispatched=()):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    args.extend(f'[](auto &v){{{{run_{child}(v);}}}}' for child in direct)
    if name == '17f790':
        args.append('[](auto &v){{dispatch(v,0x37dc0au,0x17f7c5u,false);}}')
    invoke = f'halo2::native_live_update_queries::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit='void source_run_physics_live_support_tu15(',
                include='#include "physics/runtime/native_tu15_update_queries.hpp"\n',
                bridge=invoke if RESUME[name] else invoke + '==0', complete_cfg=True,
                direct=direct, dispatched=dispatched, continuations=RESUME[name])


def owners():
    return {
        '171980': _query('171980', '80835be24267f93d729fc5eab31f33beaf09d7f51adadc673f6b5b0ae3d16898',
                         ('12f800', '12f910')),
        '12f4a0': _query('12f4a0', '4c128e0cbaf43413f281ee77e64ddac38ae479cf73ff6fc4ed84e90a0e81e4a1',
                         ('1300b0', '1236a0', '2dbf74', '128870')),
        '306890': _query('306890', '8138b6b1192b5288f31b7ae698ab9ef7b14b5a932a386f0b0754edf8c4fb198b'),
        '17f790': _query('17f790', '2badc50d8d783a80b71bd24fe894d78e0b23e050933190706ae6c5b959d17c1b',
                         dispatched=('37dc0a',)),
        'e1fb0': _query('e1fb0', 'bbd6882ba41189913ff5f50935da6f0f6e79bda8a480ec1e6aab36d0bcd99854',
                        ('17f8a0',)),
    }
