"""Native TU1.5 LiveSupport animation transition, blend and variant queries."""

import re


RESUME = {
    '1d3660': ('1d36a2',),
    '1d4f80': ('1d4fe9',),
    '1d5050': ('1d513d', '1d5176', '1d51ef', '1d5239'),
    '1e58e0': ('1e5908', '1e5930', '1e5940', '1e5a27'),
}


def owners():
    def owner(name, pin, direct):
        cases = ''.join(f'case 0x{target}u:run_{target}(v);return;' for target in direct)
        return dict(
            pin=pin, unit='void source_run_physics_live_support_tu15(',
            include='#include "physics/runtime/native_tu15_frame_animation_queries.hpp"\n',
            continuations=RESUME[name],
            bridge=(f'halo2::native_frame_animation_queries::query<0x{name}u>('
                    's,[](auto &v){{{reference}(v);}},'
                    '[](auto &v,std::uint32_t target,std::uint32_t){{switch(target){{' + cases +
                    'default:throw std::logic_error("Unknown TU1.5 animation query child");}}}})'),
            direct=direct, dispatched=())

    return {
        '1d3660': owner('1d3660', '9b024fe29dd4014857b468f519de9795c3f8eaf4e6af2ead903a2a1e58bf2691',
                        ('1e58e0',)),
        '1d4f80': owner('1d4f80', '904055fd6146548439158fe66fa75e183db38a8db4527621068cba2cb964db7e',
                        ('1d46a0',)),
        '1d5050': owner('1d5050', 'b7e5efc224a7d02a55774ad351f717d1ee16f35e3013cd06a0d6c7e614da0bd7',
                        ('1e4b70', '1e3150', '1e3090')),
        '1e58e0': owner('1e58e0', '93fdd46fdb8a357e1e3c7253e5013548e867515d27ed06ea5b8cfd8a025aa473',
                        ('1e3150', '1e3270', '1e5880', '1e5c80')),
    }


def resume_labels(text, name):
    # The retained and replay paths use Xbox operand order for 1D5050's
    # blend fraction even when both operands encode different NaNs.
    if name == '1d5050':
        for op in ('add', 'mul'):
            token = f'_mm_{op}_ss('
            if text.count(token) != 1:
                raise ValueError(f'TU1.5 transition {op} site changed')
            text = text.replace(token, f'halo2::native_frame_animation_queries::{op}_ss(')
    if text.startswith('static void run_'):
        for site in RESUME[name]:
            pattern = (rf'^(?:L{site}: )?(?=(?:if\(s\.services\.instruction\)\{{s\.services\.instruction'
                       rf'|s\.instruction_literal|s\.instruction)\(0x{site}u\);)')
            text, count = re.subn(pattern, f'L{site}: ', text, flags=re.MULTILINE)
            if count != 1:
                raise ValueError(f'TU1.5 animation query {name} return {site} changed')
    return text
