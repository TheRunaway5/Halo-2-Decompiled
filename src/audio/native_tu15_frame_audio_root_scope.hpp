#pragma once
#include "audio/native_tu15_frame_audio_distance.hpp"
#include "audio/native_tu15_frame_audio_root.hpp"
#include "audio/native_tu15_object_sound_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_root_flag.hpp"

namespace halo2::native_frame_audio_root {
namespace audio = native_object_sound_transfer;
namespace root = native_object_root;
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, chained{}, active{}, locations{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame audio root: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu writes=%llu chained=%llu active=%llu locations=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, chained, active, locations, stores);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_AUDIO_ROOT", "HALO2_REFERENCE_WORLD_DATUM_LOOKUP",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled || audio::frame_reference() || audio::leaves::reference_location();
}

struct Fields {
    native_frame_inputs::Inputs inputs;
    Bytes cursor;
    bool overlaps_cursor(Bytes bytes) const {
        const std::less<const std::byte *> before;
        return before(bytes.data(), cursor.data()+cursor.size()) &&
               before(cursor.data(), bytes.data()+bytes.size());
    }
    Bytes view(std::uint64_t at, Word size) const {
        if (at + size > (1ull << 32)) return {};
        const auto field = inputs.view(Word(at), size);
        return !field.empty() && !overlaps_cursor(field) ? field : Bytes{};
    }
    bool word(std::uint64_t at, Word &value) const {
        const auto bytes = view(at, 4);
        if (bytes.empty()) return false;
        value = load<Word>(bytes);
        return true;
    }
};

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Word frame_sp_;
    const audio::RequestProvider *request_ = audio::RequestProvider::current;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, Memory &m, const Services &services, Abi &a, Request input) {
        return static_cast<const Scope *>(p)->invoke(m, services, a, input);
    }, [](const void *p, Memory &m, const Services &services, Abi &a, Vectors &xm, Distance input) {
        return static_cast<const Scope *>(p)->distance(m, services, a, xm, input);
    }};
    bool distance(Memory &m, const Services &services, Abi &a, Vectors &xm, Distance input) const {
        if (distance_reference()) return false;
        auto *stats = distance_counts();
        if (stats) ++stats->calls;
        const Word depth = distance_depth(input.resume), sp = a.gp[4];
        if (!depth || previous_ || &services_ != &services || !request_ || request_ != audio::RequestProvider::current ||
            !world_.loop_sound_request_observer || world_.execution_depth || world_.nested_caller_frame ||
            !World::valid_frame_transfer(&world_, owner_, services) ||
            !audio::audio_caller(m, services, a, owner_) || (sp & 3u) || frame_sp_ > owner_.high ||
            std::uint64_t(sp) + depth != frame_sp_ || sp < 20 || sp - 20 < owner_.low ||
            input.structure != a.gp[0] || input.portal != a.gp[1] || input.point != a.gp[2]) {
            if (stats) ++stats->policy;
            return false;
        }
        return deliver_distance<Fields>(owner_, a, xm, input, stats);
    }

    Answer invoke(Memory &m, const Services &services, Abi &a, Request input) const {
        auto *stats = counts();
        if (stats) ++stats->calls;
        const auto decline = [stats](auto reason) {
            if (stats) ++(stats->*reason);
            return Answer::checked;
        };
        auto &g = a.gp;
        const Word sp = g[4];
        if (&services_ != &services || !request_ || request_ != audio::RequestProvider::current ||
            !world_.loop_sound_request_observer || world_.execution_depth || world_.nested_caller_frame ||
            !World::valid_frame_transfer(&world_, owner_, services) ||
            !audio::audio_caller(m, services, a, owner_) || (sp & 3u) || frame_sp_ > owner_.high ||
            std::uint64_t(sp) + 0x28 != frame_sp_ || sp < 12 || sp - 12 < owner_.low)
            return decline(&Counts::policy);
        if (input.object == root::none || input.object != g[0] || input.object != g[5] || input.loop_row != g[6])
            return decline(&Counts::inputs);

        // BBD50 saves ESI. BC330 can reuse the same parent chain only
        // if neither CALL, any save nor the first output can change the
        // inputs or be observed. Reject actual backing aliases as well.
        const auto stack = owner_.bank.try_read_view(sp - 12, 36);
        if (!stack) return decline(&Counts::inputs);
        const Fields fields{{owner_.bank, *stack}, std::as_bytes(std::span(&owner_.cursor, 1))};
        Word pool{}, rows{};
        if (fields.overlaps_cursor(*stack) || !fields.word(root::globals::object_headers, pool) ||
            !fields.word(std::uint64_t(pool) + root::datum_data, rows)) return decline(&Counts::inputs);

        Word body{}, steps{};
        Bytes header;
        bool valid = true;
        const Word handle = root::root_location::find_root(input.object, [&](Word object) {
            const auto address = std::uint64_t(rows) + root::header_size * root::root_location::index(object);
            header = fields.view(address, root::header_size);
            Word parent{};
            // Bound speculative work. An unproved or long chain restarts
            // at the original CALL before any speculative store escapes.
            if (++steps > 64 || header.empty()) {
                valid = false;
                return root::none;
            }
            body = load<Word>(header, root::header_address);
            if (!fields.word(std::uint64_t(body) + root::parent, parent)) {
                valid = false;
                return root::none;
            }
            return parent;
        });
        if (!valid) return decline(&Counts::inputs);
        const Word index = root::root_location::index(handle);
        const Word active = (load<std::uint8_t>(header, root::header_flags) >> root::root_flag_bit) & 1u;
        Bytes location;
        if (active) {
            location = fields.view(std::uint64_t(body) + root::root_location::location_offset, 8);
            if (location.empty()) return decline(&Counts::inputs);
        }

        const Word depth = active ? 12 : 8;
        if (!audio::private_words(owner_, sp - depth, active ? 36 : 8)) return decline(&Counts::writes);
        const std::array ranges{Range{sp-depth, depth}, Range{sp+16, 8}};
        Window window(owner_.bank, std::span(ranges).first(active ? 2u : 1u), owner_.serial,
                      std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) return decline(&Counts::writes);
        const auto store = [&](Word address, Word value) {
            if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        store(sp - 4, 0x18efe4);
        store(sp - 8, input.loop_row);
        physics_contact_runtime_detail::Flags flags{};
        if (active) {
            // The only instructions between the two calls are TEST, JE,
            // LEA and MOV. No intervening service or floating-point work.
            store(sp - 4, 0x18eff7);
            store(sp - 8, g[7]);
            store(sp - 12, input.loop_row);
            g[0] = sp + 16;
            g[1] = load<Word>(location);
            store(g[0], g[1]);
            g[2] = load<Word>(location, 4);
            store(g[0] + 4, g[2]);
            flags.logic(index, 4);
            owner_.cursor = 0xbc377;
            if (auto *frame = audio::frame_metrics()) {
                ++frame->locations;
                ++frame->stores;
                frame->inputs += 2;
                ++frame->returns;
            }
        } else {
            g[0] = flags.logic(active, 4);
            g[1] = index * (root::header_size / 4);
            g[2] = rows;
            owner_.cursor = 0xbbd91;
        }
        a.eflags = (a.eflags & ~0x8d5u) | flags.bits();
        using namespace native_root_flag_detail;
        coverage().fetch_or((1ull << rooted) | (steps > 1 ? 1ull << chained : 0), std::memory_order_relaxed);
        if (stats) {
            ++stats->direct;
            stats->chained += steps > 1;
            stats->active += active;
            stats->locations += active;
            stats->stores += window.writes();
        }
        return active ? Answer::located : Answer::inactive;
    }
public:
    Scope(Owner owner, const Services &services, const World &world, Word frame_sp)
        : owner_(owner), services_(services), world_(world), frame_sp_(frame_sp) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_audio_root
