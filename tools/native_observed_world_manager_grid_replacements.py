"""Bind the authenticated recursive World grid update in both images."""

import re

from native_bsp_contact_visit_replacements import digest, owner_body

ENTRY = '2ebfe0'
PIN = '485351bd8c4382050bbbf4705c48b53fce26671bd4106f68a3b55498cc13bcd7'
MAPPED = {
    '2ebfe0': '2efa90',
    '2ec07d': '2efb2d',
    '2ec172': '2efc22',
    '2ec17d': '2efc2d',
    '2ec18c': '2efc3c',
    '2ec19d': '2efc4d',
    '2ec1b9': '2efc69',
    '2ec770': '2f0220',
    '2df250': '2e2d20',
    '418c80': '41c700',
}


def bind_grid(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    original = owner_body(canonical, ENTRY, 'ObservedWorldState')
    current = owner_body(prepared, ENTRY, 'ObservedWorldState')
    public = 'case 0x2ebfe0u:run_2ebfe0(s);break;'
    raw_dispatch = 'if(target==selected(0x2ebfe0u,s.image)){run_2ebfe0(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x2ebfe0u:0x2efa90u)){run_2ebfe0(s);return;}')
    if (digest(original) != PIN or original.count('s.services.instruction(') != 165 or
            canonical.count(raw_dispatch) != 1 or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1
                for disc, title in MAPPED.items()) or
            any(text.count('run_2ebfe0(s);') != 4 or text.count(public) != 1
                for text in (canonical, prepared))):
        raise ValueError('Canonical recursive World grid update or its routing changed')

    expected = original
    if literal:
        expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                            f'{match[1]}u:0x{MAPPED[match[1][2:]]}u)', expected)
    if current != expected:
        raise ValueError(f'Prepared World grid update changed: {digest(current)}')

    wrapper = (current.split('\n', 1)[0] + '\n'
               '    halo2::native_observed_world_manager_grid::update(s,\n'
               '        [](auto &active, auto site, auto target) {\n'
               '            if (target == 0x2ec770u)\n'
               '                halo2::native_observed_world_manager_grid::boundary_label(active);\n'
               '            else if (active.image == SourcePhysicsContactImage::TitleUpdate15)\n'
               '                halo2::native_observed_world_manager_grid::format_grid_row(active,\n'
               '                    [](auto &format, auto call_site, auto formatter) {\n'
               '                        dispatch(format, formatter, call_site, false);\n'
               '                    });\n'
               '            else\n'
               '                dispatch(active, target, site, false);\n'
               '        });\n}')
    include = '#include "physics/runtime/native_observed_world_manager_grid.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        ENTRY: dict(owner='source_run_physics_world_runtime', original_body_sha256=PIN,
                    observation_sites=165, literal_callbacks=False, reference_body_retained=False),
    }


def bind_small_array(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    entry = '313c90'
    pin = 'bbe9e84991b7e7591d3122a697f0126ad4f066c6bbcc1c9ba6a514bc1ba24c4d'
    mapped = {'313c90':'3177e0','37b938':'37f3e8','487638':'48c938','313ce1':'317831',
              '314514':'318064','314a39':'318589','314cfb':'31884b','31dbd2':'321762','31dbed':'32177d'}
    original = owner_body(canonical, entry, 'ObservedWorldState')
    current = owner_body(prepared, entry, 'ObservedWorldState')
    public = 'case 0x313c90u:run_313c90(s);break;'
    raw_dispatch = 'if(target==selected(0x313c90u,s.image)){run_313c90(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x313c90u:0x3177e0u)){run_313c90(s);return;}')
    if (digest(original) != pin or original.count('s.services.instruction(') != 49 or
            canonical.count(raw_dispatch) != 1 or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1 for disc, title in mapped.items()) or
            any(text.count('run_313c90(s);') != 7 or text.count(public) != 1 for text in (canonical, prepared))):
        raise ValueError('Canonical World small array allocator or its routing changed')
    expected = original
    if literal:
        expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                            f'{match[1]}u:0x{mapped[match[1][2:]]}u)', expected)
    if current != expected:
        raise ValueError(f'Prepared World small array allocator changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        '    halo2::native_tu15_world_small_array::reserve(s,\n'
        '        [](auto &active, auto target) { dispatch(active, target, 0x313cdeu, false); });\n}')
    include = '#include "physics/runtime/native_tu15_world_small_array.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                    observation_sites=49, literal_callbacks=False, reference_body_retained=False,
                    indirect_site='313cde'),
    }


def bind_shape_pair(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    entry = '2ec2a0'
    pin = '218ebf53c2327cdb0ee23c70f89a53f3d08a4481956789552fe085452aaea3f1'
    mapped = {'2ec2a0':'2efd50','2ec350':'2efe00','2ec3aa':'2efe5a'}
    original = owner_body(canonical, entry, 'ObservedWorldState')
    current = owner_body(prepared, entry, 'ObservedWorldState')
    public = 'case 0x2ec2a0u:run_2ec2a0(s);break;'
    raw_dispatch = 'if(target==selected(0x2ec2a0u,s.image)){run_2ec2a0(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x2ec2a0u:0x2efd50u)){run_2ec2a0(s);return;}')
    pcs = re.findall(r's\.services\.instruction\(world_observation_pc\((0x[0-9a-f]+u),', original)
    if (digest(original) != pin or len(set(pcs)) != 97 or len(pcs) != 98 or
            canonical.count(raw_dispatch) != 1 or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1 for disc, title in mapped.items()) or
            any(text.count('run_2ec2a0(s);') != 45 or text.count(public) != 1 for text in (canonical, prepared))):
        raise ValueError('Canonical World shape-pair registration or its routing changed')
    expected = original
    if literal:
        expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                            f'{match[1]}u:0x{mapped[match[1][2:]]}u)', expected)
    if current != expected:
        raise ValueError(f'Prepared World shape-pair registration changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        '    halo2::native_observed_world_manager_grid::register_pair(s,\n'
        '        [](auto &active) { run_2df780(active); },\n'
        '        [](auto &active) { run_2ebfe0(active); });\n}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                    observation_sites=97, literal_callbacks=False, reference_body_retained=False,
                    child_sites={'2ec34b':'2df780','2ec3a5':'2ebfe0'}),
    }


def bind_range(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    entry = '2ec3c0'
    pin = '16701e4a9c327a326cd9b7e0ce9c5f70a92e38062ebaf2d16d18d9ad47eaa8cf'
    mapped = {'2ec3c0':'2efe70','2ec3d5':'2efe85','2ec414':'2efec4','2ec4a7':'2eff57','2ec4cb':'2eff7b'}
    original = owner_body(canonical, entry, 'ObservedWorldState')
    current = owner_body(prepared, entry, 'ObservedWorldState')
    public = 'case 0x2ec3c0u:run_2ec3c0(s);break;'
    raw_dispatch = 'if(target==selected(0x2ec3c0u,s.image)){run_2ec3c0(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x2ec3c0u:0x2efe70u)){run_2ec3c0(s);return;}')
    if (digest(original) != pin or original.count('s.services.instruction(') != 97 or
            canonical.count(raw_dispatch) != 1 or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1 for disc, title in mapped.items()) or
            any(text.count('run_2ec3c0(s);') != 15 or text.count(public) != 1 for text in (canonical, prepared))):
        raise ValueError('Canonical World range replacement or its routing changed')
    expected = original
    if literal:
        expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                            f'{match[1]}u:0x{mapped[match[1][2:]]}u)', expected)
    if current != expected:
        raise ValueError(f'Prepared World range replacement changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        '    halo2::native_observed_world_manager_grid::replace_range(s,\n'
        '        [](auto &active) { run_2ebee0(active); },\n'
        '        [](auto &active) { run_2ec2a0(active); },\n'
        '        [](auto &active) { run_2ec230(active); },\n'
        '        [](auto &active) { run_2df780(active); });\n}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                    observation_sites=97, literal_callbacks=False, reference_body_retained=False,
                    child_sites={'2ec3d0':'2ebee0','2ec40f':'2ec2a0','2ec4a2':'2ec230','2ec4c6':'2df780'}),
    }


def bind_range_helpers(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    entries = {
        '2ebee0': ('0e60c518c9ac04acb8bfc3b86978baec71bbe756d57a2dc1bdeb4930da2846fd',
                   31, {'2ebee0':'2ef990','187550':'31d400'}, 'reset(s);'),
        '2ec230': ('1c7a84fff5ef2e01b0ce4a3e0e98e4a1eadb3de5c94920f1edd7bd6a28725098',
                   36, {'2ec230':'2efce0','2ec280':'2efd30'},
                   'merge_range(s, [](auto &active) { run_2ec230(active); });'),
    }
    receipt = {}
    for entry, (pin, sites, mapped, call) in entries.items():
        original = owner_body(canonical, entry, 'ObservedWorldState')
        current = owner_body(prepared, entry, 'ObservedWorldState')
        public = f'case 0x{entry}u:run_{entry}(s);break;'
        raw_dispatch = f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}'
        selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                             f'0x{entry}u:0x{mapped[entry]}u)){{run_{entry}(s);return;}}')
        if (digest(original) != pin or original.count('s.services.instruction(') != sites or
                canonical.count(raw_dispatch) != 1 or canonical.count(f'run_{entry}(s);') != 4 or
                prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
                prepared.count(f'run_{entry}(s);') != 3 or prepared.count(public) != 1 or
                prepared.count(f'run_{entry}(active);') != 1 or
                any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1 for disc, title in mapped.items())):
            raise ValueError(f'Canonical World grid helper {entry} or its routing changed')
        expected = original
        if literal:
            expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                                f'{match[1]}u:0x{mapped[match[1][2:]]}u)', expected)
        if current != expected:
            raise ValueError(f'Prepared World grid helper {entry} changed: {digest(current)}')
        wrapper = (current.split('\n', 1)[0] + '\n'
                   f'    halo2::native_observed_world_manager_grid::{call}\n}}')
        prepared = prepared.replace(current, wrapper, 1)
        receipt[entry] = dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                              observation_sites=sites, literal_callbacks=False, reference_body_retained=False)
    return prepared, receipt


def bind_array_owner(canonical, prepared, entry, *, literal):
    if entry == '2df780':
        pin = 'd03675e895897ba570d58b438a3f420431d8eb5802f432427406c4d3023013c7'
        selected_pin = 'c6a39a7f913d686d961b0fa4bf82cb6c7d7bc275ca94f824f42006a59e17a7f7'
        title, sites, calls, name = '2e3250', 46, 59, 'grow_array'
        child_sites = {'2df7ab':'indirect','2df7bb':'2df360','2df7e0':'indirect'}
        resumes = {'2df7ae':'2e327e','2df7c0':'2e3290','2df7e3':'2e32b3'}
    else:
        pin = '58249f234d2d87936a213ef8c69619551914134a587c0e329d22deb577ac4cb3'
        selected_pin = 'eed091f35cc9c5194393dfa62ceebdb787874e5df2ef1146eef75907aa30ddd0'
        title, sites, calls, name = '2e31e0', 42, 25, 'reserve_array'
        child_sites = {'2df72c':'indirect','2df740':'2df360','2df765':'indirect'}
        resumes = {'2df72f':'2e31ff','2df745':'2e3215','2df768':'2e3238'}
    mapped = {entry: title, '487638': '48c938', **resumes}
    original = owner_body(canonical, entry, 'ObservedWorldState')
    current = owner_body(prepared, entry, 'ObservedWorldState')
    public = f'case 0x{entry}u:run_{entry}(s);break;'
    raw_dispatch = f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         f'0x{entry}u:0x{title}u)){{run_{entry}(s);return;}}')
    observed_calls = 2 if entry == '2df780' else 0
    property_calls = int(entry == '2df780')
    if (digest(original) != pin or original.count('s.services.instruction(') != sites or
            canonical.count(raw_dispatch) != 1 or canonical.count(f'run_{entry}(s);') != calls or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            prepared.count(f'run_{entry}(s);') != calls - observed_calls - property_calls or
            prepared.count(f'run_{entry}(active);') != observed_calls or
            prepared.count(f'halo2::native_observed_body_property::add(s, run_{entry});') != property_calls or
            prepared.count(public) != 1 or
            any(canonical.count(f'case 0x{disc}u:return 0x{title}u;') != 1 for disc, title in mapped.items())):
        raise ValueError(f'Canonical World array owner {entry} or its routing changed')
    if digest(current) != (selected_pin if literal else pin):
        raise ValueError(f'Prepared World array owner {entry} changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_observed_world_manager_grid::{name}(s,\n'
        '        [](auto &active, auto target, auto site) { dispatch(active, target, site, false); },\n'
        '        [](auto &active) { run_2df360(active); });\n}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                    observation_sites=sites, literal_callbacks=False, reference_body_retained=False,
                    child_sites=child_sites),
    }


def bind_transfer(canonical, prepared, *, literal):
    entries = {
        '2df360': ('cec87ada5ddb7a1449424e0877f82ef0ac862fbf1e1edb169bc109a08e03cc8b',
                   '74a9253a17cc5a62b49db467aa2e5420563fe4f76459c0fcd1a5b1267a727059', '2e2e30', 14, 16, True),
        '2df390': ('d59cef4897d4acf0250c1d0bd44df6762029e8d059a642feac1ea1f466280ca9',
                   'd59cef4897d4acf0250c1d0bd44df6762029e8d059a642feac1ea1f466280ca9', '2e2e60', 19, 21, False),
    }
    receipt = {}
    for entry, (pin, selected_pin, title, sites, callbacks, copy) in entries.items():
        original = owner_body(canonical, entry, 'ObservedWorldState')
        current = owner_body(prepared, entry, 'ObservedWorldState')
        public = f'case 0x{entry}u:run_{entry}(s);break;'
        raw_dispatch = f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}'
        selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                             f'0x{entry}u:0x{title}u)){{run_{entry}(s);return;}}')
        pcs = re.findall(r's\.services\.instruction\(world_observation_pc\((0x[0-9a-f]+u),', original)
        if (digest(original) != pin or len(set(pcs)) != sites or len(pcs) != callbacks or
                digest(current) != (selected_pin if literal else pin) or
                canonical.count(f'case 0x{entry}u:return 0x{title}u;') != 1 or canonical.count(raw_dispatch) != 1 or
                prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or prepared.count(public) != 1 or
                canonical.count(f'run_{entry}(s);') != (4 if copy else 3) or
                prepared.count(f'run_{entry}(s);') != (2 if copy else 3) or
                prepared.count(f'run_{entry}(active);') != (2 if copy else 0)):
            raise ValueError(f'Canonical World memory transfer {entry} or its routing changed')
        wrapper = (current.split('\n', 1)[0] + '\n'
                   f'    halo2::native_observed_world_manager_grid::transfer<{str(copy).lower()}>(s);\n}}')
        prepared = prepared.replace(current, wrapper, 1)
        receipt[entry] = dict(owner='source_run_physics_world_runtime', original_body_sha256=pin,
                              observation_sites=sites, literal_callbacks=False, reference_body_retained=False)
    return prepared, receipt


def install(canonical, prepared, *, literal):
    prepared, grid = bind_grid(canonical, prepared, literal=literal)
    prepared, array = bind_small_array(canonical, prepared, literal=literal)
    prepared, pairs = bind_shape_pair(canonical, prepared, literal=literal)
    prepared, ranges = bind_range(canonical, prepared, literal=literal)
    prepared, helpers = bind_range_helpers(canonical, prepared, literal=literal)
    prepared, growth = bind_array_owner(canonical, prepared, '2df780', literal=literal)
    prepared, reserve = bind_array_owner(canonical, prepared, '2df710', literal=literal)
    prepared, transfers = bind_transfer(canonical, prepared, literal=literal)
    return prepared, {**grid, **array, **pairs, **ranges, **helpers, **growth, **reserve, **transfers}
