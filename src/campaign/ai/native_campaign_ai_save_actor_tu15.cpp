#include "halo2/native_campaign_ai_save_actor_tu15.hpp"

#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_campaign_ai_perception_policy_tu15.hpp"
#include "halo2/native_campaign_ai_perception_refs_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"

namespace halo2 {
namespace {
using Word = std::uint32_t;
using Memory = SourcePhysicsContactMemory;
using physics_step_detail::r;

constexpr Word properties = 0x50eef0u;
constexpr Word groups = 0x50eef4u;
constexpr Word actors = 0x5020c8u;
constexpr Word objects = 0x4ecbd0u;
constexpr Word tags = 0x4f0414u;
constexpr Word clock = 0x51df54u;
constexpr Word none = 0xffffffffu;

Word object_body(const Memory &memory, Word rows, Word datum) {
    return r(memory, rows + (datum & 0xffffu) * 12u + 8u);
}

Word actor_row(const Memory &memory, Word datum) {
    return r(memory, r(memory, actors) + 0x44u) + (datum & 0xffffu) * 0x888u;
}

std::int16_t signed_half(Word value) {
    return std::bit_cast<std::int16_t>(std::uint16_t(value));
}

std::int32_t signed_word(Word value) {
    return std::bit_cast<std::int32_t>(value);
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using detail::NativeTu15ArithmeticEnvironment;

__m128 scalar(Word bits) {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(signed_word(bits)));
}

Word scalar_bits(__m128 value) {
    return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

bool above(Word first, Word second, NativeTu15PhysicsFrameFp &fp) {
    NativeTu15ArithmeticEnvironment environment(fp);
    unsigned char result;
    asm volatile("comiss %2,%1; seta %0" : "=qm"(result) : "x"(scalar(first)), "x"(scalar(second)) : "cc");
    return result != 0;
}

Word add(Word first, Word second, NativeTu15PhysicsFrameFp &fp) {
    NativeTu15ArithmeticEnvironment environment(fp);
    auto sum = scalar(first);
    asm volatile("addss %1,%0" : "+x"(sum) : "x"(scalar(second)));
    return scalar_bits(sum);
}

std::int32_t ticks(const Memory &memory, NativeTu15PhysicsFrameFp &fp,
    std::optional<Word> retained_seconds = std::nullopt) {
    const auto frequency = signed_half(r(memory, r(memory, clock) + 2u, 2));
    const auto seconds = retained_seconds ? *retained_seconds : r(memory, 0x46a0e4u);
    NativeTu15ArithmeticEnvironment environment(fp);
    auto value = _mm_cvtsi32_ss(_mm_setzero_ps(), frequency);
    asm volatile("mulss %1,%0" : "+x"(value) : "x"(scalar(seconds)));
    const auto single = scalar_bits(value);
    std::int32_t rounded;
    asm volatile("flds %1; fistpl %0" : "=m"(rounded) : "m"(single) : "memory", "st");
    return rounded;
}

Word distance(const Memory &memory, Word actor, const std::array<Word, 3> &point,
    NativeTu15PhysicsFrameFp &fp, unsigned occupied_x87) {
    if (occupied_x87 > 3)
        throw std::runtime_error("Campaign save actor distance requires five free original x87 slots");
    const auto x = r(memory, actor + 0x238u);
    const auto y = r(memory, actor + 0x23cu);
    const auto z = r(memory, actor + 0x240u);
    NativeTu15ArithmeticEnvironment environment(fp);
    Word rounded;
    // The source accumulates Z²+Y² before adding X². Keep its operand order,
    // extended arithmetic, square root, and single-precision result spill.
    asm volatile("flds %1; fsubs %4; flds %2; fsubs %5; flds %3; fsubs %6; "
        "fld %%st(0); fmul %%st(1),%%st; fld %%st(2); fmul %%st(3),%%st; faddp; "
        "fld %%st(3); fmul %%st(4),%%st; faddp; fsqrt; fstp %%st(3); "
        "fstp %%st(0); fstp %%st(0); fstps %0"
        : "=m"(rounded) : "m"(point[0]), "m"(point[1]), "m"(point[2]), "m"(x), "m"(y), "m"(z)
        : "memory", "st", "st(1)", "st(2)", "st(3)", "st(4)");
    return rounded;
}

Word next_property(const Memory &memory, Word start) {
    if (signed_word(start) < 0)
        return none;
    const auto pool = r(memory, properties);
    const auto limit = r(memory, pool + 0x38u);
    if (signed_word(start) >= signed_word(limit))
        return none;
    const auto bitmap = r(memory, pool + 0x48u);
    for (auto index = start; signed_word(index) < signed_word(limit); ++index) {
        if (r(memory, bitmap + (index >> 5u) * 4u) & (1u << (index & 31u)))
            return index;
    }
    return none;
}

Word weapon_range(const Memory &memory, Word actor, Word default_range, Word extension,
    NativeTu15PhysicsFrameFp &fp) {
    // These existing APIs implement the original 1EA1D0 weapon-slot lookup
    // and 1ED530 inherited character weapon block, despite their public names.
    const auto weapon = native_campaign_ai_actor_vehicle_tu15(memory, actor);
    if (weapon == none)
        return default_range;
    const auto rows = r(memory, r(memory, objects) + 0x44u);
    const auto definition = r(memory, object_body(memory, rows, weapon));
    const auto block = native_campaign_ai_character_vehicle_perception_tu15(memory, actor, definition);
    if (!block || !(r(memory, block, 1) & 4u))
        return default_range;
    const auto expanded = add(r(memory, block + 0xcu), extension, fp);
    return above(default_range, expanded, fp) ? default_range : expanded;
}
#endif
} // namespace

std::optional<std::uint32_t> native_campaign_ai_save_safety_actor_tu15(
    const SourcePhysicsContactMemory &memory, NativeTu15PhysicsFrameFp &fp, unsigned occupied_x87) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto now = r(memory, r(memory, clock) + 8u);
    const auto default_range = r(memory, 0x46a108u);
    const auto tracked_range = r(memory, 0x46a124u);
    const auto extended_window = r(memory, 0x46a100u);

    Word index = none;
    while ((index = next_property(memory, index + 1u)) != none) {
        const auto property_pool = r(memory, properties);
        const auto stride = r(memory, property_pool + 0x24u);
        const auto property_rows = r(memory, property_pool + 0x44u);
        const auto group_rows = r(memory, r(memory, groups) + 0x44u);
        const auto perception = property_rows + index * stride;
        const auto datum = (r(memory, perception, 2) << 16u) | index;
        const auto group = group_rows + (r(memory, perception + 8u) & 0xffffu) * 0xc4u;
        if (!r(memory, group + 0x25u, 1) || !r(memory, group + 0x23u, 1))
            continue;
        const auto group_object = r(memory, group + 8u);
        const auto object_rows = r(memory, r(memory, objects) + 0x44u);
        if (r(memory, object_body(memory, object_rows, group_object) + 0x13cu) == none)
            continue;
        const auto actor = r(memory, perception + 4u);
        const auto result = actor == none ? std::optional<Word>{} : std::optional<Word>{actor};
        const auto record = actor_row(memory, actor);
        const bool active = r(memory, record + 9u, 1) != 0;
        bool exceeds_unit_range = false;
        if (!r(memory, record + 7u, 1)) {
            const auto unit = object_body(memory, object_rows, r(memory, record + 0x18u));
            const auto definition = r(memory, unit);
            const auto tag_rows = r(memory, tags);
            const auto tag = r(memory, tag_rows + (definition & 0xffffu) * 16u + 8u);
            if (r(memory, tag + 0xbcu) & (1u << 19u)) {
                const auto measured = r(memory, perception + 0x28u);
                exceeds_unit_range = above(measured, r(memory, 0x46a120u), fp);
            }
        }
        if (!active || exceeds_unit_range)
            continue;

        const auto tracking = native_campaign_ai_perception_tracking_tu15(memory, perception);
        const auto point = native_campaign_object_world_point_value_tu15(memory, r(memory, perception + 0x20u), fp);
        const auto separation = distance(memory, record, point, fp, occupied_x87);
        if (tracking) {
            const auto kind = signed_half(r(memory, perception + 0x24u, 2));
            if ((kind < 1 || kind > 2) && r(memory, tracking + 0x10u) != none) {
                const auto window = ticks(memory, fp);
                const auto elapsed = signed_word(now - r(memory, tracking + 0x10u));
                if (elapsed < window && above(tracked_range, separation, fp))
                    return result;
            }
        }
        if (above(r(memory, 0x46a120u), separation, fp))
            return result;
        if (r(memory, record + 0x338u) != datum)
            continue;

        const auto range = weapon_range(memory, actor, default_range, extended_window, fp);
        const auto kind = signed_half(r(memory, perception + 0x24u, 2));
        if (kind >= 1 && kind <= 2 && above(range, separation, fp))
            return result;
        if (kind >= 3) {
            const auto recent = native_campaign_ai_perception_tracking_tu15(memory, perception);
            if (recent && above(tracked_range, separation, fp)) {
                const auto window = ticks(memory, fp, extended_window);
                const auto elapsed = signed_word(now - r(memory, recent + 0x10u));
                if (elapsed < window)
                    return result;
            }
        }
    }
    return std::nullopt;
#else
    throw std::runtime_error("Campaign save actor filter requires native x86 floating point");
#endif
}

std::optional<std::uint32_t> native_campaign_ai_publish_save_actor_veto_tu15(
    SourcePhysicsContactMemory &memory, std::optional<std::uint32_t> actor,
    const SourcePhysicsContactRecordObserver &observe) {
    if (!actor)
        return std::nullopt;
    const auto unit = r(memory, actor_row(memory, *actor) + 0x18u);
    physics_step_detail::w(memory, observe, 0x22cbd0u, 0x47c914u, 4, unit);
    return unit;
}
} // namespace halo2
