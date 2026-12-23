#pragma once

#include "physics/runtime/native_tu15_frame_emitter_flags.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit7.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit8.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_emitter_flags {
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, bit7{}, bit8{}, declined{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame emitter flags: calls=%llu direct=%llu bit7=%llu bit8=%llu declined=%llu stores=%llu\n",
            calls, direct, bit7, bit8, declined, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_EMITTER_FLAGS",
                "HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT7",
                "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT7",
                "HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT8",
                "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT8",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

struct Binding {
    Owner owner;
    const Services &live;
    bool submit(const SourcePhysicsContactMemory &memory, const Services &services, Word *position,
                Query q, Answer &out) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        const auto &pc = services.instruction_cursor;
        if (std::endian::native != std::endian::little || &memory != &owner.bank || &services != &live ||
            !services.instruction || !pc.callback_type || services.instruction.target_type() != *pc.callback_type ||
            pc.executor != std::this_thread::get_id() || !State::has_literal_service_sites(pc) ||
            pc.position != &owner.cursor || position != pc.position ||
            (pc.first_trace && *pc.first_trace) || (pc.second_trace && *pc.second_trace) ||
            !owner.receipts || !owner.unwatched || (q.top & 3u) || q.top < 4u ||
            q.top - 4u < owner.low || q.top > owner.high)
            return decline();
        const auto stack = owner.bank.try_write_extent(q.top - 4u, 4u);
        if (!stack) return decline();
        const auto cursor_bytes = std::as_bytes(std::span(&owner.cursor, 1));
        const auto disjoint = [](Bytes a, Bytes b) {
            const std::less<const std::byte *> before;
            return !before(a.data(), b.data() + b.size()) || !before(b.data(), a.data() + a.size());
        };
        if (!disjoint(*stack, cursor_bytes)) return decline();

        const auto read32 = [&](Word address, Word &dst) -> bool {
            if (address > 0xfffffffcu) return false;
            Bytes field{};
            if (const auto *p = owner.bank.direct_page(address, 4u))
                field = {p->bytes + (address & 4095u), 4u};
            else
                field = owner.bank.try_read_view(address, 4u).value_or(Bytes{});
            if (field.size() != 4u || !disjoint(field, cursor_bytes) || !disjoint(field, *stack))
                return false;
            std::memcpy(&dst, field.data(), 4u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(owner.bank, address, 4u);
#endif
            return true;
        };

        Word def = 0u, flags_word = 0u;
        if (!read32(q.holder + 8u, def) || !read32(def, flags_word)) return decline();
        if (!owner.unwatched(owner.receipts, q.top - 4u, 4u)) return decline();

        const bool is_bit8 = q.target == 0x22ad50u;
        const unsigned shift = is_bit8 ? 8u : 7u;
        Flags fl{};
        Word eax_val = fl.right(flags_word, shift, 4, false);
        eax_val = fl.logic(eax_val & 1u, 4);
        const Word resume = q.site + 3u;
        const Word saved_cursor = owner.cursor;
        owner.cursor = q.site;
        if (!source_runtime_try_write_words(owner.bank, q.top - 4u, std::array{resume}, owner.serial,
                                            std::array{owner.receipts})) {
            owner.cursor = saved_cursor;
            return decline();
        }
        owner.cursor = is_bit8 ? 0x22ad5bu : 0x22ad4bu;
        const std::uint64_t bit = std::uint64_t{1} << (eax_val != 0u ? 1u : 0u);
        if (is_bit8) {
            auto &cov = native_effect_particle_frame_test_emitter_flag_bit8_detail::coverage();
            cov.fetch_or(bit, std::memory_order_relaxed);
            native_effect_particle_frame_test_emitter_flag_bit8_detail::summary().hit = cov.load();
        } else {
            auto &cov = native_effect_particle_frame_test_emitter_flag_bit7_detail::coverage();
            cov.fetch_or(bit, std::memory_order_relaxed);
            native_effect_particle_frame_test_emitter_flag_bit7_detail::summary().hit = cov.load();
        }
        out = {eax_val, fl.bits()};
        if (stats) {
            ++stats->direct;
            if (is_bit8) ++stats->bit8; else ++stats->bit7;
            ++stats->stores;
        }
        return true;
    }
};

class Scope {
    Binding binding_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{&binding_, [](const void *p, const SourcePhysicsContactMemory &m,
                                           const Services &s, Word *pc, Query q, Answer &out) {
        return static_cast<const Binding *>(p)->submit(m, s, pc, q, out);
    }};
public:
    Scope(Owner owner, const Services &live) : binding_{owner, live} {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_emitter_flags
