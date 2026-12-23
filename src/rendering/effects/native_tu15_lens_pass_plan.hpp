#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "rendering/effects/native_tu15_lens_draw_binding.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace halo2::native_lens_frame_draw {

// During 13660 planning the first call to 2BCB0 *ends* the operation.
// The owner wants the six arguments and the ABI at the CALL, before any
// cleanup. The actual draw still enters the world-pass child normally.
class Plan final {
    using Word = std::uint32_t;
    using Arguments = std::array<Word, 6>;
    struct Counts {
        unsigned long long normal{}, special{}, pair{}, checked{};
        ~Counts() {
            const auto direct = normal + special + pair;
            if (direct || checked)
                std::fprintf(stderr, "Native lens plan: calls=%llu direct=%llu normal=%llu "
                             "special=%llu pair=%llu checked=%llu inputs=%llu\n",
                             direct + checked, direct, normal, special, pair, checked, 6 * direct);
        }
    };
    static Counts *metrics() {
        static const bool enabled = std::getenv("HALO2_NATIVE_LENS_FRAME_STATS") != nullptr;
        if (!enabled) return nullptr;
        thread_local Counts counts;
        return &counts;
    }
    inline static thread_local Plan *current_{};
    Plan *previous_{current_};
    const SourcePhysicsContactMemory &memory_;
    const SourcePhysicsContactRuntimeServices &services_;
    const std::type_info &callback_;
    std::optional<Arguments> &result_;
public:
    Plan(const SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeServices &services,
         std::optional<Arguments> &result)
        : memory_(memory), services_(services), callback_(services.required_owner.target_type()), result_(result) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_LENS_PASS", "HALO2_REFERENCE_LENS_FRAME_SETUP",
                    "HALO2_REFERENCE_LENS_WORLD_PASS_HANDOFF", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                    "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
                if (std::getenv(name)) return true;
            return false;
        }();
        current_ = !reference && Binding::owns(memory) ? this : nullptr;
    }
    Plan(const Plan &) = delete;
    Plan &operator=(const Plan &) = delete;
    ~Plan() { current_ = previous_; }

    template<Word Site, class State>
    static bool stop(State &s, Arguments args) {
        static_assert(Site == 0x13768 || Site == 0x1368c || Site == 0x1371b);
        auto *p = current_;
        if (!p || &s.memory != &p->memory_ || &s.services != &p->services_) return false;
        // Every PUSH, including the return word, has already succeeded.
        // QueryMemory only grants a view entirely outside the device and
        // projection ranges. Otherwise the six individual reads matter.
        if (!Binding::owns(s.memory) || p->result_ || !s.services.required_owner ||
            s.services.required_owner.target_type() != p->callback_ || s.services.instruction ||
            s.observe || s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            s.gp[4] > 0xffffffe4u || !s.memory.try_read_view(s.gp[4], 28)) {
            if (auto *m = metrics()) ++m->checked;
            return false;
        }
        p->result_ = args;
        if (auto *m = metrics()) {
            if constexpr (Site == 0x13768) ++m->normal;
            else if constexpr (Site == 0x1368c) ++m->special;
            else ++m->pair;
        }
        return true;
    }
};
} // namespace halo2::native_lens_frame_draw
