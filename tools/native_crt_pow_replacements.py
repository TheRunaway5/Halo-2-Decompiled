"""Bind the authenticated TU1.5 CRT power and argument preparation leaves."""

import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "physics/runtime/native_tu15_crt_pow.hpp"\n'
AI_RESOLVER = '5eab69b03c4be4556290b5ba3e7765897c12d0064ea5b20267317b365ea4a657'
POWER = ('da800f3974e90deda78f3c82372f788d5dfd6849154622d66b53a75303560f5d',
         '4950042fad90809f24737525055ed33639db7c53e7ab2d33b3cd6ab9b39e6eaf')
LOAD_SELECTED = 'b3463fe38a90e981128311fd2799047f74cad2e76d67eb1b627c31b46ebc7e31'
PROVIDERS = {
    'physics_live_support': {
        '332030': ('52a5e1039c00326070fbd8a924ea497b6f72fe4e565f6f55817eb480e17fb6d4',
                   'c9963e3a97edd2e6ddedd014fd726b3cd923c35b4e8bd6613bdb674d52a2b417'),
        '332084': ('74dc02301ab845a37e5539eeed54a5003a0e428589c9095d8b48f8c66a5b904e',
                   'f84a80f728b8d95078491676f72d20a791de6647f04a511b2f93516be8225b7a'),
        '3320c9': ('446350ad0afd68f7bb19a136819569999d415af841c58d59739ddcdebbf45f6c',
                   '018af8d94fe1952e5f86da4c6cafe371fd7d40f97fad7c943e0cdb4c4d0a8c70'),
        '37cfd1': ('3f7d8eb0bccad7a4d44c91602cd73d008223a98d58738f00dabfaaff0b4e2c23',
                   '73c1e0918de9a7f8dea0bfd1dbc16bb79d7ce24d266d439d854a087f39bfb37b'),
    },
    'ai_frame': {
        '332084': POWER,
        '3320c9': ('4a0c98f65d178a07cf1913533e741cb29f73ca3ca00f35847de96d5717895b5c', LOAD_SELECTED),
    },
    'campaign_dof_recipe': {
        '332084': POWER,
        '332099': ('6adce05f17d11ac4a60af86bb795ae77bd634fcee5f3305d8836fb7809b55d0b',
                   '9a62b99b4b186a65e031f34433009dd89b1dbc29e04e51b1740011fcc8bea087'),
        '3320c9': ('dd864408be2c65f2783ff93f2761408a29ca4e6b4d7e7497f0eb86551b6dc586', LOAD_SELECTED),
        '332122': ('57a053d1b3ddcf4c65f63c20b87bd103c28b35f77f239f1afc493202fd8b6f76',
                   'defd94a855d6e3c963203cc2f23d578492f10bf6db2958d374c4c81c74e4c23d'),
        '37cfd1': ('afabfb9cc63016070353f0d4979b2dc22a6c3c03caf2fceab06f9cd962f66df2',
                   '8e7e21891249624b3108b7cb1bcb0a6fa997d6437e8402d5d18396455951c22f'),
    },
}
CALLS = {
    '332030': ('angle::report_exception', 'native_double_spill, native_read64, native_load_control_word, dispatch', 28),
    '332084': ('pow::exp2', 'native_frndint, native_f2xm1, native_fscale', 11),
    '332099': ('angle::mask_control', 'native_load_control_word', 6),
    '3320c9': ('pow::load_argument', 'native_read64, native_extended_load', 21),
    '332122': ('angle::restore_control', 'native_load_control_word', 5),
    '37cfd1': ('pow::classify_integer_exponent', 'native_read64, native_frndint', 21),
}
PUBLIC_STATE = 'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;'


def public_router(text, name):
    start = text.index(f'\nvoid source_run_{name}_tu15(')
    end = text.index('\n}', start)
    return text[start:end]


def install(canonical, prepared, *, literal):
    providers = [name for name in PROVIDERS if f'void source_run_{name}_tu15(' in canonical]
    if len(providers) != 1 or INCLUDE in prepared:
        raise ValueError('Expected one unbound native CRT power provider')
    provider, = providers
    original_public = public_router(canonical, provider)
    prepared_public = public_router(prepared, provider)
    receipt = {}
    for entry, (raw_pin, prepared_pin) in PROVIDERS[provider].items():
        symbol = 'run_' + entry
        public_case = f'case 0x{entry}u:{symbol}(s);break;'
        for public in (original_public, prepared_public):
            if public.count(public_case) != 1 or PUBLIC_STATE not in public:
                raise ValueError(f'TU1.5 CRT power entry {entry} lost its public route')
        pattern = re.compile(r'^static void ' + symbol + r'\(WorldState &s\) \{.*?^}', re.M | re.S)
        original_matches = pattern.findall(canonical)
        current_matches = pattern.findall(prepared)
        if len(original_matches) != 1 or len(current_matches) != 1:
            raise ValueError(f'Expected one complete TU1.5 CRT power owner {entry}')
        original, = original_matches
        current, = current_matches
        if digest(original) != raw_pin or digest(current) != (prepared_pin if literal else raw_pin):
            raise ValueError(f'TU1.5 CRT power body {provider}/{entry} changed')
        require_selected_identity(canonical, original, {AI_RESOLVER})
        kernel, parameters, sites = CALLS[entry]
        policy = f'{str(literal).lower()}, true' if entry == '332030' else str(literal).lower()
        replacement = (f'static void {symbol}(WorldState &s) {{\n'
                       f'    halo2::native_tu15_crt_{kernel}<{policy}>(s, {parameters});\n'
                       + PARTITIONED_NATIVE_OWNER_END)
        prepared = prepared.replace(current, replacement, 1)
        receipt[entry] = dict(provider=provider, original_body_sha256=raw_pin, prepared_body_sha256=digest(current),
                              observation_sites=sites, literal_callbacks=literal)
    return INCLUDE + prepared, receipt
