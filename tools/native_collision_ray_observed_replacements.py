"""Bind the observed 16C620 frame, BSP filter, and initial query request."""

from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_entry.hpp"\n'
MASK = '16b940'
RAY = '16c620'
CONTACT_TREE = '16bb40'
CONTACT_TREE_CANONICAL = '8671ff1df10e59495b371f5907a6577ee9cbc0065935cdd0c8db35ef3f481ae4'
CONTACT_TREE_PREPARED = {
    '5d7a000b0f13dc5581eb88cdbcd2ee15a094104ca72a74bd8e1819756e0b2080',
    'be7b286ee230885268d3639a02bd5aea23060898646dfa55b09c725e4b37feb0',
}
CANONICAL = {
    MASK: '9379185fca1eb771f7dc6df593478a7c42e557e3237eebcb6a128e909d22220f',
    RAY: '20ad8a855c02588707354be2e1a78ef42704bb973c805f20e72f183073348e29',
}
PREPARED = {
    MASK: {'2863403edc601c75ad38123e002335111a0805661657a22eb1fe726d881ff852',
           '95fb4bcec4fcf72e2a9a540c14e4589ecc3193cd16c70820273f03d9e2248113'},
    RAY: {'ac9cbbcc9ef022a3fc9f8afe0640ab4b293db21281e1bb3d4249699c1db5573a',
          '0d55a43afee1df64a71197ed40bf13ae69070bec67658da9c747a80e25e436a3'},
}
RAY_BRIDGE_END = '    // END native collision ray 16c620\n'
RESUME = 's.instruction_literal(0x16c6e1u);'
STRUCTURE = 's.instruction_literal(0x16c6f2u);'
CLUSTERS = 'L16c7c1: '
HIT_CLUSTERS = 'L16c7c4: '
CLUSTER_EPOCH = 'L16c89f: '
CLUSTER = 'L16c8a5: '
CLUSTER_MODEL = 's.instruction_literal(0x16c908u);'
OBJECTS = 'L16ca8f: '
OBJECT_LIST = 'L16cb3d: '
OBJECT_SHAPE = 's.instruction_literal(0x16cbb7u);'
OBJECT_DONE = 'L16cc20: '
NEXT_CLUSTER = 'L16cc3c: '
ENDPOINT = 'L16cc5f: '
POINT = 'L16cc7e: '
CONTACT = 's.instruction_literal(0x16ccd1u);'
OBSERVED_MASK = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_collision_ray_entry::map_bsp_flags(s);
        return;
    }
'''
OBSERVED_RAY = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_collision_ray_entry::begin(s,
            [](auto &v) { run_16b940(v); }, [](auto &v) { run_1e68e0(v); });
        goto L_native_observed_collision_result;
    }
'''
OBSERVED_ENDPOINT = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::publish_endpoint(s)) return;
        goto L_native_observed_collision_contact;
    }
'''
OBSERVED_POINT = OBSERVED_ENDPOINT.replace('publish_endpoint(s)', 'publish_endpoint(s, false)')
OBSERVED_STRUCTURE = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (!halo2::native_tu15_observed_collision_ray_entry::accepts_structure_contact(s)) goto L16c7c1;
        halo2::native_tu15_observed_collision_ray_entry::publish_structure_contact(s);
        goto L16c7c4;
    }
'''
OBSERVED_CLUSTERS = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        using halo2::native_tu15_observed_collision_ray_entry::ClusterRoute;
        switch (halo2::native_tu15_observed_collision_ray_entry::route_clusters(s)) {
        case ClusterRoute::endpoint: goto L16cc7e;
        case ClusterRoute::cleanup: goto L16cc5f;
        case ClusterRoute::traverse: goto L16c8a5;
        }
    }
'''
OBSERVED_HIT_CLUSTERS = OBSERVED_CLUSTERS.replace('route_clusters(s)', 'route_clusters(s, false)')
OBSERVED_CLUSTER = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        using halo2::native_tu15_observed_collision_ray_entry::ClusterQuery;
        switch (halo2::native_tu15_observed_collision_ray_entry::select_cluster(s)) {
        case ClusterQuery::already_visited: goto L16cc3c;
        case ClusterQuery::no_structure: goto L16cab3;
        case ClusterQuery::empty_structure: goto L16ca8f;
        case ClusterQuery::structure: goto L_native_observed_cluster_model;
        }
    }
'''
OBSERVED_OBJECTS = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        using halo2::native_tu15_observed_collision_ray_entry::ClusterObjects;
        switch (halo2::native_tu15_observed_collision_ray_entry::query_cluster_objects(s,
            [](auto &v) { run_24dc90(v); }, [](auto &v) { run_16e360(v); },
            [](auto &v) { run_ba970(v); })) {
        case ClusterObjects::cleanup: goto L16cc5f;
        case ClusterObjects::cleanup_clear_vector: goto L16cc53;
        case ClusterObjects::next_cluster: goto L16cc3c;
        case ClusterObjects::list_empty: goto L16cc20;
        case ClusterObjects::traverse: goto L16cb3d;
        }
    }
'''
OBSERVED_NEXT_CLUSTER = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::advance_cluster(s)) goto L16c89f;
        goto L16cc5f;
    }
'''
OBSERVED_CLUSTER_EPOCH = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        halo2::native_tu15_observed_collision_ray_entry::reload_cluster_epoch(s);
        goto L16c8a5;
    }
'''
OBSERVED_OBJECT_LIST = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::visit_ray_objects(s,
            [](auto &v) { run_120fa0(v); }, [](auto &v) { run_ba9e0(v); }))
            goto L_native_observed_object_shape;
        goto L16cc20;
    }
'''
OBSERVED_OBJECT_DONE = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::finish_object_list(s)) goto L16cc3c;
        goto L16cc58;
    }
'''
OBSERVED_CONTACT = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::prepare_clearance(s,
            [](auto &v) { run_16bb40(v); }, [](auto &v) { run_14cdb0(v); },
            [](auto &v) { run_11e600(v); })) goto L16cdb4;
        return;
    }
'''
OBSERVED_CONTACT_TREE = '''    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass()) {
        if (halo2::native_tu15_observed_collision_ray_entry::resolve_contact_tree(s)) return;
        goto L_native_observed_contact_object;
    }
'''


def install(canonical, output):
    originals = {entry: function(canonical, 'run_' + entry) for entry in CANONICAL}
    prepared = {entry: function(output, 'run_' + entry) for entry in CANONICAL}
    if any(digest(text) != CANONICAL[entry] for entry, text in originals.items()):
        raise ValueError('Canonical LiveSupport TU1.5 observed collision ray owner changed')
    if (output.count(INCLUDE) == 1 and OBSERVED_MASK in prepared[MASK]
            and all(fragment in prepared[RAY] for fragment in (
                OBSERVED_RAY, OBSERVED_ENDPOINT, OBSERVED_POINT, OBSERVED_STRUCTURE, OBSERVED_CLUSTERS,
                OBSERVED_HIT_CLUSTERS, OBSERVED_CONTACT,
                OBSERVED_CLUSTER, OBSERVED_OBJECTS, OBSERVED_NEXT_CLUSTER, OBSERVED_CLUSTER_EPOCH,
                OBSERVED_OBJECT_LIST, OBSERVED_OBJECT_DONE))):
        return output, [MASK, RAY]
    if (INCLUDE in output or any(digest(text) not in PREPARED[entry] for entry, text in prepared.items())
            or any(prepared[RAY].count(anchor) != 1 for anchor in (
                RAY_BRIDGE_END, RESUME, STRUCTURE, CLUSTERS, HIT_CLUSTERS, CLUSTER_EPOCH, CLUSTER, CLUSTER_MODEL,
                OBJECTS, OBJECT_LIST, OBJECT_SHAPE, OBJECT_DONE, NEXT_CLUSTER, ENDPOINT, POINT, CONTACT))):
        raise ValueError('Prepared LiveSupport TU1.5 observed collision ray owner changed')
    first, tail = prepared[MASK].split('\n', 1)
    mask = first + '\n' + OBSERVED_MASK + tail
    ray = prepared[RAY].replace(RAY_BRIDGE_END, RAY_BRIDGE_END + OBSERVED_RAY, 1)
    ray = ray.replace(RESUME, 'L_native_observed_collision_result:\n' + OBSERVED_STRUCTURE + RESUME, 1)
    ray = ray.replace(CLUSTERS, 'L16c7c1:\n' + OBSERVED_CLUSTERS, 1)
    ray = ray.replace(HIT_CLUSTERS, 'L16c7c4:\n' + OBSERVED_HIT_CLUSTERS, 1)
    ray = ray.replace(CLUSTER_EPOCH, 'L16c89f:\n' + OBSERVED_CLUSTER_EPOCH, 1)
    ray = ray.replace(CLUSTER, 'L16c8a5:\n' + OBSERVED_CLUSTER, 1)
    ray = ray.replace(CLUSTER_MODEL, 'L_native_observed_cluster_model: ' + CLUSTER_MODEL, 1)
    ray = ray.replace(OBJECTS, 'L16ca8f:\n' + OBSERVED_OBJECTS, 1)
    ray = ray.replace(OBJECT_LIST, 'L16cb3d:\n' + OBSERVED_OBJECT_LIST, 1)
    ray = ray.replace(OBJECT_SHAPE, 'L_native_observed_object_shape: ' + OBJECT_SHAPE, 1)
    ray = ray.replace(OBJECT_DONE, 'L16cc20:\n' + OBSERVED_OBJECT_DONE, 1)
    ray = ray.replace(NEXT_CLUSTER, 'L16cc3c:\n' + OBSERVED_NEXT_CLUSTER, 1)
    ray = ray.replace(ENDPOINT, 'L16cc5f:\n' + OBSERVED_ENDPOINT, 1)
    ray = ray.replace(POINT, 'L16cc7e:\n' + OBSERVED_POINT, 1)
    ray = ray.replace(CONTACT, 'L_native_observed_collision_contact:\n' + OBSERVED_CONTACT + CONTACT, 1)
    return INCLUDE + output.replace(prepared[MASK], mask, 1).replace(prepared[RAY], ray, 1), [MASK, RAY]


def install_contact_tree(canonical, output):
    original = function(canonical, 'run_' + CONTACT_TREE)
    prepared = function(output, 'run_' + CONTACT_TREE)
    if digest(original) != CONTACT_TREE_CANONICAL:
        raise ValueError('Canonical LiveSupport TU1.5 contact tree selector changed')
    if INCLUDE in output and OBSERVED_CONTACT_TREE in prepared:
        return output, [CONTACT_TREE]
    resume = 's.instruction_literal(0x16bb53u);'
    if digest(prepared) not in CONTACT_TREE_PREPARED or prepared.count(resume) != 1:
        raise ValueError('Prepared LiveSupport TU1.5 contact tree selector changed')
    first, tail = prepared.split('\n', 1)
    body = first + '\n' + OBSERVED_CONTACT_TREE + tail.replace(resume, 'L_native_observed_contact_object: ' + resume, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output.replace(prepared, body, 1), [CONTACT_TREE]
