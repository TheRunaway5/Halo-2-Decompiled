"""Bind the authenticated 1.1 CRT lock, TLS, unwind and shutdown entries."""

from native_model_marker_lookup_replacements import digest, function


IMAGE = 'false, SourcePhysicsContactImage::MapPack11'
ROUTE = '[](State &state, auto target, auto site) { dispatch(state, target, site, false); }'
EXIT = 'halo2::native_tu15_crt_exit'
THREAD = 'halo2::native_tu15_crt_thread'
STDIO = 'halo2::native_tu15_crt_stdio'
DESCRIPTOR = 'halo2::native_tu15_crt_descriptor'

REPLACEMENTS = {
    '1656a0': ('74318d842bb9b7342c47bfed4f359665f04309a2c9873260c58cfa8b734dcc0d', 29,
               'halo2::native_arena_crc32_update::run<false>(s, run_165700)'),
    '165700': ('d91ef1de0408d06746cc76003ed3d9d321d8788e54e6e574a80726f2c14cc571', 23,
               'halo2::native_arena_crc32_table::run<false>(s)'),
    '32803e': ('3f2f13e00a50c6af00567ecbd2cd5769b6f8a25ea130b63452856611d50cd383', 22,
               f'halo2::native_crt_time_frame::run<{IMAGE}>(s, run_336983, run_327290)'),
    '336983': ('9fcd3147357785ac233569d1bbbe1cd795f9f7d8213e892b93aa31012079c365', 1,
               f'halo2::native_crt_time_frame::tail<{IMAGE}>(s,\n'
               '        [](State &state, auto target, auto site, bool tail) { dispatch(state, target, site, tail); })'),
    '328505': ('47382e22af354ad1c144c5f326132c578327f9ed071a378dc8bba65f4298e040', 9,
               f'halo2::native_crt_random_frame::run<{IMAGE}>(s, run_32c609)'),
    '328274': ('800a8da886e897196bbf9c0cc5bfd7ea2cf1339d8cc6674a2dd117552e4c7131', 26,
               f'halo2::native_tu15_crt_string::compare_bounded_utf16<{IMAGE}>(s)'),
    '327290': ('0e71e59b2b454986d8042e796a5d9bec976f97c53b75eee22c608e5ef0088924', 43,
               f'halo2::native_tu15_crt_integer::quotient_unsigned_64<{IMAGE}>(s)'),
    '32909c': ('a368674f9f60102d545922bd6eeb061ba1ecc0e926884a2569f65fc7b25e483b', 37,
               'halo2::native_crt_ftol2::run<false, halo2::native_crt_ftol2::X87Status::UntrackedStores,\n'
               '                                SourcePhysicsContactImage::MapPack11, true>(s)'),
    '337a40': ('a71947cd6b4f1af1ec63e7111892e6b95ef06801112ecbffdf58e1ef84a6b04f', 3,
               'halo2::native_millisecond_clock_detail::run_fixed_mappack11(s)'),
    '32753e': ('dee195301a91eb504d314fce63c61a4db8da0019b7bbc5adaa68c64f5ef40adf', 2,
               'halo2::native_tu15_crt_lock_cleanup::finish_initialization_lock<false,\n'
               '        SourcePhysicsContactImage::MapPack11>(s, run_32a86f)'),
    '327544': ('ccc1259eef87a30641a05c5b340f643948a2e3bc64a10a1b6fab67a8b9bcbdce', 8,
               'halo2::native_crt_exit_registration::register_exit_status<false,\n'
               '        SourcePhysicsContactImage::MapPack11>(s, run_32750c)'),
    '33785c': ('f183265ef70fe0ce004c1459d2f65831c8f3f24ead2d2bea3a075b8887b0cab4', 19,
               'halo2::native_legacy_virtual_alloc_wrapper::run(s, SourcePhysicsContactImage::MapPack11, '
               + ROUTE + ')'),
    '32a866': ('aa39142b6d289bdc8cbb9349e36ecef900f07d574923882c08429a27fdc2b9d3', 4,
               'halo2::native_tu15_crt_lock_cleanup::initialization_lock<false, true,\n'
               '        SourcePhysicsContactImage::MapPack11>(s, run_32d120)'),
    '32a86f': ('9b20b52b0c91622821de2ae54633d2c4a80f859eb1eb1f1f1d3fe695d24f5e5f', 4,
               'halo2::native_tu15_crt_lock_cleanup::initialization_lock<false, false,\n'
               '        SourcePhysicsContactImage::MapPack11>(s, run_32d06e)'),
    '32c7a6': ('86c13609f3b5cd702668843b9e4c3d4d5b1df78fbe7c6506794e2994e2a96bc3', 30,
               f'{THREAD}::initialize_main_thread<{IMAGE}>(s, {ROUTE})'),
    '2d84e9': ('9e8af62e2ef633c0321997b681c567f2d15975b2bab2002d50f387258151b3a3', 22,
               f'{THREAD}::update_thread_notifications<{IMAGE}>(s, {ROUTE})'),
    '32cffc': ('657f19ab0888f5d40115671eb5a5a94b02f37af04e0815288c62e16d26189787', 27,
               f'{EXIT}::initialize_static_locks<{IMAGE}>(s, {ROUTE})'),
    '32d045': ('ab1d9b337e82991f76f3c46e5e4d299a2c7ed6048bb3635bada469034f199895', 16,
               f'halo2::native_tu15_crt_lock_cleanup::release_dynamic_locks<{IMAGE}>(s,\n'
               '        [](State &state, auto, auto, bool) { run_32b221(state); })'),
    '32d06e': ('a8adc0e21a2d0d9260d28bda7642432be5058b0b8fc84dffe020a4c47112f894', 4,
               f'{EXIT}::release_lock<{IMAGE}>(s, {ROUTE})'),
    '32d080': ('77b6ea05a02fc90846879181e15e8aeb2ec2c55fe2e1456ee9e9f8d110fecb00', 52,
               f'{EXIT}::initialize_lazy_lock<{IMAGE}>(s, {ROUTE})'),
    '32d120': ('c77b72871ec17fa6ef1feba6ecbe62aae19bb63f39f74823c72079884e746ebd', 17,
               f'{EXIT}::acquire_lock<{IMAGE}>(s, {ROUTE})'),
    '32ebcf': ('a278cd915eaebe9a6b22394cf8b6495a4563a653d41a8c82decadff615587e77', 5,
               f'{EXIT}::initialize_critical_section<{IMAGE}>(s, {ROUTE})'),
    '32ebdf': ('750f31e8f2c0d2dd8374fc6302e1641613782b2ec56060d777f32887f1e0ddf4', 15,
               f'{EXIT}::initialize_lock_record<{IMAGE}>(s, {ROUTE})'),
    '32b221': ('43982589a5aa5443040441d9c51e9fa831ca9534132d79eabf2ed68e00aacbbe', 24,
               f'{EXIT}::free_crt_block<{IMAGE}>(s, {ROUTE})'),
    '32c609': ('5a7dc054a1a106a70298139e203fc93a96e822047effc99f23bcd2b9a6674982', 41,
               f'{THREAD}::thread_context<{IMAGE}>(s, run_32e813, run_2d8674, {ROUTE})'),
    '2d8674': ('155d23a6e206ce03f47c9bbe859ff9b19b344d4ee9783369c4bfed0156649457', 3,
               f'{THREAD}::thread_token<{IMAGE}>(s)'),
    '32e813': ('9427ff0cfb41f7a9a6a388726a9cb0758d8d520315f03b2a14a84db27e4ecb0c', 29,
               f'{THREAD}::allocate_zeroed<{IMAGE}>(s, {ROUTE})'),
    '32b205': ('57e80668d2c5bedb04f40bad4e0b99db8438d6ebcb33b2a9f6b604aef4948b11', 8,
               f'{EXIT}::fatal_error<{IMAGE}>(s, {ROUTE})'),
    '32e7c5': ('7540dc68f0f1d3afb753a128d99b7f24e219f39cfb58352c48b43cbd7c683b3b', 13,
               f'{EXIT}::report_message<{IMAGE}>(s)'),
    '32e7f1': ('70992f0e310f5e3d4513b269e79b01d04075c1914b44feb159d14e44885d7f15', 11,
               f'{EXIT}::report_banner<{IMAGE}>(s, {ROUTE})'),
}
NEW_ENTRIES = {
    '326d7d': (31, f'{STDIO}::copy_bounded_utf16<{IMAGE}>(s)'),
    '32f977': (4, f'{EXIT}::missing_float_support<{IMAGE}>(s, run_32b205)'),
    '32da9c': (167, f'{DESCRIPTOR}::read_unlocked_descriptor<{IMAGE}>(s, {ROUTE})'),
    '2d8681': (100, f'{DESCRIPTOR}::read_file_handle<{IMAGE}>(s, {ROUTE})'),
    '32fa5d': (103, f'{DESCRIPTOR}::resize_descriptor<{IMAGE}>(s, {ROUTE})'),
    '2d8844': (56, f'{DESCRIPTOR}::set_end_of_file<{IMAGE}>(s, {ROUTE})'),
    '330237': (34, f'{DESCRIPTOR}::set_descriptor_mode<{IMAGE}>(s, {ROUTE})'),
    '32d117': (4, f'{EXIT}::release_initialization_lock<{IMAGE}>(s, {ROUTE})'),
    '32b270': (4, f'{EXIT}::release_heap_lock<{IMAGE}>(s, {ROUTE})'),
    '32b675': (3, f'{THREAD}::errno_address<{IMAGE}>(s, run_32c609)'),
    '2d7952': (6, f'{EXIT}::free_heap_allocation<{IMAGE}>(s, {ROUTE})'),
    '2d81a6': (10, f'{EXIT}::set_thread_last_error<{IMAGE}>(s)'),
    '3271b4': (9, f'{EXIT}::unwind::unwind_handler<{IMAGE}>(s)'),
    '3271d6': (33, f'{EXIT}::unwind::unwind_local_frame<{IMAGE}>(s, {ROUTE})'),
    '32726a': (10, f'{EXIT}::unwind::record_finalizer<{IMAGE}>(s)'),
    '32ec13': (7, f'{EXIT}::capture_lock_exception<{IMAGE}>(s)'),
    '32ec21': (9, f'{EXIT}::finish_failed_lock_initialization<{IMAGE}>(s, {ROUTE})'),
    '326b74': (19, 'halo2::native_process_startup::enter_exception_frame(s, [](auto operand) { return operand; })'),
    '326baf': (9, 'halo2::native_process_startup::leave_exception_frame(s)'),
    '32b322': (5, f'{STDIO}::finalize_streams<{IMAGE}>(s, {ROUTE})'),
    '329047': (4, f'{STDIO}::flush_all_streams<{IMAGE}>(s, {ROUTE})'),
    '328f22': (64, f'{STDIO}::flush_streams<{IMAGE}>(s, {ROUTE})'),
    '328fbd': (9, f'{STDIO}::release_flushed_stream<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '328fc2': (7, f'{STDIO}::release_flushed_stream<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '328fee': (4, f'{STDIO}::release_stream_table<false, 0x32cb5eu, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32e860': (41, f'{STDIO}::close_nonstandard_streams<{IMAGE}>(s, {ROUTE})'),
    '32e8db': (4, f'{STDIO}::release_stream_table<false, 0x33244bu, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32b365': (13, f'{STDIO}::stream_lock_by_index<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32b3b7': (13, f'{STDIO}::stream_lock_by_index<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32a878': (53, f'{EXIT}::exit_process<{IMAGE}>(s, {ROUTE})'),
    '32a92c': (7, f'{EXIT}::finish_exit<{IMAGE}, true>(s, {ROUTE})'),
    '32a92e': (6, f'{EXIT}::finish_exit<{IMAGE}>(s, {ROUTE})'),
    '32a93c': (6, f'{EXIT}::terminate<{IMAGE}>(s, {ROUTE})'),
    '32e6f8': (3, f'{EXIT}::restore_exception_filter<{IMAGE}>(s)'),
    '2d84d7': (4, f'{EXIT}::exchange_exception_filter<{IMAGE}>(s)'),
    '338289': (19, f'{EXIT}::debugger_output<{IMAGE}>(s)'),
    '328ef4': (22, f'{STDIO}::flush_stream<{IMAGE}>(s, {ROUTE})'),
    '328e97': (40, f'{STDIO}::flush_buffer<{IMAGE}>(s, {ROUTE})'),
    '328201': (22, f'{STDIO}::close_stream<{IMAGE}>(s, {ROUTE})'),
    '3281b5': (30, f'{STDIO}::close_unlocked_stream<{IMAGE}>(s, {ROUTE})'),
    '32b336': (17, f'{STDIO}::stream_lock_by_pointer<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32b388': (17, f'{STDIO}::stream_lock_by_pointer<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32824a': (4, f'{STDIO}::release_closing_stream<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '328247': (5, f'{STDIO}::release_closing_stream<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32c5de': (17, f'{STDIO}::release_stream_buffer<{IMAGE}>(s, {ROUTE})'),
    '32cf51': (46, f'{DESCRIPTOR}::write_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32de3b': (51, f'{DESCRIPTOR}::commit_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32c543': (42, f'{DESCRIPTOR}::close_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32c4c2': (52, f'{DESCRIPTOR}::close_unlocked_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32cb88': (51, f'{DESCRIPTOR}::acquire_descriptor_lock<{IMAGE}>(s, {ROUTE})'),
    '32cc28': (10, f'{DESCRIPTOR}::release_descriptor_lock<{IMAGE}>(s, {ROUTE})'),
    '32cb47': (19, f'{DESCRIPTOR}::descriptor_handle<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cafe': (22, f'{DESCRIPTOR}::descriptor_handle<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cfd5': (5, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x330b48u, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cfd8': (4, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x330b48u, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32ded6': (5, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x331a49u, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32ded9': (4, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x331a49u, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32c5b7': (5, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x33012au, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32c5ba': (4, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x33012au, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cc1c': (5, f'{DESCRIPTOR}::release_descriptor_initialization_lock<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cc1f': (4, f'{DESCRIPTOR}::release_descriptor_initialization_lock<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '2d8af0': (18, f'{DESCRIPTOR}::commit_file_handle<{IMAGE}>(s, {ROUTE})'),
    '2d837a': (11, f'{DESCRIPTOR}::close_file_handle<{IMAGE}>(s, {ROUTE})'),
    '2d817e': (9, f'{DESCRIPTOR}::get_thread_last_error<{IMAGE}>(s)'),
    '2d81d4': (7, f'{DESCRIPTOR}::set_thread_last_status<{IMAGE}>(s, {ROUTE})'),
    '32b67e': (3, f'{DESCRIPTOR}::dos_errno_address<{IMAGE}>(s, {ROUTE})'),
    '32b687': (35, f'{DESCRIPTOR}::map_dos_error<{IMAGE}>(s, {ROUTE})'),
    '32c8bc': (29, f'{DESCRIPTOR}::initialize_descriptor_table<{IMAGE}>(s, {ROUTE})'),
    '32cc4a': (113, f'{DESCRIPTOR}::allocate_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32cd1d': (6, f'{DESCRIPTOR}::release_descriptor_allocation_guard<false, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cd23': (4, f'{DESCRIPTOR}::release_descriptor_allocation_guard<false, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32cdbd': (4, f'{DESCRIPTOR}::release_descriptor_allocation_table<{IMAGE}>(s, {ROUTE})'),
    '32cdc6': (140, f'{DESCRIPTOR}::write_unlocked_descriptor<{IMAGE}>(s, {ROUTE})'),
    '2d876e': (90, f'{DESCRIPTOR}::write_file_handle<{IMAGE}>(s, {ROUTE})'),
    '32ef16': (51, f'{DESCRIPTOR}::seek_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32dd1e': (43, f'{DESCRIPTOR}::seek_unlocked_descriptor_32<{IMAGE}>(s, {ROUTE})'),
    '32dd90': (46, f'{DESCRIPTOR}::seek_locked_descriptor_32<{IMAGE}>(s, {ROUTE})'),
    '32de14': (5, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x331987u, true, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '32de17': (4, f'{DESCRIPTOR}::release_descriptor_finalizer<false, 0x331987u, false, SourcePhysicsContactImage::MapPack11>(s, {ROUTE})'),
    '2d8b90': (136, f'{DESCRIPTOR}::create_file<{IMAGE}>(s, {ROUTE})'),
    '32e8e4': (224, f'{DESCRIPTOR}::open_descriptor_worker<{IMAGE}>(s, {ROUTE})'),
    '32eb7a': (21, f'{DESCRIPTOR}::open_descriptor<{IMAGE}>(s, {ROUTE})'),
    '32ebbf': (6, f'{DESCRIPTOR}::release_open_descriptor<{IMAGE}>(s, {ROUTE})'),
    '2d88c8': (104, f'{DESCRIPTOR}::seek_file_handle<{IMAGE}>(s, {ROUTE})'),
    '32cab8': (21, f'{DESCRIPTOR}::publish_descriptor_handle<{IMAGE}>(s, {ROUTE})'),
}

# Cache startup already supplies its own native XAPI seek service.
# The CRT call goes through the original query/set protocol.
SCOPED_ENTRIES = {'2d88c8': ('32dd4b', '32ef52'), '2d8b90': ('32ea9a',),
                  '2d8681': ('32db16', '32dbe7'), '2d8844': ('32fb3a',)}


def wrapper(entry, call):
    return f'[[gnu::noinline]] static void run_{entry}(State &s) {{\n    {call};\n}}'


def install(canonical, output):
    bindings = {}
    for entry, (pin, sites, call) in REPLACEMENTS.items():
        original = function(canonical, 'run_' + entry)
        public = f'case 0x{entry}u:run_{entry}(s);break;'
        internal = f'if(target==0x{entry}u){{run_{entry}(s);return;}}'
        if (digest(original) != pin or output.count(original) != 1 or
                output.count(public) != 1 or output.count(internal) != 1):
            raise ValueError(f'MapPack11 CRT owner {entry} or its route changed')
        output = output.replace(original, wrapper(entry, call), 1)
        bindings[entry] = dict(image='MapPack11', observation_sites=sites, canonical_sha256=pin)

    anchor = '32d06e'
    declaration = f'static void run_{anchor}(State &);'
    definitions = '[[gnu::noinline]] static void run_' + anchor + '(State &s) {'
    dispatch = 'static void dispatch(State &s,std::uint32_t target,std::uint32_t site,bool tail){'
    public = f'case 0x{anchor}u:run_{anchor}(s);break;'
    if (any(output.count(marker) != 1 for marker in (declaration, definitions, dispatch, public)) or
            any(f'run_{entry}(' in canonical for entry in NEW_ENTRIES)):
        raise ValueError('MapPack11 CRT entry insertion changed')
    output = output.replace(declaration, ''.join(f'static void run_{entry}(State &);\n'
                                                  for entry in NEW_ENTRIES) + declaration, 1)
    internal_cases = []
    for entry in NEW_ENTRIES:
        condition = f'target==0x{entry}u'
        if entry in SCOPED_ENTRIES:
            callers = '||'.join(f'site==0x{site}u' for site in SCOPED_ENTRIES[entry])
            condition += f'&&({callers})&&!tail'
        internal_cases.append(f'if({condition}){{run_{entry}(s);return;}}')
    output = output.replace(dispatch, dispatch + ''.join(internal_cases), 1)
    nested_only = {'2d88c8', '2d8681', '2d8844'}
    output = output.replace(public, ''.join(f'case 0x{entry}u:run_{entry}(s);break;\n'
                                            for entry in NEW_ENTRIES if entry not in nested_only) + public, 1)
    output = output.replace(definitions, ''.join(wrapper(entry, call) + '\n\n'
                                                 for entry, (_, call) in NEW_ENTRIES.items()) + definitions, 1)
    bindings.update({entry: dict(image='MapPack11', observation_sites=sites)
                     for entry, (sites, _) in NEW_ENTRIES.items()})
    for entry, sites in SCOPED_ENTRIES.items():
        bindings[entry]['caller_sites'] = sites
    includes = ('#include "physics/runtime/native_legacy_virtual_alloc_wrapper.hpp"\n'
                '#include "physics/runtime/native_crt_exit_registration.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_exit.hpp"\n'
                '#include "physics/runtime/native_tu15_arena_crc32_table.hpp"\n'
                '#include "physics/runtime/native_tu15_arena_crc32_update.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_lock_cleanup.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_divide.hpp"\n'
                '#include "physics/runtime/native_crt_ftol2.hpp"\n'
                '#include "platform/native_tu15_millisecond_clock_entry.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_wide_compare.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_bounded_utf16.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_random_frame.hpp"\n'
                '#include "physics/runtime/native_crt_time_frame.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_missing_float.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_stdio.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_stream_io.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_allocation.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_write.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_seek.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_read.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_descriptor_resize.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_create_file.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_open_descriptor.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_file_api.hpp"\n'
                '#include "physics/runtime/native_tu15_crt_thread.hpp"\n')
    return includes + output, bindings
