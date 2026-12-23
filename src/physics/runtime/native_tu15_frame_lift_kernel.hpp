#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "physics/runtime/native_tu15_frame_lift.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdio>

namespace halo2::native_frame_lift {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsContactRuntimeServices;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using Bytes = std::span<const std::byte>;
namespace fp = physics_world_runtime_detail;

struct Counts {
    std::uint64_t idle{}, fades{}, declined{};
    ~Counts() {
        if (idle || fades || declined) std::fprintf(stderr, "Native lift state: idle=%llu fades=%llu declined=%llu\n",
            (unsigned long long)idle, (unsigned long long)fades, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts total;
    return &total;
}

struct Arguments { Word continuation, component, speed; };
struct Component {
    Word reserved, flags;
    std::byte prefix[0x12];
    std::uint8_t strength, intensity;
    std::byte tail[0x78];
    Word list;
};
static_assert(offsetof(Component, strength) == 0x1a && offsetof(Component, list) == 0x94 &&
              sizeof(Component) == 0x98 && sizeof(Arguments) == 12);
struct Input {
    Arguments args;
    Word flags;
    std::uint8_t strength, intensity;
    std::int16_t rate;
    Word threshold, scale;
    bool active() const { return (flags & 0x104000u) != 0; }
};

inline bool overlap(Bytes x, Bytes y) {
    const auto a = reinterpret_cast<std::uintptr_t>(x.data()), b = reinterpret_cast<std::uintptr_t>(y.data());
    return a < b ? b - a < x.size() : a - b < y.size();
}
inline bool overlap(Range x, Range y) {
    return x.address < std::uint64_t(y.address) + y.bytes && y.address < std::uint64_t(x.address) + x.bytes;
}

class Scope {
    Owner owner;
    const Services &services;
    const Provider *prior = Provider::current;
    Provider provider{this, [](const void *p, State &s, const Services &source, Word &pc, Spill spill) {
        return static_cast<const Scope *>(p)->run(s, source, pc, spill);
    }};

    // Only the no-force path has a closed set of inputs. The list can be
    // released and its allocator can re-enter the world on the other path.
    // Do not issue a store or any FP operation until admission is complete.
    bool gather(Word top, Range locals, Input &in) const {
        const auto view = [&](std::uint64_t at, Word count) -> Bytes {
            if (at + count > (std::uint64_t{1} << 32)) return {};
            const auto bytes = owner.bank.try_read_view(Word(at), count);
            return bytes && bytes->size() == count ? *bytes : Bytes{};
        };
        const auto args = view(top, sizeof(Arguments));
        if (args.empty()) return false;
        std::memcpy(&in.args, args.data(), sizeof(Arguments));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(owner.bank, top, sizeof(Arguments));
#endif
        const auto object = in.args.component;
        const auto component = view(object, sizeof(Component));
        if (component.empty()) return false;
        const auto field = [&](Word offset) {
            Word x;
            std::memcpy(&x, component.data() + offset, sizeof(x));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(owner.bank, object + offset, sizeof(x));
#endif
            return x;
        };
        in.flags = field(offsetof(Component, flags));
        if (!in.active()) return true;
        if (field(offsetof(Component, list))) return false;
        const auto stack = view(locals.address, Word(locals.bytes));
        if (stack.empty() || overlap(stack, args) || overlap(component, stack) || overlap(component, args) ||
            overlap(locals, Range{object, sizeof(Component)})) return false;
        in.strength = std::to_integer<std::uint8_t>(component[offsetof(Component, strength)]);
        in.intensity = std::to_integer<std::uint8_t>(component[offsetof(Component, intensity)]);
        const auto read = [&](std::uint64_t address, auto &out) {
            const auto bytes = view(address, sizeof(out));
            if (bytes.empty() || overlap(stack, bytes) || overlap(component, bytes)) return false;
            std::memcpy(&out, bytes.data(), sizeof(out));
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(owner.bank, Word(address), sizeof(out));
#endif
            return true;
        };
        Word clock;
        return read(0x46a0ec, in.threshold) && read(0x51df54, clock) &&
               read(std::uint64_t(clock) + 2, in.rate) && read(0x46a0cc, in.scale);
    }

    static Word clamp_byte(Word x) {
        return Word(std::clamp(std::bit_cast<std::int32_t>(x), 0, 255));
    }
    static void fade(State &s, Window &window, Word locals, Word &pc, const Input &in, Spill spill) {
        auto &g = s.gp;
        const auto store = [&](Word at, Word value, Word width = 4) {
            if (!window.store(at, std::as_bytes(std::span(&value, 1)).first(width))) std::terminate();
        };

        // FCOMIP semantics and two separate FISTP spills are observable in
        // the host status, including subnormals, NaNs and rounding control.
        s.fp.push(fp::ext(fp::f(in.args.speed)));
        s.fp.status &= ~0x200u;
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(fp::ext(fp::f(in.threshold)));
        s.fp.status &= ~0x200u;
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        const bool moving = s.flags.cf || s.flags.zf;
        store(locals + 0x14, Word(moving), 1);
        if (moving) store(locals + 0x16, 1, 1);
        if (!moving || (in.flags & 0x2000u)) store(locals + 0x16, 0, 1);
        store(locals + 8, g[3]);
        store(locals + 4, g[6]);
        store(locals, g[7]);
        store(locals + 0xf, 0, 1);
        store(locals + 0x18, 0);

        auto &x = s.xmm;
        x[0] = _mm_set_ss(fp::f(in.scale));
        const auto increment = [&](Word result) {
            x[1] = _mm_cvtsi32_ss(x[1], in.rate);
            x[1] = native_tu15_leaves::ordered_mul_ss(x[1], x[0]);
            const auto amount = _mm_cvtss_f32(x[1]);
            store(locals + 0x38, fp::u(amount));
            s.fp.push(fp::ext(amount));
            s.fp.status &= ~0x200u;
            const auto rounded = spill(s);
            store(locals + result, rounded);
            s.fp.pop();
            return rounded;
        };
        const auto first = increment(0x3c);
        const auto second = increment(0x1c);
        g[2] = Word(in.strength) - first;
        g[1] = clamp_byte(g[2]);
        const auto object = in.args.component;
        store(object + 0x1a, g[1], 1);
        store(object + 0x1b, clamp_byte(Word(in.intensity) - second), 1);
        g[0] = moving ? in.flags | 0x2000u : in.flags & ~0x2000u;
        store(object + 4, g[0]);
        pc = moving ? 0x1db7dc : 0x1db7f0;
    }

    bool run(State &s, const Services &source, Word &pc, Spill spill) const {
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        auto &g = s.gp;
        const Word top = g[4];
        if (&s.memory != &owner.bank || &services != &source || &pc != &owner.cursor ||
            !owner.receipts || !owner.unwatched || top < 0x1e0 || top - 0x1e0 < owner.low ||
            std::uint64_t(top) + 12 > owner.high ||
            (physics_vehicle_motion_math_detail::control_word() & 0x3fu) != 0x3fu ||
            (_mm_getcsr() & 0x1f80u) != 0x1f80u) return decline();

        Input in;
        const Range locals{top - 0x1e0, 0x40};
        if (!gather(top, locals, in)) return decline();
        if (in.active()) {
            const std::array ranges{locals, Range{in.args.component + 4, 0x18}};
            for (auto r : ranges)
                if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return decline();
            Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
            if (!window) return decline();
            fade(s, window, locals.address, pc, in, spill);
            if (stats) ++stats->fades;
        } else {
            g[0] = in.flags;
            g[1] = in.args.component;
            pc = 0x1db7f0;
            if (stats) ++stats->idle;
        }
        s.flags.plus(top - 0x1d4u, 0x1d4u, 4);
        g[4] = top + 12;
        return true;
    }

public:
    Scope(Owner owner, const Services &s) : owner(owner), services(s) {
        if (!reference()) Provider::current = &provider;
    }
    ~Scope() { Provider::current = prior; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_lift
