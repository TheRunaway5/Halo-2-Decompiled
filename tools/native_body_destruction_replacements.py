"""Bind the TU1.5 entity and body destruction owners in the World runtimes."""

from hashlib import sha256
import re


INCLUDE = '#include "physics/runtime/native_tu15_body_destruction_frame.hpp"\n'
LIVE = {
    '31b610': '1e80b82d13006b9286fced8b82da22b1b7a5cd0f7c0c851d18cdc0f9de2b50a5',
    '31b4b0': 'b4b1b89d14a683c6c55f0bb05a1d072c95a08aac5c72735e2c973be11e4a3f8b',
    '324870': 'a3d383d0820548e69da64851c3e5e365bda2d38fd2eeda61c736a243252d9711',
    '3248a0': '4837d8c2721ee23205c500a83b9f6182c689510c293e4cdd96afa645af5557fc',
    '315400': 'd913dfb1c5a9dec70c125f2a98e619672fc0a248793ea92fca27c0d7d36532f3',
    '315fa0': '2ec8b855843267251065a14fab1d4b963addd1d2b406b2c95897771748c42c27',
    '31fd50': '525b73fa253516cdc15edc002abda0dc317328ea03caac66667ff2f5aab30c1e',
    '31e7f0': 'e0f974bcbb8aa790ff208993e8fff3fbe82666c5864e6eff84e174e12590f716',
    '1f3690': '665c9b3d565daa73244b8772377cb891ff323f7b09865355da8333babebb760e',
    '306470': '654a32c3f693ae50f560b7fd36e9f2e70a5e2dd4e8e94ea13ca1b94710504150',
    '2e11e0': 'ddc9285be203c4506a2d96da3d1427824eabb0601a42943bbacaaf7aa2f98326',
    '2e33f0': '141c067aa2c2b67ade065ee575835b3b6cbe259373b3429882a805822f85bfbb',
    '2e3350': '578ad088e5708e13a3fa0c86dfd6185bb8ac1dfd1da007499e695b86d60b2c50',
    '2e32e0': 'c369e8f5198ff9d8f5e162d8b1e1b5425059a579a7234c695d81f18ccca4eaff',
    '2e3430': 'fdc8a932fdbaa010ef2e0923e1a29f4acc39cc4cbb55b75a27463fa62b2f3395',
    '2e3300': 'aca8d2d58185b75f334af99d4aee19f8e275012d84cd8fa587441e3889c8ead7',
    '2e3370': '1221b3268b2ba94e43ea3cbd106ebd5bfb11229cdee14ae1383f2f620fe15263',
    '2e2e90': '799fbf708d3bda1a48d81f4ee3cb08b7f904077eb038212e97623da47588c63d',
}
WORLD = {
    'dd970': ('b4150', '59efb0d5227a7b49d228d658a870e542a4571c6f4d9bb4c4f0e4cc91ee82b58a',
              'native_tu15_body_destruction_frame::destroy_reference_header'),
    '148a70': ('149e00', '915923a18cf561d7fe1392ed3ca9f135e3d628e8761115b76fbe8871fae8de85',
               'native_tu15_sized_release_frame::release'),
    '22eb20': ('233420', '98e792c6f7294217f29821322c57e878c75a072ea48ec54be9c5080d688fa563',
               'native_tu15_sized_release_frame::release_to_pool'),
    '27db80': ('2815f0', '86aa8024d7a71da5b67a394eb13a6b855fa285c23ee712a8aa8127a5e5ebd9bc',
               'native_tu15_body_deletion_listener_frame::remove'),
    '2dd7f0': ('2e12a0', '4ca6150c20f2933d79dbce5be52f76480029a24f1322661a175cbafbfe27728f',
               'native_tu15_base_lock_frame::write_object_lock_flag'),
    '1d53c0': ('1d9c80', '43e86354dd7eaa58a23fa075cf9fe6443b1286d263ee52b39793ff559155b169',
               'native_tu15_body_destruction_frame::destroy_gameplay_policy'),
}
REFERENCE_SWITCHES = {
    '148a70': 'native_array_allocator_detail',
    '22eb20': 'native_pool_allocator_detail',
}
FOOTER = 'throw std::runtime_error("Original solver fell outside authenticated CFG");\n}'


def body(text, name, state):
    return re.search(rf'static void run_{name}\({state} &s\) \{{.*?\n\}}', text, re.S)


def authenticate(canonical, entry, state, digest):
    original = body(canonical, entry, state)
    if (not original or sha256(original[0].encode()).hexdigest() != digest or
            canonical.count(f'case 0x{entry}u:run_{entry}(s);break;') != 1):
        raise ValueError(f'TU1.5 body destruction owner {entry} changed')


def install(canonical, output):
    if INCLUDE in output:
        return output, []
    entries = []
    if 'void source_run_physics_live_support_tu15(' in canonical:
        if canonical.count('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;') != 1:
            raise ValueError('Live-support body destruction image changed')
        for entry, digest in LIVE.items():
            authenticate(canonical, entry, 'WorldState', digest)
            prepared = body(output, entry, 'WorldState')
            if not prepared or canonical.count(f'case 0x{entry}u:run_{entry}(s);return;') != 1:
                raise ValueError(f'Live-support body destruction dispatch {entry} changed')
            native = (
                f'static void run_{entry}(WorldState &s) {{\n'
                f'    halo2::native_tu15_body_destruction_frame::run(s,0x{entry}u,dispatch);\n'
                '    return;\n' + FOOTER)
            output = output[:prepared.start()] + native + output[prepared.end():]
            entries.append(entry)
    elif 'void source_run_physics_world_runtime_selected_observations(' in canonical:
        for canonical_entry, (actual, digest, owner) in WORLD.items():
            authenticate(canonical, canonical_entry, 'ObservedWorldState', digest)
            if canonical.count(f'case 0x{canonical_entry}u:return 0x{actual}u;') != 1:
                raise ValueError(f'World body destruction mapping {actual} changed')
            prepared = body(output, canonical_entry, 'ObservedWorldState')
            offset = (int(actual, 16) - int(canonical_entry, 16)) & 0xffffffff
            reference_checks = ' && !halo2::native_tu15_leaves::reference_mode()'
            if canonical_entry in REFERENCE_SWITCHES:
                reference_checks += (' && !halo2::native_partition_temporary_detail::reference_mode()'
                                     f' && !halo2::{REFERENCE_SWITCHES[canonical_entry]}::reference_mode()')
            prefix = (
                f'    if (s.image == SourcePhysicsContactImage::TitleUpdate15{reference_checks}) {{\n'
                f'        constexpr std::uint32_t image_delta = 0x{offset:x}u;\n'
                '        const auto delta = s.selected_observation_pcs ? 0u : image_delta;\n'
                '        const auto route = [delta](auto &v, auto target, auto site, bool tail) {\n'
                '            dispatch(v,target,site+delta-image_delta,tail);\n'
                '        };\n'
                '        halo2::native_tu15_wake_world_frame::Frame frame{s,route,delta};\n'
                f'        halo2::{owner}(frame);\n'
                '        return;\n'
                '    }\n')
            position = prepared.start() + prepared[0].index('\n') + 1
            output = output[:position] + prefix + output[position:]
            entries.append(actual)
    return (INCLUDE + output if entries else output), entries
