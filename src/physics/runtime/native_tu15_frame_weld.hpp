#pragma once
#include "physics/runtime/native_tu15_collection_closest.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_contact_predicate_source_owner.hpp"
#include <functional>

namespace halo2::native_frame_weld {
using Word = std::uint32_t;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

// 304350 grants the contact collection access to its own private stack.
// A callback can replace the World or attach an observer between records.
// Check this authority again at the actual 304186 test.
class Scope {
    using Verify = bool (*)(const void *, const Owner &, const Services &) noexcept;
    inline static thread_local const Scope *live_{};
    const Scope *previous_ = live_;
    const Owner owner_;
    const void *context_;
    const Verify verify_;
public:
    Scope(Owner owner, const void *world, Verify verify) :
        owner_(owner), context_(world), verify_(verify) { live_ = this; }
    ~Scope() { live_ = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    static const Owner *check(const Services &current) noexcept {
        const auto *s = live_;
        return s && s->context_ && s->verify_ && s->verify_(s->context_, s->owner_, current)
            ? &s->owner_ : nullptr;
    }
};

struct Counts {
    std::uint64_t calls{}, rejected{}, normal{}, separation{}, stores{}, policy{}, layout{}, guarded{};
    ~Counts() {
        if (calls || policy || layout || guarded)
            std::fprintf(stderr, "Native weld predicate: calls=%llu rejected=%llu normal=%llu separation=%llu "
                         "stores=%llu policy=%llu layout=%llu guarded=%llu\n",
                         (unsigned long long)calls, (unsigned long long)rejected,
                         (unsigned long long)normal, (unsigned long long)separation, (unsigned long long)stores,
                         (unsigned long long)policy, (unsigned long long)layout, (unsigned long long)guarded);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    static thread_local Counts live;
    return &live;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace predicate = native_contact_predicate_detail;
struct Input {
    Word first, second, parameter;
    Word distance_bits{};
};

// Physical alias checks apply to stack writes through a second mapping
// too. Do not inspect field contents while admitting a short-circuit path.
inline bool independent(std::span<const std::byte> a, std::span<const std::byte> b) {
    const std::less<const std::byte *> less;
    return !less(a.data(), b.data() + b.size()) || !less(b.data(), a.data() + a.size());
}

inline auto page(const SourcePhysicsContactMemory &memory, Word at, unsigned size)
    -> std::span<const std::byte> {
    if (const auto *p = memory.direct_page(at, size)) return {p->bytes + (at & 4095u), size};
    return {};
}
inline bool compatible(const Owner &owner, Word top, Input &in) {
    if ((top & 15u) || top < 48u || top - 48u < owner.low || std::uint64_t(top) + 48u > owner.high ||
        std::endian::native != std::endian::little) return false;
    // The smallest complete extent from the ESI save through the parameter.
    // Both ends are written on every path. Exclude guarded aliases and
    // any overlap of the cursor, scratch, result or the three source fields.
    const auto scratch = page(owner.bank, top - 48u, 48u);
    const auto answer = page(owner.bank, top + 19u, 1u);
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    if (scratch.empty() || answer.empty() || !independent(scratch, answer) ||
        !independent(scratch, cursor) || !independent(answer, cursor)) return false;
    const auto input = [&](Word address, unsigned size) {
        const auto bytes = page(owner.bank, address, size);
        return !bytes.empty() && independent(bytes, scratch) && independent(bytes, answer)
            && independent(bytes, cursor);
    };
    if (!input(in.first, 32) || !input(in.second, 32) || !input(in.parameter, 20) ||
        !input(top + 44u, 4)) return false;
    // The image may expose only the authored scalar at 41D018. It is
    // consumed on every path. Snapshot its bits before the first write,
    // only after proving that no stack or cursor write can change them.
    const auto limit = owner.bank.try_read_view(0x41d018u, sizeof(Word));
    if (!limit || limit->size() != sizeof(Word) || !independent(*limit, scratch) ||
        !independent(*limit, answer) || !independent(*limit, cursor)) return false;
    std::memcpy(&in.distance_bits, limit->data(), sizeof(Word));
    return true;
}

// The predicate itself is the same ordered SSE and x87 test used in
// LiveSupport. Keep the authored spills, then reload the actual scratch
// operand before FCOMP. Only the transport words are passed by value.
template<class Port>
struct View {
    Port &port;
    SourceRuntimeNativeWriteWindow &out;
    Input in;
    Word top;
    bool normal{}, separation{};
    auto &g() { return port.gp; }
    auto &x() { return port.s.xmm; }
    auto &fp() { return port.s.fp; }

    template<class T> T get(Word address) const {
        T v;
        std::memcpy(&v, page(port.s.memory, address, sizeof v).data(), sizeof v);
        return v;
    }
    template<class T> void put(Word at, T v) {
        if (!out.store(at, std::as_bytes(std::span(&v, 1)))) std::terminate();
    }
    void load(Word at) { fp().push(physics_step_detail::ext(physics_step_detail::f(get<Word>(at)))); }
    std::uint16_t threshold(Word bits, unsigned mask) {
        fp().comparison(physics_step_detail::ext(physics_step_detail::f(bits)), 1);
        const auto status = fp().word();
        g()[0] = (g()[0] & 0xffff0000u) | status;
        port.flags.logic((status >> 8u) & mask, 1);
        return status;
    }
    std::uint16_t distance_limit() {
        g()[1] = in.second;
        load(in.second + 12u);
        put(top - 48u, g()[6]);
        return threshold(in.distance_bits, 0x05u);
    }
    predicate::Pair normals() {
        normal = true;
        g()[2] = in.first;
        x()[1] = get<__m128>(in.first + 16u);
        x()[2] = get<__m128>(in.second + 16u);
        g()[6] = in.parameter;
        return {x()[1], x()[2]};
    }
    void spill(__m128 v) {
        put(top - 36u, physics_step_detail::u(_mm_cvtss_f32(v)));
        load(top - 36u);
    }
    std::uint16_t normal_threshold(const predicate::Dot &d) {
        x()[0] = d.product; x()[2] = d.y_sum; x()[3] = d.z_sum;
        g()[0] = top - 36u;
        spill(x()[3]);
        return threshold(get<Word>(in.parameter + 16u), 0x05u);
    }
    predicate::Pair positions() {
        separation = true;
        x()[0] = get<__m128>(in.first);
        x()[2] = get<__m128>(in.second);
        return {x()[0], x()[2]};
    }
    __m128 separation_normal() { return x()[1]; }
    std::uint16_t separation_threshold(const predicate::Dot &d) {
        x()[0] = d.product; x()[1] = d.y_sum; x()[2] = d.z_sum;
        g()[1] = top - 36u;
        spill(x()[2]);
        return threshold(get<Word>(in.parameter + 12u), 0x41u);
    }

    bool run() {
        const auto saved_si = g()[6];
        put(top - 4u, in.parameter);
        put(top - 8u, in.second);
        put(top - 12u, in.first);
        g()[1] = get<Word>(top + 44u);
        g()[2] = top + 19u;
        put(top - 16u, g()[2]);
        put(top - 20u, 0x30418bu);
        put(top - 24u, g()[5]);
        port.flags.logic(top - 32u, 4);
        port.flags.minus(top - 32u, 12u, 4);
        g()[0] = in.second;
        const bool result = predicate::reject(*this);
        g()[0] = top + 19u;
        put(g()[0], std::uint8_t(result));
        g()[6] = saved_si;
        return result;
    }
};
#endif

// Scope::run admits only writable ordinary pages with no receipt anchors
// or callbacks. A refusal precedes all five caller writes. No replay is
// allowed after admission.
template<class Port>
std::optional<bool> verdict(Port &port, Word frame_base, Word first, Word second, Word parameter) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if constexpr (requires { port.s.selected_observation_pcs; port.s.live_instruction_cursor(); }) {
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_WELD") != nullptr;
        if (reference || native_contact_predicate_owner_detail::force_reference()) return {};
        auto *stats = counts();
        const auto *owner = Scope::check(port.s.services);
        const auto *collection = native_collection_closest::active(port);
        using predicate::SourceFormat;
        if (!owner || !collection || !collection->world_traversal() || &owner->bank != &port.s.memory ||
            &owner->cursor != port.publication.cursor || owner->cursor != 0x304173u ||
            port.s.fp.count || port.s.fp.top || (port.s.other_flags & 0x400u) ||
            !predicate::source_continuation_allowed<SourceFormat::literal>(port.s)) {
            if (stats) ++stats->policy;
            return {};
        }
        const auto top = port.gp[4];
        Input input{first, second, parameter};
        if (top != frame_base - 12u || port.gp[1] != first || port.gp[2] != parameter ||
            !compatible(*owner, top, input)) {
            if (stats) ++stats->layout;
            return {};
        }
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{{top - 48u, 48u}, {top + 19u, 1u}}};
        bool result = false;
        if (!collection->run(ranges, [&](auto &out) {
            View<Port> view{port, out, input, top};
            result = view.run();
            if (stats) {
                ++stats->calls;
                stats->rejected += result;
                stats->normal += view.normal;
                stats->separation += view.separation;
                stats->stores += out.writes();
            }
        })) {
            if (stats) ++stats->guarded;
            return {};
        }
        ++native_contact_predicate_owner_detail::activity().completed;
        return result;
    }
#endif
    return {};
}
} // namespace halo2::native_frame_weld
