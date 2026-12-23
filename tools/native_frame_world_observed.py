"""Bind four TU1.5 World owners and authenticate the Phantom observation table."""

import re

import native_frame_world_contacts as contacts
import native_frame_world_factory as factory
import native_frame_world_queries as queries
import native_frame_world_update as update
from native_frame_world_queries import Owner, digest


HEADER = 'physics/runtime/native_tu15_frame_world_observed.hpp'
INCLUDE = f'#include "{HEADER}"\n'
STATE = '    bool selected_observation_pcs{};\n'
OWNERS = {
    '1dc1a0': Owner('1e0a60', '1e100b', 418, 4, 'contact_plane()', 'contact plane and constraint property',
        '023abb2d60c6a639112430392d336b2acf5fbf5a5cbae5522316783d3ec257b5',
        '08665fced3b75844308b492d26fec088dddf7ef5ddc7dcd133d5208fa6114bdc'),
    '2287a0': Owner('22d0a0', '22d2da', 174, 4, 'detach_contact()', 'contact effects and constraint release',
        '17dc6334033f8e5dbf339dc47ecb46911c43821ae08ea50a0d8c8edc522e5d05',
        '77d682c8c268433d9f7d038f28dcdf0ced975b5e44c40128874340fa62d0894d'),
    '22c660': Owner('230f60', '231031', 65, 4, 'nearest_player(canonical_branch)', 'minimum player distance',
        '7ad59a52084455dd581ac9ddce2500a3707bb63cd8e2f1785e704f488c702b07',
        'f768f3842324ddba0efb57f350f2f5aa225b352e5c2cc1cd86c5399ba6d0bd27'),
    '31b950': Owner('31f4e0', '31f557', 39, 3, 'bind_axis()', 'contact axis listener binding',
        'd1481858694a1ebb10977ec106f82a972688cb78b0cd0ace334689370e7c04ce',
        '47be56384fa9fd7b5d6885cccf11e16d1363e771800e7199d072078fca347743'),
}

# These eight bridges already own their direct routes. Verify the complete
# installed bodies before supplying their additional remapped cursor policy.
EXISTING = {
    '27da90': (queries, '575b5ad3cbd3ce811371191e6cd2c7350bf0be0ba1c1fd2302c3cdb813e653eb'),
    '2e5f50': (update, 'ca95fa9e99f56fe64643190c2a7cfe2f38edd9d6baa37a138e1464a59fcdeb46'),
    '312320': (contacts, '58942f139f1fd10fe0d4f2814f40aff07637799d70270229a5ca84eae213819f'),
    '31f6c0': (contacts, '8da222b7d61b18c2119c6c178f6027fddf4a0e99f2825ccd2bd22040abfadc9f'),
    '31f770': (contacts, '21b17a32e73a1493ab1bfc5d03d94ce41e3ed3191cb970eef1a678ab88bca93c'),
    '322060': (contacts, 'b74e3bfab74cbb5d0fbe479bc5bd0969e2770aa8f854abb408c32c60704637a0'),
    '3220d0': (contacts, 'acf28a3f079b5c32b096c72173c3011c5300920668c946e7e29f841a4fe09fe0'),
    '322590': (contacts, '5a281818b11e48e53c319d4233ef3b14c0954367e8d9abbb9b2fb57095fa71d3'),
}


def owner(name):
    return OWNERS[name] if name in OWNERS else EXISTING[name][0].OWNERS[name]


def observation_sites(canonical, name):
    record = owner(name)
    source = factory.body(canonical, name)
    if digest(source) != record.canonical:
        raise ValueError('Changed World observation owner ' + name)
    sites = re.findall(r'\.instruction\(world_observation_pc\(0x([a-f0-9]+)u,0x([a-f0-9]+)u,s\)\)', source)
    delta = int(record.entry, 16) - int(name, 16)
    if (len(sites) != record.sites or sites[0][1] != record.entry or sites[-1][1] != record.last or
            any(int(b, 16) - int(a, 16) != delta for a, b in sites)):
        raise ValueError('Changed World observation range ' + name)
    return sites


def lookup(canonical, prepared):
    rows = [
        '    static std::span<const std::uint32_t> world_observation_sites(',
        '            std::uint32_t first, std::uint32_t last, std::uint32_t delta) {',
        '        switch (first) {',
    ]
    for name in (*OWNERS, *EXISTING):
        record = owner(name)
        if name in EXISTING:
            module, pin = EXISTING[name]
            body = factory.body(prepared, name)
            if digest(body) != pin or body.count(module.bridge(name)) != 1:
                raise ValueError('Changed prior World observation bridge ' + name)
        pcs = [f'0x{pc}u' for pc, _ in observation_sites(canonical, name)]
        rows.append(f'        case 0x{record.entry}u: {{')
        rows.append(f'            if (last != 0x{record.last}u || first - delta != 0x{name}u) return {{}};')
        rows.append('            static constexpr std::uint32_t sites[]{')
        for i in range(0, len(pcs), 10):
            rows.append('                ' + ', '.join(pcs[i:i + 10]) + ',')
        rows.extend(('            };', '            return sites;', '        }'))
    rows.extend(('        default: return {};', '        }', '    }', ''))
    return '\n'.join(rows)


def bridge(canonical, name):
    return factory.bridge(name, factory.body(canonical, name), OWNERS, {}, 'observed')


def install(canonical, prepared):
    if canonical.count(STATE) != 1 or prepared.count(STATE) != 1:
        raise ValueError('Changed World observation state')
    table = lookup(canonical, prepared)
    if INCLUDE in prepared:
        # Authenticate the same transformation on a second install.
        if prepared.count(INCLUDE) != 1 or prepared.count(STATE + table) != 1:
            raise ValueError('Changed installed World observation table')
        previous = prepared.replace(INCLUDE, '', 1).replace(STATE + table, STATE, 1)
        for name in OWNERS:
            source = factory.body(canonical, name)
            body = factory.body(previous, name)
            original = body.replace(bridge(canonical, name), '', 1)
            for pc in factory.links(source)[1]:
                if f'\nL{pc}: ' not in source:
                    original = original.replace(f'\nL{pc}: ', '\n', 1)
            previous = previous.replace(body, original, 1)
        if previous == prepared or INCLUDE in previous:
            raise ValueError('Duplicate World observation install')
        output, owners = install(canonical, previous)
        if output != prepared:
            raise ValueError('Inconsistent World observation install')
        return output, owners
    if 'world_observation_sites(' in prepared:
        raise ValueError('Unexpected existing World observation policy')
    prepared, labels = factory.install(canonical, prepared, owners=OWNERS, tail={},
                                       include=INCLUDE, scope='observed')
    return prepared.replace(STATE, STATE + table, 1), labels
