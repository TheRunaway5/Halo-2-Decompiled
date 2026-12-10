#pragma once

#include "physics/runtime/native_tu15_collision_ray_object_bounds_shift.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_collision_ray_entry {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t structure_bsp = 0x4ecc18u, bsp_descriptor = 0x4ecc10u;
inline constexpr std::uint32_t bsp_index = 0x474c24u, visibility_bits = 0x4f9b50u;
inline constexpr std::uint32_t complete_fraction = 0x46a0d0u, epsilon = 0x45695cu;
inline constexpr unsigned bsp_filter = 0x01800000u, ray_frame_bytes = 0x444u;
inline constexpr unsigned no_hit = 0u, none = 0xffffffffu;

// Resolve the collision tree referred to by a retained hit. The original
// object-model query still owns its scratch-shaped continuation.
template<class State>
bool resolve_contact_tree(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &tree = frame.gp[eax], &instance = frame.gp[ecx], &rows = frame.gp[edx];
    auto &empty = frame.gp[ebx], &stack = frame.gp[esp];
    const auto &hit = frame.gp[edi];
    constexpr unsigned scratch_bytes = 0x14u;
    const auto finish = [&](std::uint32_t restore,std::uint32_t unwind,std::uint32_t ret) {
        frame.pop(restore, ebx);
        frame.at(unwind);
        stack = flags.plus(stack, scratch_bytes, 4);
        frame.finish(ret, 0u);
        return true;
    };

    tree = frame.read(0x16bb40u, hit);
    frame.at(0x16bb42u);
    stack = flags.minus(stack, scratch_bytes, 4);
    frame.push(0x16bb45u, empty);
    frame.at(0x16bb46u);
    empty = flags.logic(0u, 4);
    frame.at(0x16bb48u);
    tree = flags.increment(tree, 4, true);
    frame.at(0x16bb49u);
    if (flags.zf) {
        tree = frame.read(0x16bba4u, bsp_descriptor);
        return finish(0x16bba9u, 0x16bbaau, 0x16bbadu);
    }
    frame.at(0x16bb4bu);
    tree = flags.minus(tree, 2u, 4);
    frame.at(0x16bb4eu);
    if (flags.zf) {
        instance = frame.read(0x16bb79u, hit + 0x3cu);
        tree = frame.read(0x16bb7cu, structure_bsp);
        frame.at(0x16bb81u);
        instance = flags.product(instance, 0x58u);
        rows = frame.read(0x16bb84u, tree + 0x144u);
        instance = std::uint32_t(std::int32_t(short_word(frame.read(0x16bb8au, rows + instance + 0x34u, 2))));
        rows = frame.read(0x16bb8fu, tree + 0x13cu);
        frame.at(0x16bb95u);
        instance = flags.product(instance, 0xc8u);
        frame.at(0x16bb9bu);
        tree = rows + instance + 0x70u;
        return finish(0x16bb9fu, 0x16bba0u, 0x16bba3u);
    }
    frame.at(0x16bb50u);
    tree = flags.increment(tree, 4, true);
    frame.at(0x16bb51u);
    if (flags.zf) return false;
    frame.at(0x16bbaeu);
    tree = empty;
    return finish(0x16bbb0u, 0x16bbb1u, 0x16bbb4u);
}

// Move the six BSP filter bits into the geometry-query mask, publishing the
// original branch PCs and the flags left by the last filter bit.
template<class State>
void map_bsp_flags(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &bsp_mask = frame.gp[eax];
    const auto ray_mask = frame.gp[ecx];
    frame.at(0x16b940u);
    bsp_mask = ray_mask;
    frame.at(0x16b942u);
    bsp_mask = flags.right(bsp_mask, 23u, 4, false);
    frame.at(0x16b945u);
    bsp_mask = flags.logic(bsp_mask & 1u, 4);
    constexpr std::array<std::array<std::uint32_t,5>,5> flag_sites{{
        {0x16b948u,0x16b94eu,0x16b950u,0x16b953u,0x16b955u},
        {0x16b958u,0x16b95eu,0x16b960u,0x16b963u,0x16b965u},
        {0x16b968u,0x16b96eu,0x16b970u,0x16b973u,0x16b975u},
        {0x16b978u,0x16b97eu,0x16b980u,0x16b983u,0x16b985u},
        {0x16b988u,0x16b98eu,0x16b990u,0x16b993u,0x16b994u},
    }};
    for (unsigned i = 0; i < flag_sites.size(); ++i) {
        const auto [test, branch, set, advance, clear] = flag_sites[i];
        const auto bit = 2u << i;
        frame.at(test);
        flags.logic(ray_mask & (1u << (24u + i)), 4);
        frame.at(branch);
        if (flags.zf) {
            frame.at(clear);
            bsp_mask = flags.logic(bsp_mask & ~bit, 4);
            if (i == 4u) frame.finish(0x16b997u, 0u);
        } else {
            frame.at(set);
            bsp_mask = flags.logic(bsp_mask | bit, 4);
            if (i == 4u) frame.finish(advance, 0u);
            else frame.at(advance);
        }
    }
}

template<class State, class MapFlags, class QueryBsp>
void begin(State &state, MapFlags map_flags, QueryBsp query_bsp) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &accumulator = frame.gp[eax], &filter = frame.gp[ecx], &request = frame.gp[edx];
    auto &mask = frame.gp[ebx], &stack = frame.gp[esp], &result = frame.gp[ebp];
    auto &no_object = frame.gp[esi], &index = frame.gp[edi];
    auto &x = state.xmm;

    frame.at(0x16c620u);
    stack = flags.minus(stack, ray_frame_bytes, 4);
    accumulator = frame.read(0x16c626u, structure_bsp);
    frame.push(0x16c62bu, mask);
    mask = frame.read(0x16c62cu, stack + 0x44cu);
    frame.at(0x16c633u);
    flags.logic(mask & bsp_filter, 4);
    frame.push(0x16c639u, result);
    result = frame.read(0x16c63au, stack + 0x464u);
    frame.push(0x16c641u, no_object);
    frame.push(0x16c642u, index);
    frame.store(0x16c643u, stack + 0x13u, 1, no_hit);
    frame.store(0x16c648u, stack + 0x28u, 4, accumulator);
    frame.at(0x16c64cu);
    if (flags.zf) {
        frame.at(0x16c64eu);
        mask = flags.logic(mask | bsp_filter, 4);
        frame.store(0x16c654u, stack + 0x458u, 4, mask);
    }

    x[0] = _mm_set_ss(f(frame.read(0x16c65bu, complete_fraction)));
    state.set(edi, frame.read(0x16c663u, bsp_index, 2), 2);
    frame.at(0x16c66au);
    no_object = flags.logic(none, 4);
    frame.store(0x16c66du, result + 4u, 4, u(_mm_cvtss_f32(x[0])));
    frame.store(0x16c672u, result, 4, no_hit);
    frame.store(0x16c679u, result + 0x14u, 4, no_object);
    frame.store(0x16c67cu, result + 0x18u, 2, no_object & 0xffffu);
    frame.store(0x16c680u, result + 0x1au, 2, index & 0xffffu);
    frame.store(0x16c684u, result + 0x1cu, 4, no_object);
    frame.store(0x16c687u, result + 0x20u, 2, no_object & 0xffffu);
    frame.store(0x16c68bu, result + 0x22u, 2, index & 0xffffu);
    frame.at(0x16c68fu);
    filter = mask;
    frame.store(0x16c691u, result + 0x38u, 4, no_object);
    frame.store(0x16c694u, result + 0x3cu, 4, no_object);
    frame.store(0x16c697u, result + 0x40u, 4, no_object);
    frame.child(0x16c69au, 0x16c69fu, map_flags);

    request = frame.read(0x16c69fu, stack + 0x460u);
    x[0] = _mm_set_ss(f(frame.read(0x16c6a6u, epsilon)));
    frame.push(0x16c6aeu, request);
    frame.at(0x16c6afu);
    filter = accumulator;
    accumulator = frame.read(0x16c6b1u, stack + 0x460u);
    frame.push(0x16c6b8u, accumulator);
    accumulator = frame.read(0x16c6b9u, visibility_bits);
    frame.at(0x16c6beu);
    request = std::uint32_t(std::int32_t(short_word(index)));
    frame.at(0x16c6c1u);
    request = flags.shift(request, 5u, 4);
    frame.at(0x16c6c4u);
    request += accumulator + 1u;
    frame.push(0x16c6c8u, request);
    request = frame.read(0x16c6c9u, bsp_descriptor);
    frame.push(0x16c6cfu, 0x100u);
    frame.at(0x16c6d4u);
    accumulator = stack + 0x48u;
    frame.store(0x16c6d8u, stack + 0x34u, 4, filter);
    frame.child(0x16c6dcu, 0x16c6e1u, query_bsp);
}

template<class State>
bool accepts_structure_contact(State &state) {
    Frame frame{state};
    frame.at(0x16c6e1u);
    frame.flags.logic(state.reg(eax, 1), 1);
    frame.at(0x16c6e3u);
    if (frame.flags.zf) return false;
    frame.at(0x16c6e9u);
    frame.flags.logic(state.reg(ebx, 1) & 1u, 1);
    frame.at(0x16c6ecu);
    return !frame.flags.zf;
}

template<class State>
void publish_structure_contact(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &plane = frame.gp[eax], &surface_material = frame.gp[ecx], &metadata = frame.gp[edx];
    const auto &stack = frame.gp[esp], &result = frame.gp[ebp];
    auto &unassigned = frame.gp[esi];
    auto &x = state.xmm;

    state.set(ecx, frame.read(0x16c6f2u, stack + 0x4eu, 2), 2);
    frame.at(0x16c6f7u);
    flags.minus(surface_material, unassigned, 2);
    frame.store(0x16c6fau, result, 4, 1u);
    frame.at(0x16c701u);
    if (flags.zf) {
        frame.at(0x16c716u);
        plane = 0x48a0b0u;
    } else {
        metadata = frame.read(0x16c703u, stack + 0x28u);
        metadata = frame.read(0x16c707u, metadata + 0x10u);
        frame.at(0x16c70au);
        plane = std::uint32_t(std::int32_t(short_word(surface_material)));
        frame.at(0x16c70du);
        plane *= 5u;
        frame.at(0x16c710u);
        plane = metadata + plane * 4u + 8u;
        frame.at(0x16c714u);
    }
    state.set(eax, frame.read(0x16c71bu, plane, 2), 2);
    x[0] = _mm_set_ss(f(frame.read(0x16c71eu, stack + 0x38u)));
    frame.at(0x16c724u);
    x[3] = _mm_setzero_ps();
    frame.store(0x16c727u, result + 0x24u, 2, plane & 0xffffu);
    plane = frame.read(0x16c72bu, stack + 0x48u);
    frame.at(0x16c72fu);
    flags.logic((plane >> 8u) & 0xffu, 1);
    plane = frame.read(0x16c731u, stack + 0x3cu);
    frame.store(0x16c735u, result + 0x38u, 4, unassigned);
    frame.store(0x16c738u, result + 0x3cu, 4, unassigned);
    frame.store(0x16c73bu, result + 0x40u, 4, unassigned);
    frame.store(0x16c73eu, result + 4u, 4, u(_mm_cvtss_f32(x[0])));

    frame.at(0x16c743u);
    if (flags.sf) {
        constexpr std::array<std::array<std::uint32_t,3>,4> sites{{
            {0x16c745u,0x16c748u,0x16c74cu}, {0x16c751u,0x16c754u,0x16c759u},
            {0x16c75eu,0x16c761u,0x16c766u}, {0x16c76bu,0x16c76eu,0x16c773u},
        }};
        for (unsigned component=0; component<sites.size(); ++component) {
            const auto [zero,load,store] = sites[component];
            frame.at(zero);
            x[0] = x[3];
            x[0] = _mm_sub_ss(x[0], _mm_set_ss(f(frame.read(load, plane + 4u * component))));
            frame.store(store, result + 0x28u + 4u * component, 4, u(_mm_cvtss_f32(x[0])));
        }
        frame.at(0x16c778u);
    } else {
        unassigned = frame.read(0x16c77au, plane);
        frame.at(0x16c77cu);
        metadata = result + 0x28u;
        frame.store(0x16c77fu, metadata, 4, unassigned);
        unassigned = frame.read(0x16c781u, plane + 4u);
        frame.store(0x16c784u, metadata + 4u, 4, unassigned);
        unassigned = frame.read(0x16c787u, plane + 8u);
        frame.store(0x16c78au, metadata + 8u, 4, unassigned);
        plane = frame.read(0x16c78du, plane + 12u);
        frame.store(0x16c790u, metadata + 12u, 4, plane);
    }

    metadata = frame.read(0x16c793u, stack + 0x40u);
    plane = frame.read(0x16c797u, stack + 0x44u);
    frame.store(0x16c79bu, result + 0x4cu, 4, metadata);
    metadata = frame.read(0x16c79eu, stack + 0x48u);
    frame.store(0x16c7a2u, result + 0x50u, 4, plane);
    state.set(eax, frame.read(0x16c7a5u, stack + 0x4cu, 1), 1);
    frame.store(0x16c7a9u, result + 0x54u, 4, metadata);
    state.set(edx, frame.read(0x16c7acu, stack + 0x4du, 1), 1);
    frame.store(0x16c7b0u, result + 0x58u, 1, plane & 0xffu);
    frame.store(0x16c7b3u, result + 0x59u, 1, metadata & 0xffu);
    frame.store(0x16c7b6u, result + 0x5au, 2, surface_material & 0xffffu);
    frame.store(0x16c7bau, stack + 0x13u, 1, 1u);
    frame.at(0x16c7bfu);
}

inline constexpr unsigned bsp_leaf_rows = 0x30u, bsp_leaf_bytes = 8u;
inline constexpr std::uint32_t cluster_query_epoch = 0x4f3ce4u, cluster_query_active = 0x4f3ce1u;
inline constexpr std::uint32_t instance_query_epoch = 0x4f44ecu, instance_query_active = 0x4f44e8u;
inline constexpr std::uint32_t object_query_epoch = 0x4eabccu, object_query_active = 0x4eabc8u;

template<class State>
void increment_instance_epoch(State &state) {
    auto flags = state.flags;
    const auto serial = flags.increment(r(state.memory, instance_query_epoch, 4), 4, false);
    native_two_bone_solve::store_and_commit(state, 0x16c852u, instance_query_epoch, serial,
                                           [&] { state.flags = flags; });
}

enum class ClusterRoute { endpoint, cleanup, traverse };
enum class ClusterQuery { already_visited, no_structure, empty_structure, structure };
enum class ClusterObjects { cleanup, cleanup_clear_vector, next_cluster, list_empty, traverse };

inline constexpr std::uint32_t cluster_visit_epochs = 0x4f3ce8u;
inline constexpr unsigned cluster_block = 0xa0u, cluster_bytes = 0xb0u, collision_model_index = 0x70u;

template<class State>
ClusterQuery select_cluster(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &cluster = frame.gp[eax], &epoch_or_bsp = frame.gp[ecx], &leaf = frame.gp[edx];
    const auto &mask = frame.gp[ebx], &stack = frame.gp[esp];

    leaf = frame.read(0x16c8a5u, stack + 0x20u);
    cluster = frame.read(0x16c8a9u, stack + 0x54u + leaf * 4u);
    frame.at(0x16c8adu);
    flags.minus(cluster, none, 4);
    frame.at(0x16c8b0u);
    if (flags.zf) {
        frame.at(0x16c8c1u);
        cluster = flags.logic(none, 4);
    } else {
        leaf = frame.read(0x16c8b2u, structure_bsp);
        leaf = frame.read(0x16c8b8u, leaf + bsp_leaf_rows);
        cluster = std::uint32_t(std::int32_t(short_word(frame.read(0x16c8bbu, leaf + cluster * bsp_leaf_bytes, 2))));
        frame.at(0x16c8bfu);
    }
    frame.store(0x16c8c4u, stack + 0x14u, 4, cluster);
    frame.at(0x16c8c8u);
    cluster = std::uint32_t(std::int32_t(short_word(cluster)));
    const auto visit_epoch = cluster_visit_epochs + cluster * 4u;
    flags.minus(frame.read(0x16c8cbu, visit_epoch), epoch_or_bsp, 4);
    frame.at(0x16c8d2u);
    if (flags.zf) return ClusterQuery::already_visited;
    frame.store(0x16c8d8u, visit_epoch, 4, epoch_or_bsp);
    cluster = frame.read(0x16c8dfu, stack + 0x14u);
    epoch_or_bsp = frame.read(0x16c8e3u, stack + 0x28u);
    frame.at(0x16c8e7u);
    cluster = flags.product(cluster, cluster_bytes);
    cluster = flags.plus(cluster, frame.read(0x16c8edu, epoch_or_bsp + cluster_block), 4);
    frame.at(0x16c8f3u);
    flags.logic(mask & 2u, 1);
    frame.at(0x16c8f6u);
    if (flags.zf) return ClusterQuery::no_structure;
    const auto model = std::bit_cast<std::int8_t>(std::uint8_t(frame.read(0x16c8fcu, cluster + collision_model_index, 1)));
    cluster = std::uint32_t(std::int32_t(model));
    frame.at(0x16c900u);
    flags.minus(cluster & 0xffu, 0xffu, 1);
    frame.at(0x16c902u);
    return flags.zf ? ClusterQuery::empty_structure : ClusterQuery::structure;
}

enum class ClusterObjectEntry { no_model, rejected_model, published_model, no_structure };

template<class State>
bool enter_cluster_objects(State &state, ClusterObjectEntry entry) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &mask = frame.gp[ebx];
    const auto stack = frame.gp[esp];
    auto &displacement = frame.gp[edi];
    if (entry == ClusterObjectEntry::no_model) {
        displacement = frame.read(0x16ca8fu, stack + 0x460u);
        frame.at(0x16ca96u);
    } else if (entry == ClusterObjectEntry::rejected_model) {
        mask = frame.read(0x16ca98u, stack + 0x458u);
    }
    if (entry == ClusterObjectEntry::no_model || entry == ClusterObjectEntry::rejected_model) {
        state.set(eax, frame.read(0x16ca9fu, stack + 0x13u, 1), 1);
        frame.at(0x16caa3u);
        flags.logic(state.reg(eax, 1), 1);
        frame.at(0x16caa5u);
        if (flags.zf) return true;
    }
    if (entry != ClusterObjectEntry::no_structure) {
        frame.at(0x16caa7u);
        flags.logic(mask & 0x10000000u, 4);
        frame.at(0x16caadu);
        if (!flags.zf) return false;
    }
    displacement = frame.read(0x16cab3u, stack + 0x460u);
    return true;
}

template<class State>
bool continue_after_instance_query(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    const auto stack = frame.gp[esp];
    frame.at(0x16cad6u);
    flags.logic(state.reg(eax, 1), 1);
    frame.at(0x16cad8u);
    if (flags.zf) {
        state.set(eax, frame.read(0x16cae1u, stack + 0x13u, 1), 1);
        frame.at(0x16cae5u);
        flags.logic(state.reg(eax, 1), 1);
        frame.at(0x16cae7u);
    } else {
        frame.store(0x16cadau, stack + 0x13u, 1, 1u);
        frame.at(0x16cadfu);
    }
    if (!flags.zf) {
        frame.at(0x16cae9u);
        flags.logic(frame.gp[ebx] & 0x10000000u, 4);
        frame.at(0x16caefu);
        if (!flags.zf) return false;
    }
    frame.at(0x16caf5u);
    state.xmm[3] = _mm_xor_ps(state.xmm[3], state.xmm[3]);
    return true;
}

// Keep the original query and list-construction children local to the caller.
template<class State, class Instances, class ObjectTypes, class BuildList>
ClusterObjects query_cluster_objects_from_cluster(State &state, Instances &&instances,
                                                  ObjectTypes &&object_types, BuildList &&build_list) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &query = frame.gp[eax], &filter = frame.gp[ecx], &scratch = frame.gp[edx];
    auto &mask = frame.gp[ebx], &stack = frame.gp[esp];
    auto &object = frame.gp[esi], &displacement_or_type = frame.gp[edi];
    const auto &result = frame.gp[ebp];
    frame.at(0x16cabau);
    flags.logic(mask & 4u, 1);
    frame.at(0x16cabdu);
    if (!flags.zf) {
        filter = frame.read(0x16cabfu, stack + 0x24u);
        object = frame.read(0x16cac3u, stack + 0x45cu);
        query = frame.read(0x16cacau, stack + 0x14u);
        frame.push(0x16caceu, result);
        frame.push(0x16cacfu, filter);
        frame.push(0x16cad0u, mask);
        frame.child(0x16cad1u, 0x16cad6u, instances);
        if (!continue_after_instance_query(state)) return ClusterObjects::cleanup_clear_vector;
    }
    frame.at(0x16caf8u);
    flags.logic(mask & 8u, 1);
    frame.at(0x16cafbu);
    if (flags.zf) return ClusterObjects::next_cluster;

    frame.at(0x16cb01u);
    filter = mask;
    frame.store(0x16cb03u, stack + 0x18u, 4, 0u);
    frame.child(0x16cb0bu, 0x16cb10u, object_types);
    frame.at(0x16cb10u);
    scratch = stack + 0x18u;
    frame.at(0x16cb14u);
    displacement_or_type = mask;
    frame.push(0x16cb16u, scratch);
    frame.at(0x16cb17u);
    displacement_or_type = shift_object_query_mask(flags, displacement_or_type);
    frame.at(0x16cb1au);
    mask = stack + 0x20u;
    frame.store(0x16cb1eu, stack + 0x30u, 4, query);
    query = frame.read(0x16cb22u, stack + 0x18u);
    frame.push(0x16cb26u, query);
    frame.at(0x16cb27u);
    displacement_or_type = flags.logic(displacement_or_type & 0x1fffu, 4);
    frame.child(0x16cb2du, 0x16cb32u, build_list);
    frame.at(0x16cb32u);
    object = query;
    frame.at(0x16cb34u);
    flags.minus(object, none, 4);
    frame.at(0x16cb37u);
    return flags.zf ? ClusterObjects::list_empty : ClusterObjects::traverse;
}

template<class State, class Instances, class ObjectTypes, class BuildList>
ClusterObjects query_cluster_objects(State &state, Instances instances, ObjectTypes object_types, BuildList build_list,
                                     ClusterObjectEntry entry = ClusterObjectEntry::no_model) {
    if (!enter_cluster_objects(state, entry)) return ClusterObjects::cleanup;
    return query_cluster_objects_from_cluster(state, instances, object_types, build_list);
}

template<class State>
bool advance_cluster(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &index = frame.gp[eax], &count = frame.gp[ecx];
    const auto &stack = frame.gp[esp];

    index = frame.read(0x16cc3cu, stack + 0x20u);
    count = frame.read(0x16cc40u, stack + 0x50u);
    frame.at(0x16cc44u);
    index = flags.increment(index, 4, false);
    frame.at(0x16cc45u);
    flags.minus(index, count, 4);
    frame.store(0x16cc47u, stack + 0x20u, 4, index);
    frame.at(0x16cc4bu);
    if (flags.sf != flags.of) return true;
    frame.at(0x16cc51u);
    return false;
}

template<class State>
void reload_cluster_epoch(State &state) {
    Frame frame{state};
    frame.gp[ecx] = frame.read(0x16c89fu, cluster_query_epoch);
}

inline constexpr std::uint32_t object_visit_epochs = 0x4eabd0u;
inline constexpr unsigned traversal_contact = 0x10000000u;

enum class ObjectBounds { visited, filtered, missed, test_shape };

template<class State, class Bounds>
ObjectBounds test_object_bounds(State &state, Bounds bounds) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &query = frame.gp[eax], &epoch = frame.gp[ecx], &category = frame.gp[edx];
    auto &displacement = frame.gp[ebx], &stack = frame.gp[esp];
    const auto &object = frame.gp[esi], &categories = frame.gp[edi];

    epoch = frame.read(0x16cb3du, object_query_epoch);
    displacement = frame.read(0x16cb43u, stack + 0x460u);
    frame.at(0x16cb4au);
    query = object;
    frame.at(0x16cb4cu);
    query = flags.logic(query & 0xffffu, 4);
    const auto visit_ticket = object_visit_epochs + query * 4u;
    flags.minus(frame.read(0x16cb51u, visit_ticket), epoch, 4);
    frame.at(0x16cb58u);
    if (flags.zf) return ObjectBounds::visited;

    frame.store(0x16cb5eu, visit_ticket, 4, epoch);
    query = frame.read(0x16cb65u, stack + 0x18u);
    state.set(ecx, frame.read(0x16cb69u, query, 1), 1);
    frame.at(0x16cb6bu);
    category = 1u;
    frame.at(0x16cb70u);
    category = shift_object_category(flags, category, epoch & 0xffu);
    frame.at(0x16cb72u);
    epoch = categories & 0xffffu;
    frame.at(0x16cb75u);
    flags.logic(epoch & category, 4);
    frame.at(0x16cb77u);
    if (flags.zf) return ObjectBounds::filtered;

    epoch = frame.read(0x16cb79u, stack + 0x2cu);
    frame.at(0x16cb7du);
    category = flags.logic(0u, 4);
    state.set(edx, frame.read(0x16cb7fu, query + 2u, 2), 2);
    frame.at(0x16cb83u);
    category = flags.logic(category & epoch, 4);
    frame.at(0x16cb85u);
    flags.logic(category & 0xffffu, 2);
    frame.at(0x16cb88u);
    if (!flags.zf) return ObjectBounds::filtered;

    epoch = frame.read(0x16cb8au, query + 0x10u);
    frame.push(0x16cb8du, epoch);
    epoch = frame.read(0x16cb8eu, stack + 0x460u);
    frame.at(0x16cb95u);
    query = flags.plus(query, 4u, 4);
    frame.at(0x16cb98u);
    category = displacement;
    frame.child(0x16cb9au, 0x16cb9fu, bounds);
    frame.at(0x16cb9fu);
    flags.logic(query & 0xffu, 1);
    frame.at(0x16cba1u);
    if (flags.zf) return ObjectBounds::missed;
    flags.minus(object, frame.read(0x16cba3u, stack + 0x464u), 4);
    frame.at(0x16cbaau);
    if (flags.zf) return ObjectBounds::missed;
    query = frame.read(0x16cbacu, stack + 0x468u);
    frame.at(0x16cbb3u);
    flags.minus(object, query, 4);
    frame.at(0x16cbb5u);
    return flags.zf ? ObjectBounds::missed : ObjectBounds::test_shape;
}

template<class State, class Next>
bool next_ray_object(State &state, Next next) {
    Frame frame{state};
    auto &filter = frame.gp[ecx], &cursor = frame.gp[ebx], &object = frame.gp[esi];
    const auto &stack = frame.gp[esp];
    frame.at(0x16cc07u);
    filter = stack + 0x18u;
    frame.push(0x16cc0bu, filter);
    frame.at(0x16cc0cu);
    cursor = stack + 0x20u;
    frame.child(0x16cc10u, 0x16cc15u, next);
    frame.at(0x16cc15u);
    object = frame.gp[eax];
    frame.at(0x16cc17u);
    frame.flags.minus(object, none, 4);
    frame.at(0x16cc1au);
    return object != none;
}

template<class State>
bool stop_at_contact(Frame<State> &frame, std::uint32_t test, std::uint32_t branch) {
    const auto mask = frame.read(test, frame.gp[esp] + 0x458u);
    frame.flags.logic(mask & traversal_contact, 4);
    frame.at(branch);
    return !frame.flags.zf;
}

template<class State, class Bounds, class Next>
bool visit_ray_objects(State &state, Bounds bounds, Next next) {
    Frame frame{state};
    auto &flags = frame.flags;
    const auto &stack = frame.gp[esp];
    do {
        const auto outcome = test_object_bounds(state, bounds);
        if (outcome == ObjectBounds::test_shape) return true;
        if (outcome == ObjectBounds::visited) continue;
        if (outcome == ObjectBounds::missed) {
            frame.at(0x16cbefu);
            auto &zero = state.xmm[3];
            zero = _mm_xor_ps(zero, zero);
        }
        state.set(eax, frame.read(0x16cbf2u, stack + 0x13u, 1), 1);
        frame.at(0x16cbf6u);
        flags.logic(state.reg(eax, 1), 1);
        frame.at(0x16cbf8u);
        if (!flags.zf && stop_at_contact(frame, 0x16cbfau, 0x16cc05u)) return false;
    } while (next_ray_object(state, next));
    return false;
}

template<class State>
bool finish_object_list(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    const auto &stack = frame.gp[esp];
    state.set(eax, frame.read(0x16cc20u, stack + 0x13u, 1), 1);
    frame.at(0x16cc24u);
    flags.logic(state.reg(eax, 1), 1);
    frame.at(0x16cc26u);
    if (!flags.zf && stop_at_contact(frame, 0x16cc28u, 0x16cc33u)) return false;
    frame.gp[ebx] = frame.read(0x16cc35u, stack + 0x458u);
    return true;
}

template<class State>
ClusterRoute route_clusters(State &state, bool clear_plane_vector = true) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &leaf_or_cluster = frame.gp[eax], &lookup_or_epoch = frame.gp[ecx], &leaf_count = frame.gp[edx];
    auto &mask = frame.gp[ebx], &stack = frame.gp[esp], &result = frame.gp[ebp];
    const auto &index = frame.gp[edi];
    auto &object_epoch = frame.gp[esi];

    if (clear_plane_vector) {
        frame.at(0x16c7c1u);
        state.xmm[3] = _mm_setzero_ps();
    }
    leaf_count = frame.read(0x16c7c4u, stack + 0x50u);
    frame.at(0x16c7c8u);
    flags.logic(leaf_count, 4);
    frame.at(0x16c7cau);
    if (flags.zf || flags.sf != flags.of) return ClusterRoute::endpoint;

    const auto lookup_cluster = [&](std::uint32_t bsp, std::uint32_t rows, std::uint32_t load) {
        lookup_or_epoch = frame.read(bsp, structure_bsp);
        lookup_or_epoch = frame.read(rows, lookup_or_epoch + bsp_leaf_rows);
        const auto cluster = frame.read(load, lookup_or_epoch + leaf_or_cluster * bsp_leaf_bytes, 2);
        leaf_or_cluster = std::uint32_t(std::int32_t(short_word(cluster)));
    };
    leaf_or_cluster = frame.read(0x16c7d0u, stack + 0x54u);
    frame.at(0x16c7d4u);
    flags.minus(leaf_or_cluster, none, 4);
    frame.store(0x16c7d7u, result + 0x14u, 4, leaf_or_cluster);
    frame.at(0x16c7dau);
    if (flags.zf) {
        frame.at(0x16c7ebu);
        leaf_or_cluster = flags.logic(none, 4);
    } else {
        lookup_cluster(0x16c7dcu, 0x16c7e2u, 0x16c7e5u);
        frame.at(0x16c7e9u);
    }
    frame.store(0x16c7eeu, result + 0x18u, 2, leaf_or_cluster & 0xffffu);
    leaf_or_cluster = frame.read(0x16c7f2u, stack + 0x50u + leaf_count * 4u);
    frame.at(0x16c7f6u);
    flags.minus(leaf_or_cluster, none, 4);
    frame.store(0x16c7f9u, result + 0x1au, 2, index & 0xffffu);
    frame.store(0x16c7fdu, result + 0x1cu, 4, leaf_or_cluster);
    frame.at(0x16c800u);
    if (flags.zf) {
        frame.at(0x16c811u);
        leaf_or_cluster = flags.logic(none, 4);
    } else {
        lookup_cluster(0x16c802u, 0x16c808u, 0x16c80bu);
        frame.at(0x16c80fu);
    }
    frame.at(0x16c814u);
    flags.logic(mask & 0xeu, 1);
    frame.store(0x16c817u, result + 0x20u, 2, leaf_or_cluster & 0xffffu);
    frame.store(0x16c81bu, result + 0x22u, 2, index & 0xffffu);
    frame.at(0x16c81fu);
    if (flags.zf) return ClusterRoute::endpoint;

    state.set(eax, frame.read(0x16c825u, stack + 0x13u, 1), 1);
    frame.at(0x16c829u);
    flags.logic(leaf_or_cluster & 0xffu, 1);
    frame.at(0x16c82bu);
    if (!flags.zf) {
        frame.at(0x16c82du);
        flags.logic(mask & 0x10000000u, 4);
        frame.at(0x16c833u);
        if (!flags.zf) return ClusterRoute::endpoint;
    }

    lookup_or_epoch = frame.read(0x16c839u, cluster_query_epoch);
    frame.at(0x16c83fu);
    lookup_or_epoch = flags.increment(lookup_or_epoch, 4, false);
    frame.at(0x16c840u);
    flags.logic(mask & 4u, 1);
    frame.store(0x16c843u, cluster_query_epoch, 4, lookup_or_epoch);
    frame.store(0x16c849u, cluster_query_active, 1, 1u);
    frame.at(0x16c850u);
    if (!flags.zf) {
        frame.at(0x16c852u);
        increment_instance_epoch(state);
        frame.store(0x16c858u, instance_query_active, 1, 1u);
    }
    frame.at(0x16c85fu);
    flags.logic(mask & 8u, 1);
    frame.at(0x16c862u);
    if (!flags.zf) {
        object_epoch = frame.read(0x16c864u, object_query_epoch);
        frame.at(0x16c86au);
        object_epoch = flags.increment(object_epoch, 4, false);
        frame.at(0x16c86bu);
        flags.logic(mask & 0x1fff0u, 4);
        frame.store(0x16c871u, object_query_epoch, 4, object_epoch);
        frame.store(0x16c877u, object_query_active, 1, 1u);
        frame.at(0x16c87eu);
        if (flags.zf) {
            frame.at(0x16c880u);
            mask = flags.logic(mask | 0x1fff0u, 4);
            frame.store(0x16c886u, stack + 0x458u, 4, mask);
        }
    }
    frame.at(0x16c88du);
    flags.logic(leaf_count, 4);
    frame.store(0x16c88fu, stack + 0x20u, 4, 0u);
    frame.at(0x16c897u);
    if (flags.zf || flags.sf != flags.of) return ClusterRoute::cleanup;
    frame.at(0x16c89du);
    return ClusterRoute::traverse;
}

template<class State>
void finish_ray(Frame<State> &frame) {
    auto &stack = frame.gp[esp];
    frame.state.set(eax, frame.read(0x16ce86u, stack + 0x13u, 1), 1);
    frame.pop(0x16ce8au, edi);
    frame.pop(0x16ce8bu, esi);
    frame.pop(0x16ce8cu, ebp);
    frame.pop(0x16ce8du, ebx);
    frame.at(0x16ce8eu);
    stack = frame.flags.plus(stack, ray_frame_bytes, 4);
    frame.finish(0x16ce94u, 24u);
}

// Publish the scaled ray endpoint. The caller owns the no-hit continuation.
template<class ActiveFrame>
bool publish_endpoint_state(ActiveFrame &frame, bool clear_traversal) {
    using native_tu15_leaves::ordered_mul_ss;
    auto &state = frame.state;
    auto &flags = frame.flags;
    auto &displacement = frame.gp[eax], &origin = frame.gp[ecx];
    auto &output = frame.gp[ebx], &stack = frame.gp[esp];
    const auto result = frame.gp[ebp];
    auto &x = state.xmm;

    if (clear_traversal) {
        frame.at(0x16cc5fu);
        flags.logic(output & 8u, 1);
        frame.at(0x16cc62u);
        if (!flags.zf) frame.store(0x16cc64u, object_query_active, 1, 0u);
        frame.at(0x16cc6bu);
        flags.logic(output & 4u, 1);
        frame.at(0x16cc6eu);
        if (!flags.zf) frame.store(0x16cc70u, instance_query_active, 1, 0u);
        frame.store(0x16cc77u, cluster_query_active, 1, 0u);
    }

    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc, address)));
    };
    const auto store_scalar = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        frame.store(pc, address, 4, u(_mm_cvtss_f32(value)));
    };
    x[0] = scalar(0x16cc7eu, result + 4u);
    displacement = frame.read(0x16cc83u, stack + 0x460u);
    x[1] = scalar(0x16cc8au, displacement);
    origin = frame.read(0x16cc8eu, stack + 0x45cu);
    frame.at(0x16cc95u);
    x[1] = ordered_mul_ss(x[1], x[0]);
    x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0x16cc99u, origin));
    frame.at(0x16cc9du);
    output = result + 8u;
    store_scalar(0x16cca0u, output, x[1]);
    frame.at(0x16cca4u);
    x[1] = x[0];
    x[1] = ordered_mul_ss(x[1], scalar(0x16cca7u, displacement + 4u));
    x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0x16ccacu, origin + 4u));
    store_scalar(0x16ccb1u, output + 4u, x[1]);
    x[0] = ordered_mul_ss(x[0], scalar(0x16ccb6u, displacement + 8u));
    state.set(eax, frame.read(0x16ccbbu, stack + 0x13u, 1), 1);
    frame.at(0x16ccbfu);
    flags.logic(displacement & 0xffu, 1);
    x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x16ccc1u, origin + 8u));
    store_scalar(0x16ccc6u, output + 8u, x[0]);
    frame.at(0x16cccbu);
    return flags.zf;
}

template<class State>
bool publish_endpoint(State &state, bool clear_traversal = true) {
    Frame frame{state};
    if (!publish_endpoint_state(frame, clear_traversal)) return false;
    finish_ray(frame);
    return true;
}

// The contact point is valid when its source leaf still contains it. The
// alternative reference identifies instanced collision in its local tree.
// A genuine leaf miss can require the later fraction-adjustment continuation.
template<class ActiveFrame, class InstanceTree, class FindLeaf, class LocatePoint>
bool prepare_clearance_state(ActiveFrame &frame, InstanceTree &instance_tree, FindLeaf &find_leaf, LocatePoint &locate_point) {
    using native_tu15_leaves::ordered_mul_ss;
    auto &state = frame.state;
    auto &flags = frame.flags;
    auto &leaf = frame.gp[eax], &tree = frame.gp[ecx], &candidate = frame.gp[edx];
    const auto &point = frame.gp[ebx], &stack = frame.gp[esp], &result = frame.gp[ebp];
    auto &original_leaf = frame.gp[esi], &requested_leaf = frame.gp[edi];
    auto &x = state.xmm;
    flags.logic(frame.read(0x16ccd1u, stack + 0x458u) & 0x20000000u, 4);
    frame.at(0x16ccdcu);
    if (flags.zf) return false;
    flags.minus(frame.read(0x16cce2u, result), 1u, 4);
    frame.at(0x16cce6u);
    if (flags.zf) {
        frame.store(0x16ccf8u, stack + 0x14u, 4, 0u);
    } else {
        frame.at(0x16cce8u);
        requested_leaf = result;
        frame.child(0x16cceau, 0x16ccefu, instance_tree);
        frame.at(0x16ccefu);
        x[3] = _mm_setzero_ps();
        frame.store(0x16ccf2u, stack + 0x14u, 4, leaf);
        frame.at(0x16ccf6u);
    }
    requested_leaf = frame.read(0x16cd00u, result + 0x1cu);
    frame.at(0x16cd03u);
    flags.minus(requested_leaf, none, 4);
    frame.at(0x16cd06u);
    original_leaf = result + 0x1cu;
    frame.at(0x16cd09u);
    bool offset_point = false;
    if (!flags.zf) {
        tree = frame.read(0x16cd0bu, 0x4ecc0cu);
        frame.at(0x16cd11u);
        candidate = point;
        frame.at(0x16cd13u);
        leaf = flags.logic(0u, 4);
        frame.child(0x16cd15u, 0x16cd1au, find_leaf);
        frame.at(0x16cd1au);
        flags.minus(leaf, requested_leaf, 4);
        frame.at(0x16cd1cu);
        offset_point = !flags.zf;
    }
    if (!offset_point) {
        leaf = frame.read(0x16cd1eu, stack + 0x14u);
        frame.at(0x16cd22u);
        flags.logic(leaf, 4);
        frame.at(0x16cd24u);
        if (flags.zf) return false;
        requested_leaf = frame.read(0x16cd2au, result + 0x4cu);
        frame.at(0x16cd2du);
        flags.minus(requested_leaf, none, 4);
        frame.at(0x16cd30u);
        if (flags.zf) return false;
        tree = frame.read(0x16cd36u, stack + 0x14u);
        frame.at(0x16cd3au);
        candidate = point;
        frame.at(0x16cd3cu);
        leaf = flags.logic(0u, 4);
        frame.child(0x16cd3eu, 0x16cd43u, find_leaf);
        frame.at(0x16cd43u);
        flags.minus(leaf, requested_leaf, 4);
        frame.at(0x16cd45u);
        if (flags.zf) return false;
    }

    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc, address)));
    };
    x[1] = scalar(0x16cd4bu, result + 0x28u);
    x[0] = scalar(0x16cd50u, 0x46a38cu);
    const auto displace = [&](std::uint32_t multiply_pc, std::uint32_t add_pc, std::uint32_t address) {
        frame.at(multiply_pc);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(add_pc, address));
    };
    displace(0x16cd58u, 0x16cd5cu, point);
    frame.store(0x16cd60u, point, 4, u(_mm_cvtss_f32(x[1])));
    x[1] = scalar(0x16cd64u, result + 0x2cu);
    displace(0x16cd69u, 0x16cd6du, point + 4u);
    frame.store(0x16cd72u, point + 4u, 4, u(_mm_cvtss_f32(x[1])));
    x[1] = scalar(0x16cd77u, result + 0x30u);
    displace(0x16cd7cu, 0x16cd80u, point + 8u);
    frame.at(0x16cd85u);
    candidate = point;
    frame.store(0x16cd87u, point + 8u, 4, u(_mm_cvtss_f32(x[1])));
    frame.child(0x16cd8cu, 0x16cd91u, locate_point);
    flags.minus(frame.read(0x16cd91u, original_leaf), none, 4);
    frame.at(0x16cd94u);
    if (flags.zf) return true;
    tree = frame.read(0x16cd96u, stack + 0x14u);
    frame.at(0x16cd9au);
    flags.logic(tree, 4);
    frame.at(0x16cd9cu);
    if (flags.zf) return false;
    frame.at(0x16cda2u);
    candidate = point;
    frame.at(0x16cda4u);
    leaf = flags.logic(0u, 4);
    frame.child(0x16cda6u, 0x16cdabu, find_leaf);
    frame.at(0x16cdabu);
    flags.minus(leaf, none, 4);
    frame.at(0x16cdaeu);
    return flags.zf;
}

template<class State, class InstanceTree, class FindLeaf, class LocatePoint>
bool prepare_clearance(State &state, InstanceTree instance_tree, FindLeaf find_leaf, LocatePoint locate_point) {
    Frame frame{state};
    if (prepare_clearance_state(frame, instance_tree, find_leaf, locate_point)) return true;
    finish_ray(frame);
    return false;
}

} // namespace halo2::native_tu15_observed_collision_ray_entry
