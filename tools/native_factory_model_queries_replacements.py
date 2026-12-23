"""Bind TU1.5 factory model queries and type finalization."""

from hashlib import sha256

from native_frame_misc_replacements import markers, PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_model_queries.hpp"\n'
ATTACHMENTS_INCLUDE = '#include "gameplay/objects/native_tu15_factory_attachments.hpp"\n'
COLORS_INCLUDE = '#include "gameplay/objects/native_tu15_factory_colors.hpp"\n'
WORLD_INCLUDE = '#include "gameplay/objects/native_tu15_factory_world_registration.hpp"\n'
CONTRAIL_INCLUDE = '#include "gameplay/objects/native_tu15_factory_contrail.hpp"\n'
CONTRAIL_RESET_INCLUDE = '#include "gameplay/objects/native_tu15_contrail_reset.hpp"\n'
CONTRAIL_SCALAR_INCLUDE = '#include "gameplay/objects/native_tu15_contrail_scalar.hpp"\n'
PINS = {
    '1cc4d0': ('8f2c95cf8ad326f99212f14a82efd2887a98341a6d9a80bab54cbd700b56254d',
               '7beab8b5edd7b843214d63baba91fff701fba468f51297d71c4bf5c1c6314279',
               'physics_capacity(s)'),
    'c19d0': ('af66f568eb27aa52d7b28416a22a9af3396ad6e7bc41cf69e276d256f0bc45f7',
              'c2c9b895c32bacd9287d7376eb8d2b122b2a92340d339f2bd6857b4a5ebc453a',
              'model_pair(s)'),
    'bc570': ('d1db04753f1c368ed2293aad1b07b8832fd1a51f595f60a8056e4e7d39740fe7',
              'b482c257b7db0f3c6c4576a34d4514398ca6d8cf5fb9666ac29e8cbbb6a2e62e',
              'choose_variant(s, run_16ffe0)'),
    'c06c0': ('400f7ecd35b05b7e73924b5f7231a8a91a5461f0203a414ce3545ff2e2c724aa',
              '61cf4e9844e3571d4a4356b1ed8b71acbff76742e4a3551e72e70620cc3e7076',
              'finish_type(s, run_d6e40, run_c0cd0)'),
    'bc5c0': ('660d95626e10779e9c1d6134171d23d3c143f235bf997d3ec26d3749609c3ca3',
              'd434623012df841ff5fc09a3ed6e9f5d57104362e0f94c7efe4a06d29bfd8c16',
              'initialize_regions(s, run_bc6c0, run_1700e0, run_17e060, run_1ce0e0)'),
    'c0cd0': ('1646a1a01ed543cd4a6cc891dcc38ccfa2c2b9d1b83e21c799c4852e34fd7a7b',
              '42b5c7039ce3bbf667f048457c8247556e2a76ab9f3d070ae7c84c0535613f78',
              'create(s, [](const WorldState &v, std::uint32_t target) '
              '{ return canonical_branch(target,v.image); },\n'
              '        run_c2260, run_18bd80, run_179540, run_17e940)'),
}
WORLD_PINS = {
    'c0200': ('d907a95e2414b71df113b92502be77f8d60d72583114256f1b2ba9b6a4d716a4',
              'c781e5fb18140e6a5085d9aad0d97662caaa30026e4c369901d2356c9af3d3c2',
              'initialize_nodes(s, run_bac30, run_10e1f0)'),
    'ba8c0': ('083fef65aa26427910a99dd94bd0999064229b86478944dccca4504902f14639',
              '0fd67d9b4806b60e189e84461146d941f6dc5f1fd9336515bce9dc56435f6a93',
              'defer_physics(s, [](WorldState &v) { dispatch(v,0x1d97f0u,0xba8fau,false); })'),
    '2e1c0': ('a20a635e5871e10b559891829995a168242ff73451900ca58d4681d34f585283',
              '29b6356f11fbc7acd0ae1cf77354c03e55b81568174186d093051abbb48aba70',
              'retire_lens_queries(s, run_20e30)'),
    '10e440': ('85d429fa6ac2608135c3bd1639799b68e4dae3bd3128dadbe4a296303eb72a18',
               'b90bb63c1f3748250d03b188507ba9a71be91329376943b31d717bed6ef6a3fe',
               'queue_definition_flagged(s)'),
}
CONTRAIL_PINS = {
    '17e940': ('63551d708bc795f43021ef05713ee7dfa95bb33bf969449a5fefa162849f0fdc',
               '665a67af1e0fbbddaec513437a020bd512ff7c65b7640a182177b6db48cef17c',
               'create(s, run_16e6a0, run_17ee10, run_bcb70, run_17ef70)'),
    '17ee10': ('520287e87975718e9ea9766129c7ab57d50c2f168ef6b7af76cced8ee07c5edb',
               'a10a98c0e91b56dd86cc10b820bae3a1db992da34dc3e9b9e082e92a0d15392d',
               'advance_profile(s)'),
    '17ef70': ('beb5f2c063e6d07f656a6aa228e05a287a5009f9d6b3af336679b1a3ce47b8b6',
               '78075b73b7d3c22d14ef3f378c513a149b32687a263e07a962d55cf8e933df25',
               'reset(s, [](WorldState &v, std::uint32_t target) {\n'
               '        switch (target) {\n'
               '        case 0xbad60u: run_bad60(v); return;\n'
               '        case 0x17ed80u: run_17ed80(v); return;\n'
               '        case 0x16e6a0u: run_16e6a0(v); return;\n'
               '        case 0x148e20u: run_148e20(v); return;\n'
               '        case 0x14cdb0u: run_14cdb0(v); return;\n'
               '        case 0xbc200u: run_bc200(v); return;\n'
               '        case 0x11e600u: run_11e600(v); return;\n'
               '        default: throw std::logic_error("Unknown TU1.5 contrail reset owner");\n'
               '        }\n'
               '    })'),
    '17ed80': ('36a2085185f7fcb69e78e1416f766039c8c00248606ce871ebd93838c5e9f8c1',
               '3250c33950db79f116c44c8cc2d8b5b2a0abef80e420fe13588777eadf0c7ab0',
               'sample_scalar(s)'),
}
TYPE_HOOKS_INCLUDE = '#include "gameplay/objects/native_tu15_type_hooks.hpp"\n'
TYPE_HOOKS_RAW = 'a675a2df835011f9d30052b7febd64b59ef28dcbe0dc11c9fedd5ca5571599d2'
TYPE_HOOKS_PREPARED = '9cfb4f8779ae63dd4fb3eef3dd3c32a33d477a1cf7114fc937cb1a787458d8c8'
TYPE_HOOKS_REFERENCE = '68d5d3fcdbd353ff587f7928ad1eb1a0f3c7051ec0330aa3c76f2905afb6c54e'
COLORS_RAW = 'e6a8118ebd03c8c88e2ba1872b0f83abf2e97e323231b370a11edd96c9818fa6'
COLORS_PREPARED = 'a24230c7be35ec87f6cacffcd7c8cbcc050ba94aed8ea3e185dcb32e6836c57d'
COLORS_INITIALIZER = '    if (halo2::native_tu15_factory_colors::initialize(s, run_3dd00)) return;\n'
FUNCTION_COLORS_RAW = '9dd01d7694183232f5707839686fd1176d1808dc49c74990f3fcc7f133f93f26'
FUNCTION_COLORS_PREPARED = '0f6ac85bbc342603b07a52c1430ddb7e0be3d8a178b2ac5a17c54a28d7930aac'


def install_entry(canonical, output, entry):
    if entry in WORLD_PINS:
        raw_pin, prepared_pin, operation = WORLD_PINS[entry]
        owner = 'world_registration'
    elif entry in CONTRAIL_PINS:
        raw_pin, prepared_pin, operation = CONTRAIL_PINS[entry]
        owner = 'contrail'
    else:
        raw_pin, prepared_pin, operation = PINS[entry]
        owner = 'attachments' if entry == 'c0cd0' else 'model_queries'
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != raw_pin:
        raise ValueError(f'Canonical TU1.5 factory model owner {entry} changed')
    native_namespace = 'native_tu15_contrail_reset' if entry in ('17ef70', '17ed80') else f'native_tu15_factory_{owner}'
    replacement = (
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::{native_namespace}::{operation};\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 factory model owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output):
    entries = [*PINS, *WORLD_PINS, *CONTRAIL_PINS]
    for entry in entries:
        output = install_entry(canonical, output, entry)
    for include in (INCLUDE, ATTACHMENTS_INCLUDE, WORLD_INCLUDE, CONTRAIL_INCLUDE, CONTRAIL_RESET_INCLUDE, CONTRAIL_SCALAR_INCLUDE):
        if include not in output:
            output = include + output
    output = install_type_hooks(canonical, output)
    output = install_color_entry(canonical, output)
    return install_function_colors(canonical, output), [*entries, '10db40']


def color_fallback(prepared):
    # The direct owner can decline before touching state, or hand off
    # after a child turns on observation. Keep the prior initializer only
    # on first entry to the fallback. Reentry labels are all downstream.
    start = prepared.index('s.instruction_literal(0xc0270u)')
    tail = prepared.index('\n', prepared.index('0xc02d2u')) + 1
    replacement = prepared[:start] + COLORS_INITIALIZER + prepared[tail:]
    return replacement.replace('Lc0667: s.instruction_literal', 's.instruction_literal', 1)


def install_color_entry(canonical, output):
    entry = 'c0270'
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != COLORS_RAW:
        raise ValueError('Canonical TU1.5 factory change colors changed')
    if COLORS_INITIALIZER not in prepared:
        if sha256(prepared.encode()).hexdigest() != COLORS_PREPARED:
            raise ValueError('Prepared TU1.5 factory change colors changed')
        replacement = color_fallback(prepared)
        output = output.replace(prepared, replacement, 1)
    if COLORS_INCLUDE not in output:
        output = COLORS_INCLUDE + output
    return output


def install_function_colors(canonical, output):
    entry = 'c0910'
    original = function(canonical, entry)
    prepared = function(output, entry)
    call = '    if (halo2::native_tu15_factory_colors::skip_function_colors(s)) return;\n'
    if sha256(original.encode()).hexdigest() != FUNCTION_COLORS_RAW:
        raise ValueError('Canonical TU1.5 factory function colors changed')
    if call not in prepared:
        if sha256(prepared.encode()).hexdigest() != FUNCTION_COLORS_PREPARED:
            raise ValueError('Prepared TU1.5 factory function colors changed')
        literal = prepared.index('s.instruction_literal(0xc0910u)')
        positive = prepared.index('s.instruction_literal(0xc0980u)')
        early_return = prepared.index('Lc0b41:')
        terminator = prepared.index('throw std::runtime_error', early_return)
        replacement = prepared[:literal] + call + prepared[positive:early_return] + prepared[terminator:]
        output = output.replace(prepared,replacement,1)
    if COLORS_INCLUDE not in output:
        output = COLORS_INCLUDE + output
    return output


def install_type_hooks(canonical, output):
    entry = '10db40'
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != TYPE_HOOKS_RAW:
        raise ValueError('Canonical TU1.5 factory type hooks changed')
    replacement = (
        'static void run_10db40(WorldState &s) {\n'
        '    halo2::native_type_hooks_detail::run(s,\n'
        '        [](auto &v, std::uint32_t target, std::uint32_t site) { dispatch(v,target,site,false); });\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared != replacement:
        if sha256(prepared.encode()).hexdigest() != TYPE_HOOKS_PREPARED:
            raise ValueError('Prepared TU1.5 factory type hooks changed')
        output = output.replace(prepared, replacement, 1)
    before, after, _, _ = markers(entry)
    if before in output:
        start = output.index(before)
        end = output.index(after, start) + len(after)
        if sha256(output[start:end].encode()).hexdigest() != TYPE_HOOKS_REFERENCE:
            raise ValueError('TU1.5 factory type hooks diagnostic reference changed')
        output = output[:start] + output[end:]
    if TYPE_HOOKS_INCLUDE not in output:
        output = TYPE_HOOKS_INCLUDE + output
    return output
