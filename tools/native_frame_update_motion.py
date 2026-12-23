"""Bind the observed TU1.5 body queries and animation update routes."""
import re


RESUME = {
    '315990': ('3159c3', '3159e3'),
    '1d8eb0': ('1d8ec5',),
    '1d5b50': ('1d5bae', '1d5bc9', '1d5bd8', '1d5be7', '1d5c0d', '1d5c16', '1d5c2b',
               '1d5c30', '1d5c53', '1d5c64', '1d5c69', '1d5cc3', '1d5cd8'),
    '1d3c20': ('1d3c5b',),
    '1d3c80': ('1d3cfc',),
    '1d3d80': ('1d3dc2', '1d3de5'),
    '1d4450': ('1d449d', '1d44c8', '1d44f7'),
    'd3150': ('d31b1', 'd31c6', 'd31d2', 'd31e2', 'd31f2', 'd3201', 'd3236', 'd324f'),
    '116720': ('11676e',),
    'ea8d0': ('ea91d', 'ea92d', 'ea94c', 'ea95f'),
    'f8850': ('f88df', 'f8924', 'f8968', 'f8a39', 'f8a58', 'f8bae'),
}


def resume_labels(text, name):
    if name in ('1d5b50', 'f8850'):
        counts = (3, 2) if name == '1d5b50' else (12, 5)
        for op, count in zip(('mul', 'add'), counts):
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
                raise ValueError(f'{name} motion continuation {site} changed')
    return text


def _motion(name, pin, direct=(), dispatched=()):
    args = ['s', '[](auto &v){{{reference}(v);}}']
    args.extend(f'[](auto &v){{{{run_{child}(v);}}}}' for child in direct)
    if name in ('315990', '1d8eb0', '1d5b50', 'f8850'):
        args.append('[](auto &v, auto target, auto site){{dispatch(v,target,site,false);}}')
    invoke = f'halo2::native_update_motion::bridge<0x{name}u>(' + ','.join(args) + ')'
    return dict(pin=pin, unit='void source_run_physics_live_support_tu15(',
                include='#include "physics/runtime/native_tu15_update_motion.hpp"\n',
                bridge=invoke, complete_cfg=True, direct=direct, dispatched=dispatched,
                continuations=RESUME[name])


def owners():
    return {
        '315990': _motion('315990', '04789fea2184d68cf5a259e83d48afca92a3ce7024a63704a0d2c6b525fe071a'),
        '1d8eb0': _motion('1d8eb0', 'a88e5f6c0c2e76607c6ee1780814ebb7c0e206d78f9ce160755ab421ee312436'),
        '1d5b50': _motion('1d5b50', '31ef0aadfd07e3a0259f47c79442ffd78117aa6660e7faaad1893ced01d11f77',
                          ('b8780', 'b8760', '1cf630', '212e30'), ('24570',)),
        '1d3c20': _motion('1d3c20', 'bff0a1444e89fb1f347e952cd960d519ae8a9f46d2571ed38c0a3ac65679f1d7',
                          ('1d46a0',)),
        '1d3c80': _motion('1d3c80', '7b7ccb5333891628b431c3c3396e322662883c4d947d13e2e679c61368ef2c6c',
                          ('1d37d0',)),
        '1d3d80': _motion('1d3d80', 'a40048abee6f7a3e5ae4e2ed82502aa5970c0477366b1fb83d7ec9aacde07604',
                          ('1d3c80', '1d3c20')),
        '1d4450': _motion('1d4450', '003303848589d2004363ecf3cb28eed6aaab44dd2cfed92f62b0b9cf281af503',
                          ('1e3f30',)),
        'd3150': _motion('d3150', '26c5d13bed65cfc0aa21d43199ab6f0ac5dec303c6535ae666c137bcc3494f63',
                         ('e9530', 'e8f10', 'e8e10', 'e8e50')),
        '116720': _motion('116720', 'b04be9b763e905fb60b03d711639dd8ec5cde32a38ecd3d5e405d666ecffd35f',
                          ('111d10',)),
        'ea8d0': _motion('ea8d0', 'b0969f8be086186f96b5859f28f9754ed0ac9377fc8755a07df148b025fb6a81',
                         ('116720', 'e9e50', 'e9c80')),
        'f8850': _motion('f8850', '307e6ae2c6187fb7bea00f77dad7ec5c089c56556b5b224dfe246e8189272be6',
                         ('bad60', '148e20', '16c620', '122b60', '179230'), ('178e30',)),
    }
