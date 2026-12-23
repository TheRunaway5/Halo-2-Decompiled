#pragma once
#include "physics/runtime/native_tu15_frame_mopp_ray.hpp"
#include "physics/runtime/native_tu15_frame_collection_kernel.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"

namespace halo2::native_frame_mopp_ray {
using native_frame_collection::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using Collector = bool (*)(State &, const Owner &, bool &reloaded);
using Launch = bool (*)(const void *, const Owner &, Validate, State &);
bool enter_collector(State &, const Owner &, bool &reloaded);

inline bool overlap(native_frame_inputs::Bytes a, native_frame_inputs::Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

struct Counts {
    unsigned long long shapes{}, collectors{}, reloaded{}, policy{}, inputs{}, target{}, refused{}, faults{};
    ~Counts() {
        if (shapes || collectors || policy || inputs || target || refused || faults)
            std::fprintf(stderr, "Native MOPP ray arguments: shapes=%llu collectors=%llu reloaded=%llu "
                "policy=%llu inputs=%llu target=%llu refused=%llu faults=%llu\n",
                shapes, collectors, reloaded, policy, inputs, target, refused, faults);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts result;
    return &result;
}

class Scope {
    const Owner owner_;
    const void *world_;
    const Validate valid_;
    const native_frame_collection::Entry shape_;
    const Collector collector_;
    const Launch program_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *ctx, State &s, bool shape) {
        return static_cast<const Scope *>(ctx)->submit(s, shape);
    }, [](const void *ctx, State &s) {
        const auto &scope = *static_cast<const Scope *>(ctx);
        return scope.program_ && scope.program_(scope.world_, scope.owner_, scope.valid_, s);
    }};

    bool submit(State &s, bool shape) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = counts();
        const auto refuse = [&](unsigned long long Counts::*reason) {
            if (stats) ++(stats->*reason);
            return false;
        };
        const auto *pc = s.live_instruction_cursor();
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        if (!world_ || !valid_ || !owner_.receipts || !owner_.unwatched ||
            (shape ? !shape_ : !collector_) || &s.memory != &owner_.bank ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || s.fp.top || (s.other_flags & 0x400u) || (control & 0x3f) != 0x3f ||
            (_mm_getcsr() & 0xffff1f80u) != 0x1f80u ||
            !s.services.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(s.services) ||
            !pc || pc->position != &owner_.cursor || !State::has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !valid_(world_, owner_, s.services)) return refuse(&Counts::policy);

        // 30AA70 aligns EBP, allocates 194h and saves EBX, ESI and EDI.
        // Check this particular caller again after any earlier child.
        const auto &g = s.gp;
        const Word top = g[4], depth = shape ? 20u : 92u, offset = shape ? 0x34u : 0x24u;
        if (top < depth || top - depth < owner_.low ||
            std::uint64_t(top) + 0x1a0 != (g[5] & ~15u) || std::uint64_t(g[5]) + 20 > owner_.high ||
            g[2] > UINT32_MAX - offset - 3u) return refuse(&Counts::inputs);
        {
            // The virtual slot is loaded *after* the caller stores. Test
            // actual backing spans, including aliases through other mappings.
            using namespace native_frame_inputs;
            const auto cursor = std::as_bytes(std::span(&owner_.cursor, 1));
            const Inputs source{owner_.bank, cursor};
            const auto stack = source.view(top - depth, depth);
            const auto method = source.view(g[2] + offset, 4);
            if (stack.empty() || method.empty() || overlap(stack, method)) return refuse(&Counts::inputs);
            if (!shape) {
                const auto body = source.view(top + 0x60u, 8);
                if (body.empty() || overlap(stack, body) || overlap(body, method)) return refuse(&Counts::inputs);
            }
            if (load<Word>(method) != (shape ? 0x1f7c10u : 0x2e9140u)) return refuse(&Counts::target);
        }
        bool reloaded = false;
        try {
            if (shape) {
                const native_frame_collection::Arguments a{
                    native_frame_collection::Method::mopp_shape, top, g[7], top + 0xa0u};
                auto registers = g;
                registers[1] = g[0];
                if (!shape_(s, owner_, registers, s.flags, a)) return refuse(&Counts::refused);
            } else if (!collector_(s, owner_, reloaded)) return refuse(&Counts::refused);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) {
            ++(shape ? stats->shapes : stats->collectors);
            stats->reloaded += reloaded;
        }
        return true;
#else
        (void)s; (void)shape;
        return false;
#endif
    }
public:
    Scope(Owner owner, const void *world, Validate valid, native_frame_collection::Entry shape,
          Collector collector, Launch program = nullptr)
        : owner_(owner), world_(world), valid_(valid), shape_(shape), collector_(collector), program_(program) {
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_MOPP_RAY") ||
                                      std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS");
        Provider::current = reference ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_mopp_ray
