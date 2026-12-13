"""Replace three authenticated 326970 copies without changing their PC policies."""

import re

from native_live_support_leaves_replacements import canonical_form, store_sites
from native_model_marker_lookup_replacements import digest, function


ENTRY = '326970'
NAME = 'run_' + ENTRY
INCLUDE = '#include "physics/runtime/native_tu15_crt_bounded_string.hpp"\n'
CALL = 'halo2::native_tu15_crt_string::copy_bounded_bytes'
IMAGE = 'SourcePhysicsContactImage::'
TU15, MAPPACK = IMAGE + 'TitleUpdate15', IMAGE + 'MapPack11'
CASE = 'case 0x326970u:run_326970(s);break;'
ROOTS = {
    'world': ('df181cb90cd85e29db171ff2811a2efaafc19f5b43aed9e4a0feedb05b056ae5',
              '9029fcb768b861b95829cf3600b9944041633d1f33ae3a34975b88c4056632b1',
              'source_run_physics_world_runtime_impl', 'ObservedWorldState'),
    'pool': ('b1e97c85f92486cc5b41cbb5890d788f571a8ca4c74d98de7d0be41a3592fce9',
             '284c127b970e5dffd3b640cb26b72bfc2d281c270b4b6cb442f10727e3bed147',
             'source_run_physics_pool_startup_runtime', 'WorldState'),
    'unit_object': ('55730dc1227c232384610b071ed26e8e69121ea1a6f90dfb4466169efa5c4ee3',
                    None, 'source_run_unit_object_graph_1_1', 'State'),
}


def require_context(source, output, owner, public):
    if function(source, public).count(CASE) != 1 or function(output, public).count(CASE) != 1:
        raise ValueError(f'Bounded byte copy lost the {owner} public entry')
    if owner == 'world':
        # Both public legacy APIs enter the same body with different PC modes.
        site = 'world_observation_pc'
        assert_policy = 'e7737aec3da9bece449c5ed4f579cbf69e01b287bf8aed9058f8ab5782d9362a'
        if (canonical_form(source, ENTRY) != 'plain' or digest(function(source, site)) != assert_policy or
                function(output, site) != function(source, site) or
                's.selected_observation_pcs=selected_observation_pcs;' not in function(output, public)):
            raise ValueError('World bounded byte copy observation policy changed')
        for name, selected in (('source_run_physics_world_runtime', 'false'),
                               ('source_run_physics_world_runtime_selected_observations', 'true')):
            dispatch = f'{public}(m,entry,abi,image,fp,services,observe,{selected});'
            if function(source, name) != function(output, name) or dispatch not in function(output, name):
                raise ValueError(f'World bounded byte copy lost {name} observation mode')
    elif owner == 'pool':
        locations = store_sites(source, ENTRY)
        if (canonical_form(source, ENTRY) != 'stores' or len(locations) != 13 or
                any(selected - canonical != 0x3b70 for selected, canonical in locations.items()) or
                'WorldState s{m,observe,services,image};' not in function(output, public)):
            raise ValueError('Pool bounded byte copy mixed observation policy changed')
    elif 'physics_contact_runtime_detail::State{m,o,shared,SourcePhysicsContactImage::MapPack11}' not in output:
        raise ValueError('The fixed bounded byte copy must still select MapPack11')


def install(canonical, output, *, owner, specialized):
    canonical_pin, prepared_pin, public, state = ROOTS[owner]
    original = function(canonical, NAME)
    current = function(output, NAME)
    if (INCLUDE in output or digest(original) != canonical_pin or
            digest(current) != (prepared_pin if specialized else canonical_pin)):
        raise ValueError(f'The {owner} bounded byte copy compiler input drifted')
    require_context(canonical, output, owner, public)

    opening = current.split('\n', 1)[0]
    if not re.fullmatch(r'(?:\[\[gnu::noinline\]\] )?static void ' + NAME + rf'\({state} &s\) \{{', opening):
        raise ValueError(f'The {owner} bounded byte copy frame declaration changed')
    if owner == 'world':
        use_tu15 = f's.selected_observation_pcs && s.image == {TU15}'
        use_tu15_call = f'{CALL}<false, {TU15}>(s);'
        observation = 'selected or canonical instruction and store PCs'
    elif owner == 'pool':
        use_tu15 = f's.image == {TU15}'
        use_tu15_call = f'{CALL}<false, {TU15}, {MAPPACK}>(s);'
        observation = 'selected instruction PCs and canonical store PCs'
    else:
        use_tu15 = None
        observation = 'MapPack11 instruction and store PCs'
    legacy_call = f'{CALL}<false, {MAPPACK}>(s);'
    operation = (f'    if ({use_tu15})\n        {use_tu15_call}\n    else\n        {legacy_call}'
                 if use_tu15 else f'    {legacy_call}')
    output = output.replace(current, f'{opening}\n{operation}\n}}', 1)
    if owner == 'pool':
        from native_mappack11_virtual_alloc_replacements import install_pool
        output, virtual_alloc = install_pool(canonical, output, specialized=specialized)
    else:
        virtual_alloc = None
    return INCLUDE + output, dict(
        entry=ENTRY, provider=owner, image='MapPack11' if owner == 'unit_object' else 'MapPack11/TitleUpdate15',
        canonical_sha256=canonical_pin, compiler_input_sha256=digest(current),
        observation_sites=109, literal_callbacks=False, observation_policy=observation,
        **({'virtual_alloc_wrapper': virtual_alloc} if virtual_alloc else {}),
    )
