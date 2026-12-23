#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "physics/runtime/native_tu15_frame_pair_cache.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_collection_kernel.hpp"
#include "physics/runtime/native_tu15_world_leaves_systems.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_record_view.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_frame_swept_support.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/native_tu15_geometry_leaf_kernel.hpp"
#include "halo2/native_tu15_zero_shape_support_kernel.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_pair_cache {
using Owner = native_frame_tick::Owner;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::Inputs;
using native_frame_inputs::load;

#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
// A borrowed shape word can be unused, or consulted separately for each
// virtual slot that passes the previous test. Count only the actual loads.
struct ShapeWord {
    const SourceRuntimeMemory &bank;
    Word address;
    Bytes bytes;
    ShapeWord(const Inputs &in, Word at) : bank(in.bank), address(at), bytes(in.view(at, sizeof(Word))) {}
    bool empty() const { return bytes.empty(); }
};
template<class T> requires std::is_same_v<T, Word>
inline Word load(const ShapeWord &field) {
    const auto value = native_frame_inputs::load<Word>(field.bytes);
    execution_accounting::RequiredCall::copied(field.bank, field.address, sizeof(Word));
    return value;
}
#endif

struct Counts {
    std::uint64_t pairs{}, vertices{}, stores{}, policy{}, bounds{}, shapes{}, writes{};
    ~Counts() {
        if (pairs || policy || bounds || shapes || writes)
            std::fprintf(stderr, "Native pair cache: pairs=%llu vertices=%llu stores=%llu "
                         "policy=%llu bounds=%llu shapes=%llu writes=%llu\n",
                         (unsigned long long)pairs, (unsigned long long)vertices, (unsigned long long)stores,
                         (unsigned long long)policy, (unsigned long long)bounds,
                         (unsigned long long)shapes, (unsigned long long)writes);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace geometry = native_geometry_leaf_detail;
using Vector = geometry::Vector;

// Both 2E4690 and 2E47B0 operate on this same relative transform. Keep
// their TU1.5 operand order, W lanes and inverse-rotation intermediates.
struct Transform {
    Bytes columns;
    Vector source;
    Vector result{};
    geometry::Direction inverse{};
    Vector basis_column(unsigned column) const { return load<Vector>(columns, column * 16); }
    Vector source_column(unsigned) const { return source; }
    void destination_column(unsigned, Vector value, NativeTu15GeometryPublication) { result = value; }
    void computed(const geometry::Direction &value) { inverse = value; }
};

struct Output {
    Window &window;
    void store(Word address, Bytes bytes) {
        if (!window.store(address, bytes)) std::terminate();
    }
    template<class T> void field(Word address, T value) {
        store(address, std::as_bytes(std::span(&value, 1)));
    }
    template<class... Args> void words(Word address, Args... values) {
        const std::array data{values...};
        if (!window.store_words(address, data)) std::terminate();
    }
    void vector(Word address, Vector value) {
        const auto bytes = std::as_bytes(std::span(value));
        store(address, bytes.first<8>());
        store(address + 8, bytes.last<8>());
    }
};

inline __m128 subtract(__m128 left, __m128 right) {
    asm volatile("subps %1,%0" : "+x"(left) : "x"(right) : "memory");
    return left;
}
inline __m128 add_low(__m128 left, __m128 right) {
    asm volatile("addss %1,%0" : "+x"(left) : "x"(right) : "memory");
    return left;
}

// 1F6610 uses strict COMISS. A tie or unordered result keeps the earlier
// vertex. Dot products still update the original spill, but neither the
// next comparison nor the selected feature needs a guest stack reload.
struct Selected { Vector point; Word index; };
inline Selected support(State &s, Output &out, Word spill, Bytes vertices, __m128 direction, Word initial) {
    auto best = geometry::lanes({initial, 0, 0, 0});
    auto selected = vertices.data();
    __m128 xy{}, dot{};
    for (std::size_t offset = 0; offset < vertices.size(); offset += 16) {
        const auto product = geometry::multiply(geometry::lanes(load<Vector>(vertices, offset)), direction);
        xy = add_low(_mm_shuffle_ps(product, product, 0x55), product);
        dot = add_low(_mm_shuffle_ps(product, product, 0xaa), xy);
        const Word low = geometry::words(dot)[0];
        out.field(spill, low);
        const auto candidate = geometry::lanes({low, 0, 0, 0});
        unsigned char greater;
        asm volatile("comiss %2,%1; seta %0" : "=qm"(greater) : "x"(candidate), "x"(best) : "cc", "memory");
        if (greater) {
            selected = vertices.data() + offset;
            best = candidate;
        }
    }
    const auto point = load<Vector>({selected, 16});
    s.xmm[0] = geometry::lanes(point);
    s.xmm[1] = best;
    s.xmm[2] = direction;
    s.xmm[3] = xy;
    s.xmm[4] = dot;
    return {point, Word((selected - vertices.data()) / 16)};
}

// After admission there are no callbacks, policy changes or fallible
// transfers. Publish caller and child residues in contiguous groups with
// the exact serial of their constituent writes. These words are outputs
// only. All geometric inputs and intermediate results are native values.
using Sweep = native_frame_swept_support::Shape;
inline void initialize(State &s, Output out, Query q, Bytes matrix, Bytes vertices, Word initial, Vector mask,
                       const Sweep *sweep) {
    const Word bp = q.top - 20, local = q.top - 0xa0;
    const bool reverse = sweep && sweep->self == q.first;
    out.words(bp, q.saved_bp, 0x2f8964u, q.first, q.second, q.transform());
    out.words(local, q.saved_di, q.saved_si, q.second);
    constexpr auto origin = native_tu15_zero_shape_support_point();
    Vector first_center = origin, center;
    if (reverse) {
        out.words(local - 8, 0x30907du, local + 0x60);
        first_center = sweep->center(out, local + 0x60);
        out.words(local - 12, bp, 0x30908cu, local + 0x50);
        center = origin;
        out.vector(local + 0x50, center);
    } else {
        out.words(local - 12, bp, 0x30907du, local + 0x60);
        out.vector(local + 0x60, origin);
        out.words(local - 8, 0x30908cu, local + 0x50);
        if (sweep) center = sweep->center(out, local + 0x50);
        else {
            center = load<Vector>(vertices);
            out.vector(local + 0x50, center);
        }
    }
    out.words(local - 16, bp, 0x30909eu, q.transform(), local + 0x50);
    Transform relative{matrix, center};
    geometry::transformed_position(relative);
    const auto position = geometry::lanes(relative.result);
    out.vector(local + 0x40, relative.result);

    const auto first_axis = subtract(position, geometry::lanes(first_center));
    out.vector(local + 0x10, geometry::words(first_axis));
    Vector first_point = origin;
    if (reverse) {
        out.words(local - 32, q.first, q.cache(), q.second, q.first, bp, 0x3090c1u, local + 0x10, local + 0x30);
        first_point = sweep->support(s, out, {local, local + 0x10, local + 0x30, first_axis}, local + 0x10).point;
    } else {
        out.words(local - 16, bp, 0x3090c1u, local + 0x10, local + 0x30);
        out.vector(local + 0x30, origin);
    }
    out.words(local - 16, bp, 0x3090edu, q.transform(), local + 0x10);
    out.field(q.cache(), std::uint16_t(first_point[3]));
    relative.source = geometry::words(subtract(position, geometry::lanes(first_point)));
    out.vector(local + 0x10, relative.source);
    geometry::transposed_direction(relative);
    s.xmm[5] = relative.inverse.y_term;
    s.xmm[6] = relative.inverse.z_broadcast;
    s.xmm[7] = relative.inverse.z_high;
    out.vector(local + 0x20, relative.result);
    const auto direction = _mm_xor_ps(geometry::lanes(relative.result), geometry::lanes(mask));
    out.vector(local + 0x20, geometry::words(direction));
    Vector point;
    if (reverse) {
        out.words(local - 16, bp, 0x309112u, local + 0x20, local + 0x70);
        point = origin;
        out.vector(local + 0x70, point);
        s.xmm[0] = geometry::lanes(point);
        s.xmm[1] = direction;
        s.xmm[2] = relative.inverse.z_term;
        s.xmm[3] = relative.inverse.x_broadcast;
        s.xmm[4] = relative.inverse.z_low;
    } else {
        out.words(local - 32, q.first, q.cache(), q.second, q.second, bp, 0x309112u, local + 0x20, local + 0x70);
        if (sweep) {
            s.xmm[4] = relative.inverse.z_low;
            point = sweep->support(s, out, {local, local + 0x20, local + 0x70, direction}, local + 0x20).point;
        } else {
            point = support(s, out, local - 20, vertices, direction, initial).point;
            // 1F6681 retires one aligned access, unlike the other vector stores.
            out.field(local + 0x70, point);
        }
    }
    out.field(q.cache() + 2, std::uint16_t(point[3]));
    out.field(q.cache() + 4, std::uint16_t(0xffff));
    out.field(q.cache() + 6, std::uint16_t(0xffff));
    out.field(q.cache() + 8, std::uint8_t(1));
    out.field(q.cache() + 9, std::uint8_t(1));
    out.field(local - 4, 0x309137u);
    out.field(q.cache() + 10, std::uint8_t(reverse ? 0xff : 1));
    out.field(local - 4, 0x309141u);
    out.field(q.cache() + 11, std::uint8_t(reverse ? 1 : 0xff));
    s.fp.status = s.fp.word();
}
#endif

struct TransformCounts {
    std::uint64_t relative{}, collections{}, normals{}, types{}, contacts{}, scaled{}, stores{}, policy{}, inputs{}, writes{};
    ~TransformCounts() {
        if (relative || collections || normals || types || contacts || policy || inputs || writes)
            std::fprintf(stderr, "Native pair transforms: relative=%llu collections=%llu normals=%llu "
                         "types=%llu contacts=%llu scaled=%llu stores=%llu policy=%llu inputs=%llu writes=%llu\n",
                         (unsigned long long)relative, (unsigned long long)collections, (unsigned long long)normals,
                         (unsigned long long)types, (unsigned long long)contacts, (unsigned long long)scaled,
                         (unsigned long long)stores,
                         (unsigned long long)policy, (unsigned long long)inputs, (unsigned long long)writes);
    }
};
inline TransformCounts *transform_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local TransformCounts counts;
    return &counts;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace rigid = native_world_leaves::havok_rotation;
struct RelativeInputs {
    rigid::Rotation rotation;
    __m128 translation;
    native_world_leaves::HavokTransform second;
};
struct NormalInputs {
    rigid::Rotation rotation;
    __m128 normal;
};

inline bool disjoint(Bytes a, Bytes b) {
    const auto x = reinterpret_cast<std::uintptr_t>(a.data()), y = reinterpret_cast<std::uintptr_t>(b.data());
    return x < y ? y - x >= a.size() : x - y >= b.size();
}

// Nothing in the relative transform may be supplied by a push, a store
// to first_shape or an earlier output column, even through a second map.
// Finish reading native inputs before claiming the output window.
template<class Q, class Matrices>
bool read_transforms(const Owner &owner, const Q &q, Matrices &values) {
    constexpr bool relative = std::is_same_v<Q, Relative>;
    constexpr Word depth = relative ? 32u : 16u;
    const auto extent = [&]() -> Word {
        if constexpr (relative) return q.collection() ? 0x90u : 0x60u;
        else return 0xb0u;
    }();
    if ((q.top & 15u) || q.top < depth || q.top - depth < owner.low ||
        std::uint64_t(q.top) + extent > owner.high) return false;
    const auto frame = owner.bank.try_read_view(q.top - depth, depth + extent);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (!frame || !disjoint(*frame, cursor)) return false;
    const Inputs input{owner.bank, *frame};
    const auto copy = [&](Word from, auto &to) {
        if ((from & 15u) || std::uint64_t(from) + sizeof(to) > 0x100000000ull) return false;
        const auto bytes = input.view(from, sizeof(to));
        if (bytes.empty() || !disjoint(bytes, cursor)) return false;
        std::memcpy(&to, bytes.data(), sizeof(to));
        return true;
    };
    if constexpr (relative) {
        native_world_leaves::HavokTransform first;
        if (!copy(q.first, first) || !copy(q.second, values.second)) return false;
        values.rotation = std::bit_cast<rigid::Rotation>(first.column);
        values.translation = native_world_leaves::vector(first.translation);
    } else {
        if (!copy(q.rotation, values.rotation)) return false;
        values.normal = load<__m128>(*frame, depth + 0x60u);
    }
    return true;
}

// Use the same SSE product order and W lanes as 2E4550. The fourth
// column is stored twice. The second store subtracts the rotated origin.
inline void relative_transform(State &s, Output out, Relative q, const RelativeInputs &data) {
    namespace math = native_world_leaves;
    const auto destination = q.destination();
    out.field(q.top - 4, q.second);
    if (!q.collection()) out.field(q.top + 0x10, q.first_shape);
    out.field(q.top - 8, q.first);
    out.field(q.top - 12, q.collection() ? 0x2f4a00u : 0x2f892eu);
    out.field(q.top - 16, q.saved_bp);
    out.field(q.top - 28, q.saved_si);
    out.field(q.top - 32, q.saved_di);
    for (Word i = 0; i != 3; ++i) {
        const auto row = rigid::rotate_inverse(data.rotation, math::vector(data.second.column[i]));
        out.vector(destination + i * 16, math::lanes(row.value));
    }
    const auto moved = rigid::rotate_inverse(data.rotation, math::vector(data.second.translation)).value;
    out.vector(destination + 0x30, math::lanes(moved));
    const auto origin = rigid::rotate_inverse(data.rotation, data.translation);
    const auto delta = math::sse::subtract(moved, origin.value);
    out.vector(destination + 0x30, math::lanes(delta));
    s.xmm[0] = origin.value;
    s.xmm[1] = delta;
    s.xmm[2] = origin.z_terms;
    s.xmm[3] = math::splat(origin.input, 0);
    s.xmm[4] = _mm_shuffle_ps(origin.last_column, origin.last_column, 0x44);
    s.xmm[5] = origin.y_terms;
    s.xmm[6] = math::splat(origin.input, 2);
    s.xmm[7] = _mm_shuffle_ps(origin.last_column, origin.last_column, 0xee);
}

struct ContactInputs {
    __m128 mask, normal, candidate;
};

inline bool read_contact(const Owner &owner, Contact q, ContactInputs &data, Features &features) {
    // One contiguous view proves the complete stack layout. In particular,
    // the output at +60 cannot alias a later candidate or a saved register.
    constexpr Word depth = 0x30, extent = 0x230;
    if ((q.top & 15u) || q.top < depth || q.top - depth < owner.low ||
        std::uint64_t(q.top) + extent > owner.high) return false;
    const auto frame = owner.bank.try_read_view(q.top - depth, depth + extent);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (!frame || !disjoint(*frame, cursor)) return false;
    const auto mask = Inputs{owner.bank, *frame}.view(0x461960u, 16);
    if (mask.empty() || !disjoint(mask, cursor)) return false;
    data.mask = load<__m128>(mask);
    data.normal = load<__m128>(*frame, depth + 0xe0);
    features.distance = load<Word>(*frame, depth + 0xec);
    features.first = load<Word>(*frame, depth + 0xf0);
    features.second = features.first == 1 ? 0u : load<Word>(*frame, depth + 0xf4);
    const Word slot = features.first == 1 ? 0x110u : features.from_second() ? 0x190u : 0x220u;
    data.candidate = load<__m128>(*frame, depth + slot);
    return true;
}

inline void contact_points(State &s, Output out, Contact q, const ContactInputs &data, Features features) {
    // 2F899C..2F89BA, including the 30D350 callee. No child observes
    // the arguments. Retain even the unused cache pointer on the stack.
    const Word top = q.top;
    out.field(top - 4, top + 0x60u);
    out.field(top - 8, top + 0xe0u);
    out.field(top - 12, top + 0x14u);
    out.field(top - 16, 0x2f89bau);
    out.field(top - 20, q.saved_bp);
    out.field(top - 48, q.saved_si);
    out.field(top + 0x80, features.distance);
    const auto normal = _mm_xor_ps(data.normal, data.mask);
    out.vector(top + 0x60, native_world_leaves::lanes(normal));
    s.xmm[1] = normal;
    auto point = data.candidate;
    if (features.from_second()) {
        out.field(top - 36, features.distance);
        const auto scale = _mm_castsi128_ps(_mm_set1_epi32(std::bit_cast<std::int32_t>(features.distance)));
        s.xmm[2] = native_tu15_leaves::ordered_mul_ps(scale, normal);
        point = native_tu15_leaves::ordered_add_ps(point, s.xmm[2]);
    }
    s.xmm[0] = point;
    const Word weight = features.first == 1 ? 0x3f800000u : features.from_second() ? 0u : 0x3f000000u;
    out.field(top + 0x84, weight);
    out.vector(top + 0x70, native_world_leaves::lanes(point));
}

inline void rotate_normal(State &s, Output out, Normal q, const NormalInputs &data) {
    out.field(q.top - 4, q.top + 0x60u);
    out.field(q.top - 8, q.rotation);
    out.field(q.top - 12, 0x2f89d2u);
    out.field(q.top - 16, q.saved_bp);
    const auto result = rigid::rotate(data.rotation, data.normal);
    out.vector(q.top + 0xa0, native_world_leaves::lanes(result.value));
    s.xmm[0] = result.value;
    s.xmm[1] = result.x_splat;
    s.xmm[2] = result.z_term;
    s.xmm[3] = result.y_term;
}
#endif

struct AgentCounts {
    std::uint64_t completed{}, faults{}, policy{}, layout{};
    ~AgentCounts() {
        const auto n = completed + faults;
        if (n || policy || layout)
            std::fprintf(stderr, "Native agent pairs: calls=%llu faults=%llu inputs=%llu stores=%llu policy=%llu layout=%llu\n",
                (unsigned long long)completed, (unsigned long long)faults, (unsigned long long)(2 * n),
                (unsigned long long)(9 * n), (unsigned long long)policy, (unsigned long long)layout);
    }
};
inline AgentCounts *agent_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local AgentCounts total;
    return &total;
}

struct SphereCounts {
    std::uint64_t calls{}, stores{}, policy{}, inputs{}, target{}, refused{};
    ~SphereCounts() {
        if (calls || policy || inputs || target || refused)
            std::fprintf(stderr, "Native frame sphere bounds: calls=%llu stores=%llu policy=%llu "
                "inputs=%llu target=%llu refused=%llu\n", (unsigned long long)calls,
                (unsigned long long)stores, (unsigned long long)policy, (unsigned long long)inputs,
                (unsigned long long)target, (unsigned long long)refused);
    }
};
inline SphereCounts *sphere_counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local SphereCounts totals;
    return &totals;
}

class Scope {
    Owner owner_;
    const Services &live_;
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    const void *context_;
    Validate validate_;
    native_frame_collection::Entry collection_;
    AgentEntry agent_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this, [](const void *context, State &s, Word *cursor, Query q, Reply &result) {
        return static_cast<const Scope *>(context)->submit(s, cursor, q, result);
    }, [](const void *context, State &s, Word *cursor, Relative q) {
        return static_cast<const Scope *>(context)->transform(s, cursor, q);
    }, [](const void *context, State &s, Word *cursor, Normal q) {
        return static_cast<const Scope *>(context)->transform(s, cursor, q);
    }, [](const void *context, State &s, Word *cursor, Word top, Word resume) {
        return static_cast<const Scope *>(context)->shape_type(s, cursor, top, resume);
    }, [](const void *context, State &s, Word *cursor, Contact q, Features &features) {
        return static_cast<const Scope *>(context)->contact(s, cursor, q, features);
    }, [](const void *ctx, State &s, Word *cursor, const native_frame_collection::Registers &gp,
          const native_frame_collection::Flags &flags, native_frame_collection::Method method) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &scope = *static_cast<const Scope *>(ctx);
        return native_frame_collection::submit(scope.collection_, scope.owner_, s, gp, flags, method,
                                                scope.admitted(s, cursor));
#else
        return false;
#endif
    }, [](const void *ctx, State &s, Word *cursor, const native_frame_collection::Registers &gp,
          const native_frame_collection::Flags &flags, const Agent &a) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &scope = *static_cast<const Scope *>(ctx);
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_AGENT_PAIR") ||
            std::getenv("HALO2_REFERENCE_COLLISION_PAIR_2F88D0") || std::getenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0") ||
            std::getenv("HALO2_REFERENCE_CHILD_AGENTS") || std::getenv("HALO2_VERIFY_CHILD_AGENTS");
        if (reference || !scope.agent_) return false;
        auto *stats = agent_counts();
        if (!scope.admitted(s, cursor) || s.fp.top || (s.other_flags & 0x400u)) {
            if (stats) ++stats->policy;
            return false;
        }
        try {
            if (!scope.agent_(s, scope.owner_, gp, flags, a)) {
                if (stats) ++stats->layout;
                return false;
            }
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) ++stats->completed;
        return true;
#else
        return false;
#endif
    }, [](const void *ctx, State &s, Word *cursor, Sphere q) {
        return static_cast<const Scope *>(ctx)->sphere(s, cursor, q);
    }, [](const void *ctx, State &s, Word *cursor, const native_frame_collection::Registers &gp,
          const Agent &a, Record &record) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (reference_record()) return false;
        const auto &scope = *static_cast<const Scope *>(ctx);
        auto *stats = record_counts();
        if (!scope.admitted(s, cursor) || s.fp.top || (s.other_flags & 0x400u)) {
            if (stats) ++stats->policy;
            return false;
        }
        return prepare_record(scope.owner_, gp, s.fs_base, a, record, stats);
#else
        return false;
#endif
    }};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    bool admitted(State &s, Word *cursor) const {
        const auto *pc = s.live_instruction_cursor();
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        if (&s.memory != &owner_.bank || &s.services != &live_ || !live_.required_owner ||
            !context_ || !validate_ || !validate_(context_, owner_, live_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_) ||
            !pc || !State::has_literal_service_sites(*pc) || pc->position != &owner_.cursor ||
            cursor != pc->position || (pc->first_trace && *pc->first_trace) ||
            (pc->second_trace && *pc->second_trace) || !owner_.receipts || !owner_.unwatched ||
            s.observe || s.active_mmx || s.fp.count || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            (control & 0x3f) != 0x3f || (_mm_getcsr() & 0xffff1f80u) != 0x1f80u)
            return false;
        return true;
    }
#endif
    static bool reference_transforms() {
        static const bool ref = std::getenv("HALO2_REFERENCE_FRAME_PAIR_TRANSFORMS") ||
                                std::getenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0");
        return ref;
    }

    bool sphere(State &s, Word *cursor, Sphere q) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_SPHERE_BOUNDS") ||
            std::getenv("HALO2_REFERENCE_SPHERE_BOUNDS_2E8D90") ||
            std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS") ||
            std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL") || std::getenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0");
        if (reference) return false;
        auto *counts = sphere_counts();
        const auto refuse = [&](std::uint64_t SphereCounts::*reason) {
            if (counts) ++(counts->*reason);
            return false;
        };
        if (!admitted(s, cursor) || s.fp.top || (s.other_flags & 0x400u) || (s.fp.status & 0x8080u))
            return refuse(&SphereCounts::policy);
        if ((q.top & 15u) || q.top < 48 || q.top - 48 < owner_.low ||
            std::uint64_t(q.top) + 0x90u > owner_.high) return refuse(&SphereCounts::inputs);
        Word margin, radius, target;
        __m128 center;
        {
            // One contiguous frame proves that the spill, saved words and
            // first AABB store cannot change the second center read at 2E8DBD.
            const auto frame = owner_.bank.try_read_view(q.top - 36, 36 + 0x90);
            const auto pc = std::as_bytes(std::span(cursor, 1));
            if (!frame || !disjoint(*frame, pc)) return refuse(&SphereCounts::inputs);
            const Inputs input{owner_.bank, *frame};
            const auto read = [&](Word address, Word offset, Word &v) {
                if (std::uint64_t(address) + offset + 4 > 0x100000000ull) return false;
                const auto field = input.view(address + offset, 4);
                if (field.empty() || !disjoint(field, pc)) return false;
                v = load<Word>(field);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
                execution_accounting::RequiredCall::copied(input.bank, address + offset, sizeof(Word));
#endif
                return true;
            };
            if (!read(q.query, 8, margin) || !read(q.table, 0x18, target)) return refuse(&SphereCounts::inputs);
            if (target != 0x2e8d90u) return refuse(&SphereCounts::target);
            if (!read(q.shape, 12, radius)) return refuse(&SphereCounts::inputs);
            center = load<__m128>(*frame, 36 + 0x80);
        }
        const std::array ranges{Range{q.top - 36, 4}, Range{q.top - 20, 20}, Range{q.output(), 32}};
        for (const auto &range : ranges)
            if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&SphereCounts::policy);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) return refuse(&SphereCounts::refused);
        // No observable store can interrupt this window. Preserve all five
        // frame words, the rounded FSTP temporary and both split MOVAPS.
        Output out{window};
        out.words(q.top - 20, q.saved_bp, 0x2f4a18u, q.matrix(), margin, q.output());
        using namespace physics_step_detail;
        s.fp.push(ext(f(margin)));
        s.fp.st(0) = add(s.fp.st(0), ext(f(radius)));
        const Word rounded = native_tu15_x87::single_spill(s.fp.st(0), s.fp.status);
        out.field(q.top - 36, rounded);
        s.fp.pop();
        s.xmm[0] = _mm_set1_ps(f(rounded));
        out.vector(q.output(), geometry::words(subtract(center, s.xmm[0])));
        s.xmm[1] = native_tu15_leaves::ordered_add_ps(center, s.xmm[0]);
        out.vector(q.output() + 16, geometry::words(s.xmm[1]));
        s.fp.status = s.fp.word();
        if (counts) {
            ++counts->calls;
            counts->stores += window.writes();
        }
        return true;
#else
        return false;
#endif
    }

    bool shape_type(State &s, Word *cursor, Word top, Word resume) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool reference_types = std::getenv("HALO2_REFERENCE_OBJECT_QUERIES") != nullptr;
        if (reference_types || reference_transforms()) return false;
        auto *counts = transform_metrics();
        if (!admitted(s, cursor) || top < 4 || top - 4 < owner_.low || top > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - 4, 4)) {
            if (counts) ++counts->policy;
            return false;
        }
        const auto stack = owner_.bank.try_write_extent(top - 4, 4);
        if (!stack || !disjoint(*stack, std::as_bytes(std::span(cursor, 1)))) {
            if (counts) ++counts->inputs;
            return false;
        }
        Window window(owner_.bank, Range{top - 4, 4}, owner_.serial,
                      std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) {
            if (counts) ++counts->writes;
            return false;
        }
        Output{window}.field(top - 4, resume);
        if (counts) {
            ++counts->types;
            counts->stores += window.writes();
        }
        return true;
#else
        return false;
#endif
    }

    bool contact(State &s, Word *cursor, Contact q, Features &features) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool reference = std::getenv("HALO2_REFERENCE_GSK_CLOSEST_POINTS") != nullptr;
        if (reference || reference_transforms()) return false;
        auto *counts = transform_metrics();
        const auto refuse = [&](std::uint64_t TransformCounts::*reason) {
            if (counts) ++(counts->*reason);
            return false;
        };
        if (!admitted(s, cursor)) return refuse(&TransformCounts::policy);
        ContactInputs data;
        if (!read_contact(owner_, q, data, features)) return refuse(&TransformCounts::inputs);
        const std::array ranges{Range{q.top - 48, features.from_second() ? 16u : 4u},
                                Range{q.top - 20, 20}, Range{q.top + 0x60, 40}};
        for (const auto &range : ranges)
            if (!owner_.unwatched(owner_.receipts, range.address, range.bytes))
                return refuse(&TransformCounts::policy);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) return refuse(&TransformCounts::writes);
        contact_points(s, {window}, q, data, features);
        if (counts) {
            ++counts->contacts;
            counts->scaled += features.from_second();
            counts->stores += window.writes();
        }
        return true;
#else
        return false;
#endif
    }

    template<class Q> bool transform(State &s, Word *cursor, Q q) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (reference_transforms()) return false;
        auto *counts = transform_metrics();
        const auto refuse = [&](std::uint64_t TransformCounts::*reason) {
            if (counts) ++(counts->*reason);
            return false;
        };
        if (!admitted(s, cursor)) return refuse(&TransformCounts::policy);
        constexpr bool relative = std::is_same_v<Q, Relative>;
        std::conditional_t<relative, RelativeInputs, NormalInputs> data;
        if (!read_transforms(owner_, q, data)) return refuse(&TransformCounts::inputs);
        const auto ranges = [&] {
            if constexpr (relative) {
                if (q.collection())
                    return std::array{Range{q.top - 32, 8}, Range{q.top - 16, 16}, Range{q.destination(), 64}};
                return std::array{Range{q.top - 32, 32}, Range{q.top + 0x10, 4}, Range{q.destination(), 64}};
            } else
                return std::array{Range{q.top - 16, 16}, Range{q.top + 0xa0, 16}};
        }();
        for (const auto &range : ranges)
            if (!owner_.unwatched(owner_.receipts, range.address, range.bytes))
                return refuse(&TransformCounts::policy);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) return refuse(&TransformCounts::writes);
        if constexpr (relative) relative_transform(s, {window}, q, data);
        else rotate_normal(s, {window}, q, data);
        if (counts) {
            if constexpr (relative) ++(q.collection() ? counts->collections : counts->relative);
            else ++counts->normals;
            counts->stores += window.writes();
        }
        return true;
#else
        return false;
#endif
    }
    bool submit(State &s, Word *cursor, Query q, Reply &result) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *counts = metrics();
        const auto refuse = [&](std::uint64_t Counts::*reason) {
            if (counts) ++(counts->*reason);
            return false;
        };
        if (!admitted(s, cursor)) return refuse(&Counts::policy);

        // A single ordinary extent proves the pair's relative transform,
        // seed and deepest support spill cannot overlap via a second map.
        constexpr Word depth = 0xc0;
        if ((q.top & 15) || q.top < depth || q.top - depth < owner_.low ||
            std::uint64_t(q.top) + 0x60 > owner_.high) return refuse(&Counts::bounds);
        const auto frame = owner_.bank.try_read_view(q.top - depth, depth + 0x60);
        if (!frame) return refuse(&Counts::bounds);
        const Inputs input{owner_.bank, *frame};
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        const ShapeWord first{input, q.first};
#else
        const auto first = input.view(q.first, 4);
#endif
        const auto second = input.view(q.second, 24);
        if (first.empty() || second.empty() || (q.second & 15)) return refuse(&Counts::shapes);
        const auto slots = [&](Word vtable, Word support, Word center, Word encoding) {
            if (vtable > ~0u - 0x3f) return false;
            // The selected image maps individual slots. 309060 never
            // reads the virtual-34 feature owner between these fields.
            const auto matches = [&](Word offset, Word target) {
                const auto method = input.view(vtable + offset, 4);
                return !method.empty() && load<Word>(method) == target;
            };
            return matches(0x30, support) && matches(0x38, center) && matches(0x3c, encoding);
        };
        const Word a = load<Word>(first), b = load<Word>(second), count = load<Word>(second, 0x14);
        const bool sphere = slots(a, 0x2e8d20, 0x2e8d70, 0xad740);
        if (!sphere || !slots(b, 0x1f6610, 0x2e7e10, 0x1cb030)) {
            // The swept child has a deeper scratch frame. Recheck all
            // inputs against this exact extent before borrowing any data.
            constexpr Word deep = 0xf0;
            if ((!sphere && !slots(b, 0x2e8d20, 0x2e8d70, 0xad740)) || q.top < deep ||
                q.top - deep < owner_.low || s.fp.top || !native_raw_x87_detail::supported(s))
                return refuse(&Counts::shapes);
            const auto scratch = owner_.bank.try_read_view(q.top - deep, deep + 0x60);
            if (!scratch) return refuse(&Counts::bounds);
            const Inputs extended{owner_.bank, *scratch};
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            const ShapeWord ball{extended, sphere ? q.first : q.second};
#else
            const auto ball = extended.view(sphere ? q.first : q.second, 4);
#endif
            Sweep sweep;
            if (ball.empty() || !native_frame_swept_support::slot(extended, load<Word>(ball), 0x30, 0x2e8d20) ||
                !native_frame_swept_support::slot(extended, load<Word>(ball), 0x38, 0x2e8d70) ||
                !native_frame_swept_support::slot(extended, load<Word>(ball), 0x3c, 0xad740) ||
                !sweep.prepare(extended, sphere ? q.second : q.first, true))
                return refuse(&Counts::shapes);
            const auto mask = extended.view(0x461960, 16);
            if (mask.empty()) return refuse(&Counts::bounds);
            const auto matrix = load<std::array<std::byte, 64>>(*scratch, deep + 0x20);
            const std::array ranges{Range{q.top - deep, deep}, Range{q.cache(), 12}};
            for (auto range : ranges)
                if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Counts::policy);
            Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
            if (!window) return refuse(&Counts::writes);
            native_raw_x87_detail::Scope fp{s};
            initialize(s, {window}, q, matrix, {}, 0, load<Vector>(mask), &sweep);
            result = {a, sphere ? ~0u : 1u};
            if (counts) {
                ++counts->pairs;
                counts->vertices += sweep.groups.size() / 12;
                counts->stores += window.writes();
            }
            return true;
        }
        if (!count || std::uint64_t(q.second) + 32 + std::uint64_t(count) * 16 > (std::uint64_t{1} << 32))
            return refuse(&Counts::shapes);
        const auto vertices = input.view(q.second + 32, count * 16);
        const auto initial = input.view(0x44aac8, 4);
        const auto mask = input.view(0x461960, 16);
        if (vertices.empty() || initial.empty() || mask.empty()) return refuse(&Counts::bounds);
        // The write window leaves the proven matrix and vertex storage
        // untouched. Use a value and a stable concrete view after stores.
        const auto matrix = load<std::array<std::byte, 64>>(*frame, depth + 0x20);
        const auto points = owner_.bank.view(q.second + 32, vertices.size());
        const std::array ranges{Range{q.top - depth, depth}, Range{q.cache(), 12}};
        for (auto range : ranges)
            if (!owner_.unwatched(owner_.receipts, range.address, range.bytes)) return refuse(&Counts::policy);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!window) return refuse(&Counts::writes);
        initialize(s, {window}, q, matrix, points, load<Word>(initial), load<Vector>(mask), nullptr);
        result = {a, ~0u};
        if (counts) {
            ++counts->pairs;
            counts->vertices += count;
            counts->stores += window.writes();
        }
        return true;
#else
        return false;
#endif
    }

public:
    Scope(Owner owner, const Services &services, const void *context, Validate validate,
          native_frame_collection::Entry collection = nullptr, AgentEntry agent = nullptr) :
        owner_(owner), live_(services), context_(context), validate_(validate), collection_(collection), agent_(agent) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_PAIR_CACHE", "HALO2_REFERENCE_COLLISION_CACHE_309060",
                    "HALO2_VERIFY_COLLISION_CACHE_309060", "HALO2_REFERENCE_WORLD_POSITION_TRANSFORM_2E4690",
                    "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES",
                    "HALO2_REFERENCE_OBJECT_QUERIES", "HALO2_REFERENCE_POLYGON_SUPPORT",
                    "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                    "HALO2_REFERENCE_ZERO_SHAPE_SUPPORT", "HALO2_REFERENCE_SPHERE_CENTER_2E8D70"})
                if (std::getenv(name)) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_pair_cache
