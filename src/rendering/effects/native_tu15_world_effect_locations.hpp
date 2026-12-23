#pragma once
// The read-only 17DCE0(mode 0) consumer observes only a returned transform.
// It has no write observers, incoming register state, or mutable caller frame.
// Keep the simulation's stateful 17BA50 entry separate.
#include "halo2/native_tu15_indexed_datum_gate_kernel.hpp"
#include "halo2/source_effect_location_admission.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/transform.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis_systems.hpp"

namespace halo2::native_world_effect_locations {
using Word = std::uint32_t;
using View = std::span<const std::byte>;
inline constexpr Word scratch_base = 0x6fff0000u, scratch_bytes = 0x10000u;
inline constexpr SourcePhysicsFactoryFloatingPoint controls{0x27fu,0x1f80u};
static_assert(sizeof(Transform) == 52 && std::is_trivially_copyable_v<Transform>);

inline bool enabled() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_WORLD_EFFECTS", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                 "HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_RESOLVE_EVENT_LOCATION_BASIS",
                 "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_RESOLVE_EVENT_LOCATION_BASIS",
                 "HALO2_REFERENCE_TRANSFORM_PRODUCT", "HALO2_VERIFY_TRANSFORM_PRODUCT",
                 "HALO2_REFERENCE_MATRIX_INPUTS", "HALO2_REFERENCE_INDEXED_DATUM_GATE",
                 "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                 "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_tu15_leaves::reference_mode() || native_tu15_leaves::verify_mode();
    }();
    return !reference && std::endian::native == std::endian::little;
#else
    return false;
#endif
}

struct Counts {
    unsigned long long batches{}, direct{}, empty{}, copies{}, products{}, inputs{}, adjustments{}, verified{};
    ~Counts() {
        if (batches) std::fprintf(stderr, "Native world effect locations: batches=%llu direct=%llu empty=%llu "
             "copies=%llu products=%llu inputs=%llu adjustments=%llu verified=%llu\n",
             batches, direct, empty, copies, products, inputs, adjustments, verified);
    }
};
inline Counts *metrics() {
    static const bool measure = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!measure) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// LocationCallMemory shadows this whole interval with per-call scratch.
// Any pointer into that interval needs the original sequence, including
// writes made for previous locations of the same instance.
struct Source {
    const SourceRuntimeMemory &bank;
    bool valid = true;
    View bytes(std::uint64_t address, Word count) {
        if (!valid || address + count > (1ull << 32) ||
            (address < scratch_base + scratch_bytes && address + count > scratch_base)) {
            valid = false;
            return {};
        }
        auto view = bank.try_read_view(Word(address), count);
        if (!view) valid = false;
        return view.value_or(View{});
    }
    template<class T> T load(std::uint64_t address) {
        T result{};
        if (auto view = bytes(address, sizeof(T)); !view.empty())
            std::memcpy(&result, view.data(), sizeof(T));
        return result;
    }
};

// 3EB10 only consults the selected row after each preceding gate succeeds.
// It sign-extends both the effect datum and the selected 16-bit row.
struct Adjustment {
    Source &source;
    std::int16_t datum;
    Word index{}, header{};
    bool matched{};
    static constexpr auto globals = native_indexed_datum_gate_detail::title_update_15;
    bool valid_datum() const { return datum != -1; }
    bool enabled() { return source.load<std::uint8_t>(globals.enabled) != 0; }
    void save_index_register() {}
    bool has_index() {
        index = source.load<Word>(globals.index);
        return source.valid && index != 0xffffffffu;
    }
    bool has_selection() { return source.load<std::uint16_t>(globals.selection) != 0xffffu; }
    bool has_rows() {
        header = source.load<Word>(globals.header);
        return source.load<std::int32_t>(std::uint64_t(header) + 0xacu) > 0;
    }
    bool matches_row() {
        const Word rows = source.load<Word>(std::uint64_t(header) + 0xb0u);
        return source.load<std::int16_t>(std::uint64_t(rows) + 2ull * index) == datum;
    }
    void accept() { matched = true; }
    bool finish(bool) const { return matched; }
};

// 145560 writes into a private, non-aliasing output. Use the same SSE
// operand order and bit-preserving stores as the live transform owner.
struct Product {
    Transform &output;
    static Word rd(Word, const std::byte *p, unsigned) {
        Word word;
        std::memcpy(&word,p,sizeof word);
        return word;
    }
    static __m128 half(Word, const std::byte *p, __m128 value, unsigned offset) {
        std::memcpy(reinterpret_cast<std::byte *>(&value) + offset,p,8);
        return value;
    }
    void st(Word, Word offset, unsigned size, std::uint64_t bits) {
        std::memcpy(reinterpret_cast<std::byte *>(&output) + offset, &bits, size);
    }
};

enum class Result { copied, composed, unavailable, adjusted };

inline Result resolve(const SourceRuntimeMemory &memory, Word effect, Word location,
                      std::uint16_t node, Transform &out) {
    namespace basis = native_effect_particle_frame_resolve_event_location_basis;
    if (!source_effect_world_location_admitted_tu15(node)) return Result::unavailable;
    Source source{memory};
    const auto local = source.bytes(std::uint64_t(location) + offsetof(basis::EventLocation, basis_start),
                                    sizeof(Transform));
    if (!source.valid || (location < scratch_base + scratch_bytes &&
        std::uint64_t(location) + 8 > scratch_base)) return Result::unavailable;
    const auto handle = node == basis::kInvalidNodeIndex ? basis::kInvalidHandle :
        source.load<Word>(std::uint64_t(effect) + offsetof(basis::EffectDatum, object_handle));
    if (!source.valid) return Result::unavailable;
    if (handle == basis::kInvalidHandle) {
        std::memcpy(&out, local.data(), sizeof(out));
        return Result::copied;
    }
    // 17DDC0 takes the WORLD branch at 17DDCA. 17DD50 indexes the object
    // array with the low handle word and uses a signed 16-bit node offset.
    const auto object_index = handle & 0xffffu;
    const auto table = source.load<Word>(basis::kObjectsTablePtrAddr);
    const auto data = source.load<Word>(std::uint64_t(table) + offsetof(basis::ObjectsTable, data_ptr));
    const auto object = source.load<Word>(std::uint64_t(data) + object_index * sizeof(basis::ObjectEntry)
                                         + offsetof(basis::ObjectEntry, object_ptr));
    const auto offset = source.load<std::int16_t>(std::uint64_t(object) + 0x116u);
    const std::int64_t start = std::int64_t(object) + offset + std::int64_t(node) * 52;
    if (!source.valid || start < 0) return Result::unavailable;
    const auto world = source.bytes(std::uint64_t(start), sizeof(Transform));
    const auto flag = source.load<std::int16_t>(std::uint64_t(effect) + offsetof(basis::EffectDatum, adjust_flag_word));
    Adjustment gate{source,flag};
    const bool adjust = native_indexed_datum_gate_detail::query(gate);
    if (!source.valid) return Result::unavailable;
    if (adjust) return Result::adjusted;

    physics_step_detail::FpScope fp(controls);
    Product product{out};
    __m128 x[8]{};
    native_tu15_leaves::compose_transform(product,x,world.data(),local.data(),0u);
    return Result::composed;
}
} // namespace halo2::native_world_effect_locations
