#include "halo2/native_campaign_save_effect_tu15.hpp"

#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_tu15_data_array_iteration.hpp"
#include "halo2/source_effect_location_admission.hpp"

#include <array>
#include <bit>
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <emmintrin.h>
#endif

namespace halo2 {
namespace {
using Word = std::uint32_t;
using Memory = SourcePhysicsContactMemory;
using physics_step_detail::r;

constexpr Word effects = 0x4f720cu;
constexpr Word effect_locations = 0x4f7208u;
constexpr Word players = 0x4f54f4u;
constexpr Word objects = 0x4ecbd0u;
constexpr Word tags = 0x4f0414u;
constexpr Word zero = 0x46a0e8u;
constexpr Word one = 0x46a0d0u;
constexpr Word none = 0xffffffffu;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
class SimdControls {
    NativeTu15PhysicsFrameFp &source_;
    unsigned previous_;
public:
    explicit SimdControls(NativeTu15PhysicsFrameFp &source) : source_(source), previous_(_mm_getcsr()) {
        if ((source.mxcsr & 0x1f80u) != 0x1f80u || (source.mxcsr & 0xffff0000u))
            throw std::invalid_argument("Save effect query requires the masked original SSE environment");
        _mm_setcsr(source.mxcsr);
    }
    ~SimdControls() {
        source_.mxcsr = _mm_getcsr();
        _mm_setcsr(previous_);
    }
};

__m128 scalar(Word bits) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
}

bool ordered_equal(__m128 left, __m128 right) {
    unsigned char equal, ordered;
    asm volatile("ucomiss %3,%2; sete %0; setnp %1" : "=qm"(equal), "=qm"(ordered)
        : "x"(left), "x"(right) : "cc");
    return equal && ordered;
}

bool above_or_equal(__m128 left, __m128 right) {
    unsigned char result;
    asm volatile("comiss %2,%1; setae %0" : "=qm"(result) : "x"(left), "x"(right) : "cc");
    return result != 0;
}

__m128 add(__m128 left, __m128 right) {
    asm volatile("addss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 subtract(__m128 left, __m128 right) {
    asm volatile("subss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

__m128 multiply(__m128 left, __m128 right) {
    asm volatile("mulss %1,%0" : "+x"(left) : "x"(right));
    return left;
}

Word object_body(const Memory &memory, Word datum) {
    const auto rows = r(memory, r(memory, objects) + 0x44u);
    return r(memory, rows + (datum & 0xffffu) * 12u + 8u);
}

Word location_record(const Memory &memory, Word datum) {
    return r(memory, r(memory, effect_locations) + 0x44u) + (datum & 0xffffu) * 60u;
}

Word next_world_location(const Memory &memory, Word &cursor) {
    // 17DCE0 mode 0 skips encoded first-person records without supplying a
    // replacement coordinate. Every candidate owns its own successor link.
    while (cursor != none) {
        const auto location = location_record(memory, cursor);
        cursor = r(memory, location + 4u);
        if (source_effect_world_location_admitted_tu15(std::uint16_t(r(memory, location + 2u, 2u))))
            return location;
    }
    return 0;
}

struct Point {
    __m128 x, y, z;
};

Point effect_point(const Memory &memory, Word effect, Word location, std::uint16_t node) {
    if (node == 0xffffu) {
        const auto x = r(memory, location + 0x30u);
        const auto y = r(memory, location + 0x34u);
        const auto z = r(memory, location + 0x38u);
        return {scalar(x), scalar(y), scalar(z)};
    }

    // The admitted WORLD node takes 17DD50's direct live object matrix copy.
    const auto attachment = object_body(memory, r(memory, effect + 0x48u));
    const auto matrix_start = std::bit_cast<std::int16_t>(std::uint16_t(r(memory, attachment + 0x116u, 2u)));
    const auto matrix_address = attachment + Word(std::int32_t(matrix_start)) + Word(node) * 0x34u;
    std::array<Word, 13> matrix{};
    for (unsigned index = 0; index < matrix.size(); ++index)
        matrix[index] = r(memory, matrix_address + index * 4u);
    const auto scale = scalar(matrix[0]);
    const auto unit = scalar(r(memory, one));
    const auto local_x = scalar(r(memory, location + 0x30u));
    const auto local_y = scalar(r(memory, location + 0x34u));
    const auto local_z = scalar(r(memory, location + 0x38u));
    const bool scaled = !ordered_equal(scale, unit);
    const auto x = scaled ? multiply(scale, local_x) : local_x;
    const auto y = scaled ? multiply(scale, local_y) : local_y;
    const auto z = scaled ? multiply(scale, local_z) : local_z;

    // X/Y accumulate from Y+X, while the Z path accumulates from Z+Y.
    const auto world_x = add(add(add(multiply(scalar(matrix[4]), y), multiply(scalar(matrix[1]), x)),
        multiply(scalar(matrix[7]), z)), scalar(matrix[10]));
    const auto world_y = add(add(add(multiply(scalar(matrix[5]), y), multiply(scalar(matrix[2]), x)),
        multiply(scalar(matrix[8]), z)), scalar(matrix[11]));
    const auto world_z = add(add(add(multiply(scalar(matrix[9]), z), multiply(scalar(matrix[6]), y)),
        multiply(scalar(matrix[3]), x)), scalar(matrix[12]));
    return {world_x, world_y, world_z};
}

bool touches_unit(const Memory &memory, Word effect, Word definition, Word body) {
    auto cursor = r(memory, effect + 0x7cu);
    while (cursor != none) {
        auto location = location_record(memory, cursor);
        cursor = r(memory, location + 4u);
        auto node = std::uint16_t(r(memory, location + 2u, 2u));
        if (!source_effect_world_location_admitted_tu15(node)) {
            location = next_world_location(memory, cursor);
            if (!location)
                break;
            node = std::uint16_t(r(memory, location + 2u, 2u));
        }
        const auto point = effect_point(memory, effect, location, node);
        const auto z = subtract(point.z, scalar(r(memory, body + 0x38u)));
        const auto y = subtract(point.y, scalar(r(memory, body + 0x34u)));
        const auto x = subtract(point.x, scalar(r(memory, body + 0x30u)));
        const auto unit_radius = scalar(r(memory, body + 0x3cu));
        const auto radius = add(unit_radius, scalar(r(memory, definition + 8u)));
        const auto distance = add(add(multiply(z, z), multiply(y, y)), multiply(x, x));
        if (above_or_equal(multiply(radius, radius), distance))
            return true;
    }
    return false;
}

bool touches_player(const Memory &memory, Word effect, Word definition) {
    Word slot = none;
    while (true) {
        const auto pool = r(memory, players);
        slot = native_tu15_data_array_next(memory, pool, std::bit_cast<std::int32_t>(slot + 1u));
        if (slot == none)
            return false;
        const auto stride = r(memory, pool + 0x24u);
        const auto row = r(memory, pool + 0x44u) + slot * stride;
        if (!row)
            return false;
        const auto unit = r(memory, row + 0x2cu);
        if (unit != none && touches_unit(memory, effect, definition, object_body(memory, unit)))
            return true;
    }
}
#endif
} // namespace

bool native_campaign_save_effect_veto_tu15(const SourcePhysicsContactMemory &memory, NativeTu15PhysicsFrameFp &fp) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    SimdControls controls(fp);
    auto pool = r(memory, effects);
    Word slot = none;
    while ((slot = native_tu15_data_array_next(memory, pool, std::bit_cast<std::int32_t>(slot + 1u))) != none) {
        const auto stride = r(memory, pool + 0x24u);
        const auto salted_row = r(memory, pool + 0x44u) + slot * stride;
        const auto datum = (r(memory, salted_row, 2u) << 16u) | slot;
        if (datum == none)
            return false;
        const auto rows = r(memory, pool + 0x44u);
        const auto tag_rows = r(memory, tags);
        slot = datum & 0xffffu;
        const auto record = rows + slot * 0x190u;
        const auto flags = r(memory, record + 2u, 1u);
        const auto tag = r(memory, record + 4u) & 0xffffu;
        const auto definition = r(memory, tag_rows + tag * 16u + 8u);
        if (!(flags & 4u)) {
            const auto radius = scalar(r(memory, definition + 8u));
            // UCOMISS plus the source LAHF parity condition distinguishes
            // ordered zero from unordered. A later COMISS owns final veto.
            if (!ordered_equal(radius, scalar(r(memory, zero))) && touches_player(memory, record, definition))
                return true;
        }
        pool = r(memory, effects);
    }
    return false;
#else
    throw std::runtime_error("Save effect query requires native x86 SSE");
#endif
}
} // namespace halo2
