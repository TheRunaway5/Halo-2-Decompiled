#pragma once

#include "gameplay/objects/native_tu15_frame_machine_property.hpp"
#include "gameplay/objects/native_tu15_map_world_property_query_source_frame.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>

namespace halo2::native_frame_machine_property {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using native_map_world_property_query_detail::Selection;

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_MACHINE_PROPERTY", "HALO2_REFERENCE_OBJECT_TYPE_QUERY",
                "HALO2_REFERENCE_MAP_WORLD_PROPERTY_CALLER", "HALO2_REFERENCE_MAP_WORLD_PROPERTY_QUERY",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_LIVE_DISPATCH",
                "HALO2_LIVE_DISPATCH_STATS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

struct Counts {
    unsigned long long calls{}, absent{}, unsupported{}, published{}, policy{}, inputs{}, writes{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native machine property: calls=%llu absent=%llu unsupported=%llu "
            "published=%llu policy=%llu inputs=%llu writes=%llu stores=%llu\n", calls, absent, unsupported,
            published, policy, inputs, writes, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts total;
    return &total;
}

inline bool overlaps(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

#if defined(__x86_64__) && !defined(_MSC_VER)
// The four arguments are already live in the caller. Look up only the
// selected property. A declined call must still see the unmodified caller
// at 10DE91, even if a late object field or output cannot be borrowed.
struct Inputs {
    const Owner &owner;
    const Bytes frame, cursor, state;
    bool valid = true;

    Bytes view(Word address, Word bytes) {
        if (valid) {
            const auto v = owner.bank.try_read_view(address, bytes);
            if (v && !overlaps(*v, frame) && !overlaps(*v, cursor) && !overlaps(*v, state)) return *v;
        }
        valid = false;
        return {};
    }
    Word word(Word address) {
        const auto v = view(address, 4);
        return v.empty() ? 0u : load<Word>(v);
    }
};

// 1DB800 subtracts the compiled symbol, subtracts 02FFFFFE and
// decrements once. For an unsupported name the last subtraction
// survives in ECX. The caller uses only AL to set its final flags.
struct Property {
    Selection kind = Selection::unsupported;
    Word remaining{}, field{}, constant{};

    void prepare(Inputs &input, Word record, Word name) {
        const Word key = source_object_function_compiled_symbol_tu15(input.owner.bank, 0x1db800u, 0x0a000693u);
        remaining = name - key;
        if (!remaining) {
            kind = Selection::flag;
            field = input.word(record + 4u);
            constant = input.word(0x46a0d0u);
            return;
        }
        remaining -= 0x02fffffeu;
        if (!remaining) kind = Selection::second_byte;
        else {
            --remaining;
            if (remaining) return;
            kind = Selection::first_byte;
        }
        const auto value = input.view(record + (kind == Selection::first_byte ? 0x1au : 0x1bu), 1u);
        if (!value.empty()) field = std::to_integer<unsigned>(value[0]);
        constant = input.word(0x46a0c4u);
    }
    bool present() const { return kind != Selection::unsupported; }
    void publish(State &s, Window &window, Arguments args) const {
        auto &g = s.gp;
        s.xmm[1] = _mm_setzero_ps();
        g[1] = remaining;
        g[2] = args.value;
        if (present()) {
            const auto scalar = _mm_set_ss(std::bit_cast<float>(constant));
            if (kind == Selection::flag) {
                s.xmm[0] = (field & 0x2000u) ? scalar : s.xmm[1];
            } else {
                const auto component = _mm_cvtsi32_ss(s.xmm[0], int(field));
                s.xmm[0] = native_map_world_property_query_detail::ordered_multiply(component, scalar);
            }
            s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
            const Word value = std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0]));
            if (!window.store(args.value, std::as_bytes(std::span(&value, 1)))) std::terminate();
            // The checked child reloads the flag pointer after the scalar
            // store. Neither destination may alias the caller's frame.
            g[2] = args.active;
            g[1] = s.flags.cf || s.flags.zf ? 0u : 1u;
            const auto active = std::byte(g[1]);
            if (!window.store(args.active, std::span(&active, 1))) std::terminate();
        }
        s.set(0, present() ? 1u : 0u, 1, 0);
        s.flags.logic(g[0] & 0xffu, 1);
    }
};

template<class World>
bool query(const World &world, const Owner &owner, const Services &services, State &s, Arguments args) {
    auto *stats = metrics();
    if (stats) ++stats->calls;
    const auto decline = [stats](auto reason) {
        if (stats) ++(stats->*reason);
        return false;
    };
    auto &g = s.gp;
    if (g[1] != target || owner.cursor != 0x10de8du || s.fp.top > 7 || (s.other_flags & 0xcd5u) ||
        !native_motion_transfer::admit(world, owner, services, s, &owner.cursor))
        return decline(&Counts::policy);
    const Word sp = g[4];
    if (sp < 36u || sp - 36u < owner.low || std::uint64_t(sp) + 20u > owner.high || (sp & 3u))
        return decline(&Counts::inputs);
    const auto frame = owner.bank.try_read_view(sp - 36u, 36u);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const auto state = std::as_bytes(std::span(&s, 1));
    if (!frame || overlaps(*frame, cursor) || overlaps(*frame, state)) return decline(&Counts::inputs);
    Inputs input{owner, *frame, cursor, state};
    const Word objects = input.word(0x4ecbd0u);
    const Word headers = input.word(objects + 0x44u);
    const Word body = input.word(headers + (args.object & 0xffffu) * 12u + 8u);
    const Word attachment = input.word(body + 0xb4u);
    if (!input.valid) return decline(&Counts::inputs);
    const bool attached = attachment != 0xffffffffu;
    Word devices = 0;
    Property property;
    if (attached) {
        devices = input.word(0x52be5cu);
        const auto rows = input.word(devices + 0x44u);
        if (!input.valid) return decline(&Counts::inputs);
        property.prepare(input, rows + (attachment & 0xffffu) * 160u, args.name);
        if (property.present()) {
            const auto scalar = input.view(args.value, 4);
            const auto active = input.view(args.active, 1);
            if (!input.valid || overlaps(scalar, active)) return decline(&Counts::inputs);
        }
    }

    const Word stack_bytes = attached ? 36u : 24u;
    const std::array ranges{Range{sp - stack_bytes, stack_bytes}, Range{args.value, 4u}, Range{args.active, 1u}};
    const auto writes = std::span(ranges).first(property.present() ? 3u : 1u);
    for (auto r : writes)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline(&Counts::writes);
    Window window(owner.bank, writes, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return decline(&Counts::writes);

    // Publish the original stack residue. The return words and spill values
    // are never read back to supply C++ arguments or restore registers.
    const auto save = [&](Word offset, Word value) {
        if (!window.store(sp - offset, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    save(4u, args.active);
    save(8u, args.value);
    save(12u, args.name);
    save(16u, args.object);
    save(20u, 0x10de97u);
    save(24u, g[3]);
    if (attached) {
        save(28u, g[6]);
        save(32u, args.active);
        save(36u, 0x11e4dfu);
        g[0] = devices;
        property.publish(s, window, args);
    } else {
        g[0] = attachment;
        g[1] = objects;
        g[2] = headers;
        s.flags.minus(g[0], 0xffffffffu, 4);
        s.set(0, 0u, 1, 0);
    }
    s.fp.status = s.fp.word();
    owner.cursor = 0x11e4e9u;
    if (stats) {
        if (!attached) ++stats->absent;
        else if (property.present()) ++stats->published;
        else ++stats->unsupported;
        stats->stores += window.writes();
    }
    return true;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Arguments args) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        const auto &scope = *static_cast<const Scope *>(p);
        return query(scope.world_, scope.owner_, scope.services_, s, args);
#else
        return false;
#endif
    }};
public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_machine_property
