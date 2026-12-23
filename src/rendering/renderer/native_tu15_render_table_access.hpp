#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include <bit>
#include <optional>

namespace halo2::native_render_table {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_object_update::none;

// Short-lived access to validated TU1.5 render records. A typed read owns
// a copy. No page pointer survives a store, an adapter read or a child.
template<class State> struct Access {
    State &s;
    decltype(State::gp) &gp;
    decltype(State::flags) &flags;
    Word *cursor{};
    explicit Access(State &state) : s(state), gp(s.gp), flags(s.flags) {}

    bool admitted(Word first, Word last) {
        if (s.image != SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx) return false;
        cursor = nullptr;
        if (!s.services.instruction) return !s.observe;
        if (!s.instruction_cursor)
            return !s.observe && native_census_detail::uncursored(s, first, last);
        const auto *policy = s.live_instruction_cursor();
        if (!policy || !State::has_literal_service_sites(*policy)) return false;
        return native_object_tick_detail::admitted(s, first, last, cursor, false);
    }
    void at(Word site) const { if (cursor) *cursor = site; }
    Word read(Word site, Word address, unsigned width = 4) const {
        at(site);
        return physics_step_detail::r(s.memory, address, width);
    }
    template<class T> std::optional<T> fields(Word address) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if constexpr (std::endian::native != std::endian::little) return {};
        if (std::uint64_t(address) + sizeof(T) > (std::uint64_t{1} << 32)) return {};
        T result;
        if (const auto *page = s.memory.direct_page(address, sizeof(T))) {
            std::memcpy(&result, page->bytes + (address & 4095), sizeof(T));
        } else {
            const auto bytes = s.memory.try_read_view(address, sizeof(T));
            if (!bytes || bytes->size() != sizeof(T)) return {};
            std::memcpy(&result, bytes->data(), sizeof(T));
        }
        return result;
    }
    void store(Word site, Word address, Word value, unsigned width = 4) {
        at(site);
        physics_step_detail::w(s.memory, s.observe, site, address, width, value);
    }
    void push(Word site, Word value) { at(site); s.push(site, value); }
    Word pop(Word site) { at(site); return s.pop(); }
    Word finish(Word site, Word cleanup = 0) {
        pop(site);
        gp[esp] += cleanup;
        return 0;
    }
};
} // namespace halo2::native_render_table
