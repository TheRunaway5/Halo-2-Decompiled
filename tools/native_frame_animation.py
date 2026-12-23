"""Bind the TU1.5 live animation manager's complete state request."""

import re


PROLOGUE = '\nSourceWeaponAnimationQueryScopeTu15 weapon_query_scope(s.memory,r(s.memory,s.gp[4],4),s.gp[0]);'
DIRECT = ('1e3150', '1d4e50', '1d46a0', '1d5050', 'b8780', '1d4f80', '1d36c0',
          '1cf5b0', '1d3660', '1ce720', '1ce810', '1d62c0', 'b8760', '1d6430')
RESUME = {
    '1d5320': ('1d5387', '1d53a4', '1d53c9', '1d5417', '1d5442', '1d54b6', '1d555b',
               '1d5568', '1d5582', '1d5596', '1d55c0', '1d55d9', '1d55e6', '1d55f7',
               '1d5604', '1d560c', '1d5635', '1d5658', '1d5697', '1d5719'),
}


def owners():
    children = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in DIRECT)
    return {
        '1d5320': dict(
            pin='e52b3f7ade7d30d894b72e302e9456a01e1a56aabfae1d3197adc315a45f987d',
            unit='void source_run_physics_live_support_tu15(',
            include='#include "physics/runtime/native_tu15_frame_animation.hpp"\n',
            prologue=PROLOGUE, continuations=RESUME['1d5320'],
            bridge=('halo2::native_frame_animation::set_state(s,[](auto &v){{{reference}(v);}},'
                    '[](auto &v,std::uint32_t target,std::uint32_t site){{switch(target){{' + children +
                    'default:dispatch(v,target,site,false);return;}}}})'),
            direct=DIRECT, dispatched=('e8d50',)),
    }


def resume_labels(text, name):
    # The scope owns the live return-address read and symbol binding for
    # all native, retained and resumed paths. The comparison replay starts
    # inside that scope and cannot publish a second one.
    if text.count(PROLOGUE) != 1:
        raise ValueError('TU1.5 1D5320 animation query scope changed')
    if text.count('_mm_mul_ss(') != 1:
        raise ValueError('TU1.5 1D5320 phase scaling changed')
    text = text.replace('_mm_mul_ss(', 'halo2::native_frame_animation::scale_phase(')
    if text.startswith('void native_frame_misc_reference_'):
        return text.replace(PROLOGUE, '', 1)
    for site in RESUME[name]:
        pattern = (rf'^(?:L{site}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                   rf'|s\.instruction_literal|s\.instruction)\(0x{site}u\);)')
        text, count = re.subn(pattern, f'L{site}: ', text, flags=re.MULTILINE)
        if count != 1:
            raise ValueError(f'TU1.5 1D5320 child return {site} changed')
    return text
