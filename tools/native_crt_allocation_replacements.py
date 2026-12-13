"""Bind the original World CRT allocation calls and the fixed 1.1 heap getter."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "halo2/detail/native_crt_allocation.hpp"\n'
DETAIL = 'halo2::native_crt_allocation'
WORLD = {
    '2d7969': ('8f880fe83fe5d200b83f0a26d759427d2ff9866b6d7cb2b448074960c1ee7af0',
               'bccb08f94267b91a1f9c0e8229b0749e057b0041fdea602f28897dec1ef79972',
               'process_heap', 'heap_getter_observation_offset', '', 2),
    '329353': ('4b2f303d26c8e39c8eaa8f56887387d84da35cb54287604c8c27ec4a92b2b4da',
               '24647553e2a81e904d33e38a498e32407512790255ebc134ec18cd42cd40e4e5',
               'attempt', 'crt_observation_offset', ', run_2d7969, run_2dac5e', 14),
    '32937a': ('3d0af52befdb98cd31b8d98956fd6a2a2add511c2ae91bb3f2fdd47017ea7e59',
               '0cec4e7853af9cf371005640d76f8607d7fa9cdefc412c938955a0967c633a60',
               'allocate_with_retry', 'crt_observation_offset', ', run_329353, run_3293b8', 16),
    '3293a6': ('74978eab501dea0371f9fa414e390badf17413f22f69c47a6be58d09e007bc3b',
               '496bb75279a3020c9c410b61536def9d1c9fd4bba82aad76381f2a7d54b454c6',
               'allocate', 'crt_observation_offset', ', run_32937a', 6),
}
FIXED_GETTER = '6e1805c8e739bb8ac45a6a730da49cf22cd5122f5e019100fec343906ab0fa67'
WORLD_FREE_ROUTE_PINS = {
    'run_27db30': ('c71ef84906afc8b1fd7d68c07ad4b89359f1755491e1ed4be1fa18ecd9e34a6a',
                   '258ddc02a986557635d70421ad618ff49e819a48013a7b13cf4f065719e3edd0'),
    'dispatch': ('c5ea0c5e4c241d9a0b448bea12cb9fc24cc8a208b0d861a57d22dd9dc0fc143c',
                 '9035cefe73aef945554d109aa7a2256ee0a3f52c1fc0499a416d8c4b9c52ab00'),
}
WORLD_DISPATCH = 'static void dispatch(ObservedWorldState &s,std::uint32_t target,std::uint32_t site,bool tail){'
WORLD_FREE_ARM = '''
    if(target==0x327909u && s.image==SourcePhysicsContactImage::MapPack11) {
        halo2::native_tu15_crt_exit::tail_free_crt_block<false, SourcePhysicsContactImage::MapPack11>(s,
            [](ObservedWorldState &state, std::uint32_t callee, std::uint32_t origin, bool is_tail) {
                dispatch(state,callee,origin,is_tail);
            });
        return;
    }
'''
WORLD_CLEANUP_PINS = (
    '252a51bbdec04cb34fbeecf8a7e03ed3e79dc36fc5d97d271363fb00691e5ea9',
    '1aee8275c8ec23d83088d3ac5002253fc1ec53d9e533584c59ac01cd51cff617',
)
WORLD_CLEANUP_INCLUDE = '#include "physics/runtime/native_crt_array_destruction.hpp"\n'
WORLD_OPERATOR_NEW_INCLUDE = '#include "physics/runtime/native_crt_allocate_or_throw.hpp"\n'


def install_throwing_allocation(canonical, output, *, specialized):
    name = 'run_32684b'
    raw = '690ec9327b53d6bcb7f7cdcc5721ee03d01925e303f4dfd6674cc3457bfdee76'
    prepared = 'd289de88b5c78028d7bbb0bb1330a5774919ee74f6cecf43cf9860905e098ee0'
    current = function(output, name)
    selected = function(output, 'selected')
    dispatch = function(output, 'dispatch')
    target = ('(s.image==SourcePhysicsContactImage::MapPack11?0x32684bu:0x32a3bbu)'
              if specialized else 'selected(0x32684bu,s.image)')
    if (WORLD_OPERATOR_NEW_INCLUDE in output or digest(function(canonical, name)) != raw or
            digest(current) != (prepared if specialized else raw) or
            output.count('case 0x32684bu:run_32684b(s);break;') != 1 or
            dispatch.count(f'if(target=={target}){{{name}(s);return;}}') != 1 or
            dispatch.count('if(target==selected(0x3293b8u,s.image)){run_3293b8(s);return;}') != 1 or
            not dispatch.endswith('s.required(site,target,tail);}') or '0x3268aeu' in dispatch or '0x32a41eu' in dispatch or
            any(selected.count(f'case 0x{disc}u:return 0x{tu15}u;') != 1 for disc, tu15 in
                (('3268ae', '32a41e'), ('3293b8', '32cf28'), ('3293a6', '32cf16')))):
        raise ValueError('World throwing allocation entry or its authenticated child routes changed')
    native = f'''static void {name}(ObservedWorldState &s) {{
    const auto resolve = [&](auto address) {{ return selected(address, s.image); }};
    const auto route = [](ObservedWorldState &state, std::uint32_t target, std::uint32_t origin) {{
        dispatch(state, target, origin, false);
    }};
    if (s.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15)
        {DETAIL}::allocate_or_throw<{DETAIL}::crt_observation_offset>(s, resolve, run_3293a6, route);
    else
        {DETAIL}::allocate_or_throw<0>(s, resolve, run_3293a6, route);
}}'''
    return WORLD_OPERATOR_NEW_INCLUDE + output.replace(current, native, 1), dict(
        entry='32684b', provider='world', image='MapPack11/TitleUpdate15', canonical_sha256=raw,
        compiler_input_sha256=digest(current), observation_sites=16, literal_callbacks=False,
        observation_policy='selected or canonical instruction and store PCs', failure_required_site='32685d',
        failure_owner={'MapPack11': '3268ae', 'TitleUpdate15': '32a41e'},
    )


def install_remaining_array_destruction(canonical, output, *, specialized):
    entry = '329233'
    name = 'run_' + entry
    original = function(canonical, name)
    current = function(output, name)
    raw, prepared = WORLD_CLEANUP_PINS
    public = f'case 0x{entry}u:{name}(s);break;'
    target = '(s.image==SourcePhysicsContactImage::MapPack11?0x329233u:0x32cda3u)' if specialized else 'selected(0x329233u,s.image)'
    if (WORLD_CLEANUP_INCLUDE in output or digest(original) != raw or
            digest(current) != (prepared if specialized else raw) or output.count(public) != 1 or
            function(output, 'dispatch').count(f'if(target=={target}){{{name}(s);return;}}') != 1 or
            function(output, 'run_32933b').count(f'{name}(s);') != 1 or
            function(output, 'selected').count('case 0x41bcd8u:return 0x41f748u;') != 1):
        raise ValueError('World remaining-array destruction body or its route changed')
    for child, pin in (
        ('run_326b74', 'b92f81f67134b2da480fdf3d61c6f79ca3b2604dd64c0bbc6b23e23908ebc361'),
        ('run_326baf', 'dad4625d84f8fbd1d202c924a76f29f556cec3b04a057c7140ed8a2ae29e89e2'),
    ):
        if digest(function(output, child)) != pin:
            raise ValueError(f'World remaining-array destruction lost frame child {child}')
    native = f'''static void {name}(ObservedWorldState &s) {{
    using Image = SourcePhysicsContactImage;
    const auto route = [](ObservedWorldState &state, std::uint32_t target, std::uint32_t origin) {{
        dispatch(state, target, origin, false);
    }};
    const auto destroy = [&]<Image Executable, Image Observation>() {{
        halo2::native_crt_array_destruction::destroy_remaining<Executable, Observation>(s,
            run_326b74, run_326baf, route);
    }};
    if (s.image == Image::MapPack11)
        destroy.template operator()<Image::MapPack11, Image::MapPack11>();
    else if (s.selected_observation_pcs)
        destroy.template operator()<Image::TitleUpdate15, Image::TitleUpdate15>();
    else
        destroy.template operator()<Image::TitleUpdate15, Image::MapPack11>();
}}'''
    output = output.replace(current, native, 1)
    return WORLD_CLEANUP_INCLUDE + output, dict(
        entry=entry, image='MapPack11/TitleUpdate15', provider='world', observation_sites=14,
        canonical_sha256=raw, compiler_input_sha256=digest(current), literal_callbacks=False,
        observation_policy='selected or canonical instruction and store PCs',
        image_scope={'MapPack11': '41bcd8', 'TitleUpdate15': '41f748'}, required_site='329251',
    )


def install_array_construction(canonical, output, *, specialized):
    entries = {
        '3292f1': ('32ce61', 22, 'construct', 'run_326b74, run_326baf, run_32933b, route',
                   'ae0e353c5ab2fefb6bf5d8055bcdeb230bc1ad6d7f37c46c920199890e238e1f',
                   'a5491dbcc5341add14d8d9b1b3f821e1760ab98837fbffd51563b6f405cce18e'),
        '32933b': ('32ceab', 8, 'finish_construction', 'run_329233',
                   'c68c2665704f9a86e0f0a81c8ce62ce80a0d7417e67fe90ca7f5862e12c03bc7',
                   '9c6ce0ececd92bbd6e8484d3bbc18d119a397d73b03ec4b570e8228c21c37bda'),
    }
    dispatch = function(output, 'dispatch')

    def dispatcher_arm(disc, tu15):
        target = (f'(s.image==SourcePhysicsContactImage::MapPack11?0x{disc}u:0x{tu15}u)'
                  if specialized else f'selected(0x{disc}u,s.image)')
        return f'if(target=={target}){{run_{disc}(s);return;}}'

    if (WORLD_CLEANUP_INCLUDE not in output or 'destroy_remaining<' not in function(output, 'run_329233') or
            dispatch.count(dispatcher_arm('2e7d80', '2eb830')) != 1 or
            digest(function(output, 'run_2e7d80')) != '0af75c6ab93c151e78ecb1f7e4dce1f9262dac0c7277352498ea8c063a360c5e' or
            function(output, 'run_2e8260').count('run_3292f1(s);') != 1 or
            function(output, 'selected').count('case 0x41bcf8u:return 0x41f768u;') != 1):
        raise ValueError('World array construction lost its caller, scope, or qualified children')

    bindings = {}
    for entry, (tu15, sites, kernel, children, raw, prepared) in entries.items():
        name = 'run_' + entry
        current = function(output, name)
        if (digest(function(canonical, name)) != raw or digest(current) != (prepared if specialized else raw) or
                output.count(f'case 0x{entry}u:{name}(s);break;') != 1 or
                dispatch.count(dispatcher_arm(entry, tu15)) != 1):
            raise ValueError(f'World array construction owner {entry} or its route changed')
        route = '''
    const auto route = [](ObservedWorldState &state, std::uint32_t target, std::uint32_t origin) {
        dispatch(state, target, origin, false);
    };''' if kernel == 'construct' else ''
        native = f'''static void {name}(ObservedWorldState &s) {{
    using Image = SourcePhysicsContactImage;{route}
    const auto run = [&]<Image Executable, Image Observation>() {{
        halo2::native_crt_array_destruction::{kernel}<Executable, Observation>(s, {children});
    }};
    if (s.image == Image::MapPack11)
        run.template operator()<Image::MapPack11, Image::MapPack11>();
    else if (s.selected_observation_pcs)
        run.template operator()<Image::TitleUpdate15, Image::TitleUpdate15>();
    else
        run.template operator()<Image::TitleUpdate15, Image::MapPack11>();
}}'''
        output = output.replace(current, native, 1)
        bindings[entry] = dict(entry=entry, image='MapPack11/TitleUpdate15', provider='world',
                               observation_sites=sites, canonical_sha256=raw, compiler_input_sha256=digest(current),
                               literal_callbacks=False, observation_policy='selected or canonical instruction and store PCs')
    return output, bindings


def install(canonical, output, *, specialized):
    if INCLUDE in output:
        raise ValueError('CRT allocation binding was already applied')
    if 'void source_run_death_startup_bodies_1_1(' in canonical:
        from native_mappack11_crt_replacements import install as install_mappack11_crt
        original = function(canonical, 'run_2d7969')
        if (digest(original) != FIXED_GETTER or output.count(original) != 1 or
                output.count('case 0x2d7969u:run_2d7969(s);break;') != 1):
            raise ValueError('MapPack11 death startup heap getter changed')
        native = f'''[[gnu::noinline]] static void run_2d7969(State &s) {{
    {DETAIL}::process_heap<0>(s, [](auto operand) {{ return operand; }});
}}'''
        output, bindings = install_mappack11_crt(canonical, output.replace(original, native, 1))
        bindings['2d7969'] = dict(image='MapPack11', observation_sites=2, canonical_sha256=FIXED_GETTER)
        return INCLUDE + output, bindings

    if 'void source_run_physics_world_runtime_selected_observations(' not in canonical:
        raise ValueError('CRT allocation requires the selected World provider')
    for name, (raw, prepared) in WORLD_FREE_ROUTE_PINS.items():
        if (digest(function(canonical, name)) != raw or
                digest(function(output, name)) != (prepared if specialized else raw)):
            raise ValueError(f'MapPack11 World CRT free route {name} changed')
    if output.count(WORLD_DISPATCH) != 1:
        raise ValueError('MapPack11 World CRT free dispatcher changed')
    output = output.replace(WORLD_DISPATCH, WORLD_DISPATCH + WORLD_FREE_ARM, 1)
    output = '#include "physics/runtime/native_tu15_crt_exit.hpp"\n' + output
    bindings = {}
    for entry, (raw, prepared, name, offset, children, sites) in WORLD.items():
        original = function(canonical, 'run_' + entry)
        current = function(output, 'run_' + entry)
        target = f'(s.image==SourcePhysicsContactImage::MapPack11?0x{entry}u:'
        direct = f'if(target==selected(0x{entry}u,s.image)){{run_{entry}(s);return;}}'
        public = f'case 0x{entry}u:run_{entry}(s);break;'
        if (digest(original) != raw or digest(current) != (prepared if specialized else raw) or
                canonical.count(direct) != 1 or output.count(public) != 1 or
                (target not in function(output, 'dispatch') if specialized else output.count(direct) != 1)):
            raise ValueError(f'World CRT allocation owner {entry} or its route changed')
        native = f'''static void run_{entry}(ObservedWorldState &s) {{
    const auto resolve = [&](auto operand) {{ return selected(operand, s.image); }};
    if (s.selected_observation_pcs && s.image == SourcePhysicsContactImage::TitleUpdate15)
        {DETAIL}::{name}<{DETAIL}::{offset}>(s, resolve{children});
    else
        {DETAIL}::{name}<0>(s, resolve{children});
}}'''
        output = output.replace(current, native, 1)
        bindings[entry] = dict(image='MapPack11/TitleUpdate15', observation_sites=sites,
                               canonical_sha256=raw)

    retry = f'''static void run_3293b8(ObservedWorldState &s) {{
    const auto tu15 = s.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto cell = tu15 ? 0x48d4fcu : 0x4881fcu;
    const auto resume = tu15 ? 0x32cf37u : 0x3293c7u;
    const auto call = [](auto &state, auto target, auto site) {{ dispatch(state, target, site, false); }};
    if (s.selected_observation_pcs && tu15)
        {DETAIL}::retry<{DETAIL}::crt_observation_offset>(s, cell, resume, call);
    else
        {DETAIL}::retry<0>(s, cell, resume, call);
}}'''
    declaration = 'static void run_32937a(ObservedWorldState &);'
    definition = 'static void run_32937a(ObservedWorldState &s) {'
    dispatch = WORLD_DISPATCH
    public = 'case 0x32937au:run_32937a(s);break;'
    if (any(output.count(marker) != 1 for marker in (declaration, definition, dispatch, public)) or
            output.count('case 0x3293b8u:return 0x32cf28u;') != 1 or 'run_3293b8(' in canonical):
        raise ValueError('World CRT retry insertion or selected address changed')
    output = output.replace(declaration, 'static void run_3293b8(ObservedWorldState &);\n' + declaration, 1)
    output = output.replace(definition, retry + '\n\n' + definition, 1)
    output = output.replace(dispatch, dispatch + 'if(target==selected(0x3293b8u,s.image)){run_3293b8(s);return;}', 1)
    output = output.replace(public, public + '\ncase 0x3293b8u:run_3293b8(s);break;', 1)
    bindings['3293b8'] = dict(image='MapPack11/TitleUpdate15', observation_sites=13)
    from native_crt_bounded_bytes_legacy_replacements import install as install_legacy_bytes
    output, entry = install_legacy_bytes(canonical, output, owner='world', specialized=specialized)
    bindings[entry['entry']] = entry
    output, entry = install_remaining_array_destruction(canonical, output, specialized=specialized)
    bindings[entry['entry']] = entry
    output, array_entries = install_array_construction(canonical, output, specialized=specialized)
    bindings.update(array_entries)
    output, entry = install_throwing_allocation(canonical, output, specialized=specialized)
    bindings[entry['entry']] = entry
    return INCLUDE + output, bindings
