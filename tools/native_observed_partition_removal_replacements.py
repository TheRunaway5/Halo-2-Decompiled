"""Install the complete observed cluster unlink and its fixed datum child."""

import re

from native_model_marker_lookup_replacements import digest


REMOVAL_INCLUDE = '#include "physics/runtime/native_observed_partition_removal.hpp"\n'
DATUM_INCLUDE = '#include "physics/runtime/native_observed_datum_delete.hpp"\n'
OWNERS = {
    'source_run_physics_live_support_tu15': ('1d30f0', 'WorldState', 'TitleUpdate15',
        '8be100d2dcf1790fab5be4e0e6f4a74c1e964bc48c5164a95aedf3aee3069d05', '16e8a0'),
    'source_run_death_object_phase_bodies_1_1': ('1ce830', 'State', 'MapPack11',
        '98645333095aa75baea97e0532250eb327f903c05199f479f329f40551bb3e05', '16d4c0'),
    'source_run_unit_object_graph_1_1': ('16d4c0', 'State', 'MapPack11',
        '83c5f6be3c46062e6f9a1160b7a3531c1e6e5b56909113b755e82439d038a88a', None),
}
DATUM_COPIES = {
    'source_run_ai_frame_tu15': '16e8a0',
    'source_run_effect_particle_frame_tu15': '16e8a0',
    'source_run_physics_pool_startup_runtime': '16d4c0',
}
DATUM_COPY_PINS = {
    '16e8a0': ('ac9b3365fc05a337a13a2a6f811b1efaf2085307f92476ae71e6388500b5aa5d',
               '0308176f534acd384de797f368a32e1b63cbccb150d013aefd9d295719f867b1'),
    '16d4c0': ('15b0029aafe2db94040cfe73a7079c073d1af4f8ac4e8d6a83016800fc8d1fb8',
               'aad862c9b4a478ea957d9056de02478ce9038e16499202d9bf9efd3df1b1333d'),
}


def body(text, entry, state):
    match = re.search(
        rf'^(?:\[\[gnu::noinline\]\] )?static void run_{entry}\({state} &s\) \{{.*?'
        r'^throw std::runtime_error\("Original (?:solver|animation) fell outside authenticated CFG"\);\n}',
        text, re.M | re.S)
    if not match:
        raise ValueError(f'Missing spatial removal owner {entry}')
    return match[0]


def install(canonical, prepared, *, literal):
    names = [owner for owner in OWNERS if f'void {owner}(' in canonical]
    if len(names) != 1:
        raise ValueError('Expected one configured spatial removal provider')
    owner, = names
    entry, state, image, pin, child = OWNERS[owner]
    raw, current = (body(text, entry, state) for text in (canonical,prepared))
    title = image == 'TitleUpdate15'
    if digest(raw) != pin or (not title and literal):
        raise ValueError(f'Canonical spatial removal body or fixed image changed at {entry}')
    if literal:
        from native_frame_misc_replacements import markers
        begin, end, _, _ = markers(entry)
        references = re.findall(re.escape(begin)+r'(.*?)'+re.escape(end), prepared, re.S)
        if (len(references) != 1 or digest(references[0].rstrip('\n')) !=
                'e04c6c42c80082d1dba5c528c67becbe5d5d36ce41191725f6ed1c9b8af5ff46'):
            raise ValueError(f'Prepared spatial removal reference differs at {entry}')
        prepared = prepared.replace(begin + references[0] + end, '', 1)
        expected_pin = 'e9311ca95310f6b0e93c3d310c64ba8832899e497dcfdaa6454b6b09f4861d2e'
    else:
        expected_pin = pin
    if digest(current) != expected_pin:
        raise ValueError(f'Prepared spatial removal body differs at {entry}: {digest(current)}')
    for source in (canonical,prepared):
        if source.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1:
            raise ValueError(f'Spatial removal public route changed at {entry}')
        if title and source.count(f'case 0x{entry}u:run_{entry}(s);return;') != 1:
            raise ValueError(f'Spatial removal internal route changed at {entry}')
        if not title and (source.count('SourcePhysicsContactImage::MapPack11},animation(owners)') != 1 or
                          source.count(f'if(target==0x{entry}u){{run_{entry}(s);return;}}') != 1):
            raise ValueError(f'Fixed spatial removal image or dispatch changed at {entry}')
    header = current.split('\n',1)[0]
    tag = 'true' if literal else 'false'
    template = f'{tag}, SourcePhysicsContactImage::{image}'
    if child:
        include = REMOVAL_INCLUDE
        action = (f'    halo2::native_observed_partition_removal::remove<{template}>(s,\n'
                  '        [](auto &active, auto target, auto site) { dispatch(active, target, site, false); });\n')
    else:
        include = DATUM_INCLUDE
        action = f'    halo2::native_observed_datum_delete::erase<{template}>(s);\n'
    if title:
        # In the ordinary prepared input the authenticated allocator switch
        # already owns this external entry. The raw alias must expose the
        # same owner for these two call sites before its required fallback.
        # Preserve all other call sites and the legacy reference switches.
        if not literal:
            dispatch = re.search(r'^static void dispatch\(WorldState &s,std::uint32_t target,'
                                 r'std::uint32_t site,bool tail\)\{[^\n]*\}', prepared, re.M)
            fallback = 'default:s.required(site,target,tail);return;}}'
            if not dispatch or dispatch[0].count(fallback) != 1:
                raise ValueError('Raw spatial removal datum dispatch changed')
            native = ('default:if(!tail&&target==0x16e8a0u&&(site==0x1d3121u||site==0x1d3160u))'
                      '{halo2::native_observed_datum_delete::erase<false,SourcePhysicsContactImage::TitleUpdate15>(s);return;}'
                      's.required(site,target,tail);return;}}')
            prepared = prepared.replace(dispatch[0], dispatch[0].replace(fallback,native), 1)
            include += DATUM_INCLUDE
        else:
            call = ('halo2::native_allocator_owner_detail::dispatch(s,target,'
                    '[](auto &v,std::uint32_t owner,std::uint32_t call_site,bool is_tail)'
                    '{dispatch(v,owner,call_site,is_tail);})')
            if prepared.count(call) != 1:
                raise ValueError('Selected spatial removal datum dispatch changed')
            prepared = prepared.replace(call, call[:-1]+',site,tail)', 1)
    return include + prepared.replace(current, header+'\n'+action+'}', 1), {
        entry: dict(owner=owner, image=image, original_body_sha256=pin, child=child,
                    observation_sites=50 if child else 62, literal_callbacks=literal, reference_body_retained=False)
    }


def install_datum_copy(canonical, prepared, owner, *, specialized):
    source_entry = DATUM_COPIES[owner]
    raw, current = (body(text, source_entry, 'WorldState') for text in (canonical, prepared))
    original_pin, prepared_pin = DATUM_COPY_PINS[source_entry]
    if digest(raw) != original_pin or digest(current) != (prepared_pin if specialized else original_pin):
        raise ValueError(f'Complete datum deletion compiler input changed in {owner}')

    from native_model_marker_lookup_replacements import function

    pool = source_entry == '16d4c0'
    title = 'SourcePhysicsContactImage::TitleUpdate15'
    fixed = 'SourcePhysicsContactImage::MapPack11'
    shape = 'WorldState s{m,observe,services,image};' if pool else f'constexpr auto image={title};'
    raw_target = f'selected(0x{source_entry}u,s.image)'
    selected_target = f'(s.image=={fixed}?0x16d4c0u:0x16e8a0u)' if pool else '0x16e8a0u'
    for text, target in ((canonical,raw_target), (prepared,selected_target if specialized else raw_target)):
        public = function(text, owner)
        if public.count(f'case 0x{source_entry}u:run_{source_entry}(s);break;') != 1 or shape not in public:
            raise ValueError(f'Public datum deletion dispatch or selected image changed in {owner}')
        internal = function(text, 'dispatch')
        dispatch = f'if(target=={target}){{run_{source_entry}(s);return;}}'
        if internal.count(dispatch) != 1:
            raise ValueError(f'Internal datum deletion dispatch changed in {owner}')
    action = 'halo2::native_observed_datum_delete::erase'
    if pool:
        resolver = function(canonical, 'selected')
        projection = {int(src,16):int(dst,16) for src,dst in re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', resolver)}
        callbacks = {int(word,16) for word in re.findall(r'\binstruction\(selected\(0x([0-9a-f]+)u,s.image\)\)', raw)}
        if len(callbacks) != 62 or any(projection.get(pc) != pc + 0x13e0 for pc in callbacks):
            raise ValueError(f'Datum deletion instruction projection changed in {owner}')
        instructions = f'    if (s.image == {title})\n        {action}<false, {title}, {fixed}>(s);\n'
        instructions += f'    else\n        {action}<false, {fixed}>(s);'
    else:
        tag = 'true' if specialized else 'false'
        instructions = f'    {action}<{tag}, {title}>(s);'
    header = current.split('\n',1)[0]
    output = prepared.replace(current, f'{header}\n{instructions}\n}}', 1)
    return DATUM_INCLUDE + output, {source_entry: dict(owner=owner, observation_sites=62,
        original_body_sha256=original_pin, literal_callbacks=specialized and not pool,
        image='MapPack11/TitleUpdate15' if pool else 'TitleUpdate15',
        store_pc_image='MapPack11' if pool else 'TitleUpdate15', reference_body_retained=False)}


def install_vehicle_datum_copy(canonical, prepared):
    from native_model_marker_lookup_replacements import function

    owner = 'source_run_physics_vehicle_environment_state_runtime'
    name = 'run_16e8a0'
    original = function(canonical, name)
    original_pin = '750f6d55641f51d1fd13eb0e08492219d1cdd6048de4d3fc38cf51b3d05dd0a3'
    if digest(original) != original_pin or function(prepared, name) != original:
        raise ValueError('Complete vehicle datum deletion body changed')
    for text in (canonical,prepared):
        public = function(text, owner)
        if (public.count(f'case 0x16e8a0u:{name}(s);break;') != 1 or
                public.count(f'if(call.target==0x16e8a0u){{{owner}(') != 1 or
                'MathState s{m,observe,bound,SourcePhysicsContactImage::TitleUpdate15};' not in public or
                text.count(f'{name}(s);') != 4):
            raise ValueError('Vehicle datum deletion public or direct dispatch changed')
    body = ('void run_16e8a0(MathState &s) {\n'
            '    halo2::native_observed_datum_delete::erase<false, SourcePhysicsContactImage::TitleUpdate15>(s);\n}')
    return DATUM_INCLUDE + prepared.replace(original,body,1), {'16e8a0':dict(
        owner=owner, original_body_sha256=original_pin, observation_sites=62, literal_callbacks=False,
        image='TitleUpdate15', store_pc_image='TitleUpdate15', reference_body_retained=False)}
