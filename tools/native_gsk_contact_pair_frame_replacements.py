"""Admit the exact World and Contact aliases of TU1.5 3038C0 / MapPack11 2FFE20."""

from native_model_marker_lookup_replacements import digest, function


ENTRY = '3038c0'
NAME = 'run_2ffe20'
INCLUDE = '#include "physics/runtime/native_tu15_gsk_contact_pair_frame.hpp"\n'
DETAIL = 'halo2::native_tu15_gsk_contact_pair_frame'
CANONICAL_SITES = (0x2ffe20,0x2ffe24,0x2ffe28,0x2ffe2b,0x2ffe2d,0x2ffe31,
                   0x2ffe3c,0x2ffe40,0x2ffe42,0x2ffe45,0x2ffe46,0x2ffe49)
POLICIES = {
    'world': ('void source_run_physics_world_runtime_selected_observations(',
              '4cb06d294d6f325ff3c91e99a42df394d4dd86eafc1f8657919bdd7689e4962d',
              '540f6b69e1a2f5c776594e2b11776b46c1c7b40abffc4c9f571ce4ab448f8141'),
    'contact': ('void source_run_physics_contact_runtime(',
                '0234f15a962b8750af58ec7eff4e46d213f041eaacade3ba78c67d9d03bcd46b',
                'ae0ecf0929b96b8dd5142ec7b2145863e8de6007a4bed9c7d7bd9da73061a3b1'),
}
RESOLVED_TARGET = '(s.image==SourcePhysicsContactImage::MapPack11?0x2ffe20u:0x3038c0u)'
RESOLVED_COMPARE = '(s.image==SourcePhysicsContactImage::MapPack11?0x2f4950u:0x2f83b0u)'
PUBLIC_ROUTE = 'case 0x2ffe20u:run_2ffe20(s);break;'


def install(canonical, emitted):
    policies = [policy for policy, (marker, _, _) in POLICIES.items() if marker in canonical]
    if not policies:
        return emitted, []
    policy, = policies
    marker, raw_pin, prepared_pin = POLICIES[policy]
    original = function(canonical, NAME)
    prepared = function(emitted, NAME)
    if (digest(original) != raw_pin or canonical.count(marker) != 1 or emitted.count(prepared) != 1 or
            canonical.count('case 0x2f4950u:return 0x2f83b0u;') != 1 or
            canonical.count('case 0x2ffe20u:return 0x3038c0u;') != 1 or
            canonical.count('if(target==selected(0x2ffe20u,s.image)){run_2ffe20(s);return;}') != 1 or
            emitted.count(f'if(target=={RESOLVED_TARGET}){{run_2ffe20(s);return;}}') != 1 or
            canonical.count(PUBLIC_ROUTE) != 1 or emitted.count(PUBLIC_ROUTE) != 1):
        raise ValueError('Original GSK contact-pair owner or dispatch identity changed')
    if policy == 'world' and digest(function(canonical, 'world_observation_pc')) != (
            'e7737aec3da9bece449c5ed4f579cbf69e01b287bf8aed9058f8ab5782d9362a'):
        raise ValueError('Original GSK World observation policy changed')
    start = prepared.index('{\n') + 2
    hook = f'    if ({DETAIL}::run_{policy}(s)) return;\n'
    if (prepared[start:].startswith(hook) and emitted.count(INCLUDE) == 1 and
            digest(prepared[:start] + prepared[start+len(hook):]) == prepared_pin):
        return emitted, [ENTRY]
    if digest(prepared) != prepared_pin or prepared.count(RESOLVED_COMPARE) != 1 or INCLUDE in emitted:
        raise ValueError('Specialized GSK contact-pair body changed')
    body = prepared[:start] + hook + prepared[start:]
    return INCLUDE + emitted.replace(prepared, body, 1), [ENTRY]
