"""Bind E8110 comparison, result publication and original return sites."""

import re

import native_combat_action_melee_queries_e8110_replacements as queries
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e8202', 'e828a')
INGRESS = queries.JOIN
REJECTED = queries.REJECTED
INCLUDE = '#include "gameplay/units/native_tu15_combat_action_melee_result.hpp"\n'
DETAIL = 'halo2::native_combat_action_melee_result'
ORIGINAL = '3ebd20ace38b5cc33adcd4213bf08d25fed11c321b152f905acc56d4c6d86f0f'
PREPARED = 'aadcbcbb30637643383155774e8a83f5cc3c0796880876e4fe7fc24217557540'
PREPARED_GROUPED = '153e8c70dd06260edc548c268a82b126d8249784e3799f21e21dd06a99fa341a'
SENTINEL = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
SPAN = re.compile(rf'^(?:{INGRESS}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0xe8202u\);)'
                  rf'[\s\S]*?(?=^{re.escape(SENTINEL)})', re.M)
SITES = ('e8202', 'e8206', 'e8208', 'e820a', 'e820c', 'e820e', 'e8216', 'e821c', 'e821f', 'e8225',
         'e8227', 'e822a', 'e822c', 'e8232', 'e8235', 'e8238', 'e823a', 'e823d', 'e823f', 'e8242',
         'e8246', 'e824c', 'e824f', 'e8251', 'e8254', 'e8256', 'e825a', 'e825d', 'e825f', 'e8260',
         'e8264', 'e8266', 'e8267', 'e8268', 'e826b', 'e826e', 'e8271', 'e8273', 'e8274', 'e8278',
         'e827a', 'e827b', 'e827c', 'e827f', 'e8282', 'e8284', 'e8286', 'e828a', 'e828e', 'e828f',
         'e8290', 'e8291', 'e8294')


def prepare(canonical):
    queries.admission.prepare(canonical)
    raw = function(canonical, 'run_e8110')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL:
        raise ValueError('Canonical E8202 Combat Action result changed')
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                  ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0]))


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES
            or reference.count(f'{REJECTED}: ') != 1 or reference.count('s.pop();s.gp[4]+=8u;return;') != 3):
        raise ValueError('Prepared E8202 Combat Action result changed')
    reference = reference.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    reference = reference.replace(f'{REJECTED}: ', f'{REJECTED}:\n    if ({DETAIL}::rejected(s)) return;\n')
    return f'{INGRESS}:\n    if ({DETAIL}::compare(s)) return;\n' + reference


def install(canonical, output):
    reference = prepare(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_e8110')
    current = SPAN.search(owner)
    if (not current or output.count(owner) != 1 or owner.count(f'\n{INGRESS}:') != 1
            or owner.count(f'\n{REJECTED}:') != 1):
        raise ValueError('Prepared E8202 Combat Action result owner changed')
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if (not current[0].startswith(f'{INGRESS}: ') or INCLUDE in output or
            digest(current[0].removeprefix(f'{INGRESS}: ')) not in (PREPARED, PREPARED_GROUPED)):
        raise ValueError('Prepared E8202 Combat Action result or its direct ingress changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + owner[current.end():], 1), list(ENTRIES)
