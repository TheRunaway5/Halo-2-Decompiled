"""TU1.5 LiveSupport animation-channel and moving-surface queries."""
import re


RESUME = {
    '116340': ('1163a0', '1163f2'),
    '1111d0': (),
    '10eeb0': ('10efb9',),
}


def resume_labels(text, name):
    # Keep the destination payload when both operands are NaNs. The pinned
    # replay and the optional post-child continuation use the same SSE order.
    counts = {'1111d0': (5, 2), '10eeb0': (6, 3)}
    if name in counts:
        for op, count in zip(('mul', 'add'), counts[name]):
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


def _query(name, pin, direct):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    args += [f'[](auto &v){{{{run_{target}(v);}}}}' for target in direct]
    invoke = f'halo2::native_move_queries::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit='void source_run_physics_live_support_tu15(',
                include='#include "physics/runtime/native_tu15_move_queries.hpp"\n',
                bridge=invoke if RESUME[name] else invoke + '==0',
                direct=direct, dispatched=(), continuations=RESUME[name])


def owners():
    return {
        '116340': _query('116340', '96ee131e8222441a6b28da1193c227ca16917fcc1fbc76ecfc2a455a6dd7a027',
                         ('1e1620', '116060')),
        '1111d0': _query('1111d0', 'ecaa18a9643e023a7972e61728f9209c90e0796432b135fdadff6b96a06bafe9', ()),
        '10eeb0': _query('10eeb0', '6d0f4f53bc497f2a58884a7e85deebb9a5c6d6ff7871156d46322a33ce59c320',
                         ('bbe00',)),
    }
