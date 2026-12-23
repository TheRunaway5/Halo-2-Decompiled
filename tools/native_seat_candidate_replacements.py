"""Install the seat query group and preserve host flags at its LiveSupport boundary."""

import hashlib
import re

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = ('#include "gameplay/units/native_tu15_seat_candidates.hpp"\n'
           '#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"\n')
CALLS = {
    'caf20': 'collect(run_caf20)',
    'cb520': ('test_marker(run_cd4a0,\n'
              '        [](auto& s){s.push(0xcb633u,0xcb638u);run_11f910(s);},\n'
              '        [](auto& s){s.push(0xcb651u,0xcb656u);run_11f910(s);}, run_bc200)'),
    'c9490': 'any_marker(run_bad60, run_cb520)',
    'cb090': 'choose(run_caf20, run_c9490, run_c9640, run_1d3bd0, run_cb7a0, run_1d17b0)',
}
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4', {
            'caf20': ('ea899efe73c2b7bf356b4469ff79f1f1773a12401d1889efbf9b53f6d6f0c9cb',
                       'f99b56ce120ac109aee597a0ad9b2bf2b36f55da5cf59d6ec7af5e085e794c6f'),
            'cb520': ('3333bc668e527eb36063c5e4a3ea6de38abc3f5d92f24a77c51e655a71e624cd',
                       '9175db82a19596fb01b5c9ce6e298a5f9deef1a994d54cb2296131fe3bfb3602'),
            'c9490': ('f0054790fc471ecd6ff6bce8e8b1968f84951e147d8310e16a0f483e0757a938',
                       '2a27821322636d4037d86dc94e37dd2616ef02941ccab0e13dc9f66aee1d3412'),
            'cb090': ('ca7c15df617eec7b44d26c67d32d4603809c4c27f59af1374e76071e12808195',
                       '1b049ecff2d95a28c4d420d835be33e24730d5821d515212093dd958911d3567'),
        }),
}
ENTRY = '''void source_run_physics_live_support_tu15(M &m,std::uint32_t entry,
    SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;
    FpScope scope(fp);LiveState s{m,observe,services,image};s.load(abi);'''
NATIVE_ENTRY = ENTRY.replace('FpScope scope', 'halo2::native_live_support::FpScope scope')


def prefix(state, entry):
    return f'\n    halo2::native_seat_candidates::Seats<{state}>{{{{s}}}}.{CALLS[entry]};'


# Raw and expanded LiveSupport switches. The only edit allowed in either
# complete entry is the FP scope, after the other owner checks have run.
PUBLIC = '912e109873b4775f13979a32e325106d74712a3e4a0bf43d5485d911cd01f35a'
SCOPED = {
    PUBLIC: '661e62afb96b9bbcb43ba822e2a80d8b3874ad8aaf8999b7380581087f7bbe0b',
    'ffc9732d5927d04b9969a9eb19cec9464d5d31de1340d72f13e477c9ea5f1858':
        '9c3c655476f8314523ebcdcb9e8c3eac196c55ca10d0626bd81aeeb39706a4c4',
}


def public_digest(source):
    entries = re.findall(r'^void source_run_physics_live_support_tu15\(.*?^\}', source, re.M | re.S)
    if len(entries) == 1:
        return hashlib.sha256(entries[0].encode()).hexdigest()


def install(canonical, output):
    expected = SCOPED.get(public_digest(output))
    if (not expected or public_digest(canonical) != PUBLIC or
            canonical.count(ENTRY) != 1 or output.count(ENTRY) != 1):
        return output, []
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)


def scope_entry(canonical, output):
    expected = SCOPED.get(public_digest(output))
    if (not expected or public_digest(canonical) != PUBLIC or output.count(INCLUDE) != 1 or
            output.count(ENTRY) != 1 or any(output.count(
                f'static void run_{entry}(WorldState &s) {{' + prefix('WorldState', entry) + '\n}'
            ) != 1 for entry in CALLS)):
        raise ValueError('Invalid LiveSupport seat group or public entry')
    changed = output.replace(ENTRY, NATIVE_ENTRY)
    if public_digest(changed) != expected:
        raise ValueError('Unexpected LiveSupport entry after FP scope change')
    return changed
