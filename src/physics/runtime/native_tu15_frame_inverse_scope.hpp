#pragma once
#include "physics/runtime/native_tu15_frame_inverse.hpp"
#include "physics/runtime/native_tu15_frame_camera_inputs_kernel.hpp"

// 1DC270, 1E1390 -> 144090. HALO2_REFERENCE_FRAME_INVERSE=1 keeps the
// MapWorldSupport calls. The direct path uses the same 144090 arithmetic
// and final machine state as the first person camera.
namespace halo2::native_frame_inverse {
namespace updates = native_frame_object_updates;
namespace camera = native_frame_camera_inputs;
using Placement = updates::Placement;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_gather::Range;
using native_frame_gather::Window;
using native_frame_gather::Product;
using native_frame_inputs::load;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, components{}, targets{}, nodes{},
                       presented{}, cleared{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame inverses: calls=%llu direct=%llu policy=%llu inputs=%llu "
            "writes=%llu components=%llu targets=%llu nodes=%llu presented=%llu cleared=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, components, targets, nodes, presented, cleared, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts value;
    return &value;
}
inline bool reference() {
    static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_INVERSE") ||
        std::getenv("HALO2_REFERENCE_NODE_CHAIN") || std::getenv("HALO2_VERIFY_NODE_CHAIN") ||
        std::getenv("HALO2_REFERENCE_VEHICLE_TRANSFORMS") || std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES") ||
        std::getenv("HALO2_REFERENCE_FRAME_WORDS") || std::getenv("HALO2_REFERENCE_SCOPED_ACCESS") ||
        std::getenv("HALO2_REFERENCE_EMPTY_FP_TRANSFER") ||
        camera::reference();
    return disabled;
}

enum class Result { completed, inputs, writes };
#if defined(__x86_64__) && !defined(_MSC_VER)
inline Result deliver(const Owner &owner, State &s, const Registers &g, Request a,
                      const std::optional<Placement> &placement, Counts *stats) {
    const Word sp = g[4];
    const bool body = a.site == component, goal = a.site == target;
    const Word offset = body ? 0x40 : goal ? 0x10 : 0x44;
    if ((!body && !goal && a.site != node) || sp < 8 || (sp & 3) || sp - 8 < owner.low ||
        std::uint64_t(sp) + offset + 52 > owner.high || a.output != sp + offset)
        return Result::inputs;
    if (body) {
        // The source at ESP+DC was filled before the BC190 call.
        // Reacquire it now, even if BC190 took the checked path.
        if (std::uint64_t(sp) + 0x110 > owner.high || a.source != sp + 0xdc)
            return Result::inputs;
    } else if (a.source != (goal ? g[1] : g[7])) {
        return Result::inputs;
    }
    if (placement) {
        const auto &p = *placement;
        if (!body || !p.journal || !p.lease || p.entry > owner.high ||
            std::uint64_t(sp) + 0x144 != p.entry || g[7] != p.component)
            return Result::inputs;
    }
    const Range area{sp - 8, 8 + offset + 52};
    const auto memory = owner.bank.try_write_extent(area.address, area.bytes);
    if (!memory) return Result::inputs;
    updates::Fields fields{owner.bank, std::as_bytes(std::span(&owner.cursor, 1)), *memory};
    if (native_frame_gather::overlaps(fields.stack, fields.cursor)) return Result::inputs;
    const auto vector = fields.get(a.source, 52);
    const auto one = fields.get(0x46a0d0, 4);
    if (vector.empty() || one.empty()) return Result::inputs;
    const auto result = fields.stack.subspan(8 + offset, 52);
    std::optional<Window> window;
    if (placement) {
        if (!owner.unwatched(owner.receipts, area.address, area.bytes)) return Result::writes;
        window.emplace(owner.bank, area, owner.serial, std::array{owner.receipts, placement->journal},
                       Window::WithinCall{placement->lease});
    } else {
        const std::array stores{Range{sp - 8, 8}, Range{a.output, 52}};
        for (const auto &r : stores)
            if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return Result::writes;
        window.emplace(owner.bank, stores, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    }
    if (!*window) return Result::writes;
    Product out{*window};
    out.word(sp - 4, a.site + 5);
    s.gp = g;
    const bool zero = camera::inverse(owner, s, {camera::Operation::inverse, a.source, a.output},
                                      vector, result, load<Word>(one), out);
    s.fp.status = s.fp.word();
    if (stats) {
        stats->components += body;
        stats->targets += goal;
        stats->nodes += a.site == node;
        stats->presented += placement.has_value();
        stats->cleared += zero;
        stats->stores += window->writes();
    }
    return Result::completed;
}
#endif

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const std::optional<Placement> placement_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, const Registers &gp, Word *pc, Request a) {
        return static_cast<const Scope *>(p)->invoke(s, gp, pc, a);
    }};
    bool invoke(State &s, const Registers &gp, Word *pc, Request a) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (owner_.cursor != a.site || !native_motion_transfer::admit(world_, owner_, services_, s, pc) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, gp, a, placement_, stats);
        if (stats) {
            if (result == Result::completed) ++stats->direct;
            else if (result == Result::inputs) ++stats->inputs;
            else ++stats->writes;
        }
        return result == Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &services, const World &world, std::optional<Placement> p = {})
        : owner_(owner), services_(services), world_(world), placement_(p) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_inverse
