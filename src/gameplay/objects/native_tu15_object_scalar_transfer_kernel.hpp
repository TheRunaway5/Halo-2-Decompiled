#pragma once

#include "gameplay/objects/native_tu15_object_scalar_transfer.hpp"
#include "gameplay/objects/native_tu15_object_function_scalar_kernel.hpp"
#include "gameplay/objects/native_tu15_object_function_scalar_source_owner.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <cstdio>
#include <cstring>
#include <span>

namespace halo2::native_object_scalar_transfer {
namespace scalar = native_object_function_scalar_detail;
namespace owner = native_object_function_scalar_owner_detail;
using Owner = native_frame_tick::Owner;
using Bytes = std::span<const std::byte>;
using scalar::KeyRoute;
enum class Unit { effect, contrails, object_loop, audio_frame };

struct Counts {
    unsigned long long calls{}, first_calls{}, second_calls{}, contrails{}, one{}, zero{}, absent{}, stores{};
    unsigned long long policy{}, inputs{}, writes{}, cached{}, authored{};
    unsigned long long emitters{}, parameter_calls{}, source_calls{};
    ~Counts() {
        std::fprintf(stderr, "Native object scalar: calls=%llu first=%llu second=%llu contrails=%llu "
                     "one=%llu zero=%llu absent=%llu stores=%llu policy=%llu inputs=%llu writes=%llu "
                     "cached=%llu authored=%llu emitters=%llu parameters=%llu sources=%llu\n",
                     calls, first_calls, second_calls, contrails, one, zero, absent, stores,
                     policy, inputs, writes, cached, authored, emitters, parameter_calls, source_calls);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts total;
    return &total;
}

struct AuthoredCounts {
    unsigned long long calls{}, direct{}, declined{}, inputs{}, stores{};
    bool trail{};
    ~AuthoredCounts() {
        if (calls) std::fprintf(stderr,
            trail ? "Native contrail scalar transfer: calls=%llu direct=%llu declined=%llu inputs=%llu stores=%llu\n"
                  : "Native effect scalar transfer: calls=%llu direct=%llu declined=%llu inputs=%llu stores=%llu\n",
            calls, direct, declined, inputs, stores);
    }
};
inline AuthoredCounts *authored_metrics(Unit unit = Unit::effect) {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    if (unit == Unit::contrails) {
        thread_local AuthoredCounts counts{.trail = true};
        return &counts;
    }
    thread_local AuthoredCounts counts;
    return &counts;
}
struct AudioCounts {
    unsigned long long calls{}, direct{}, sources{}, parameters{}, declined{}, inputs{}, stores{}, returns{}, faults{};
    ~AudioCounts() {
        if (calls) std::fprintf(stderr, "Native frame audio scalar: calls=%llu direct=%llu sources=%llu "
                "parameters=%llu declined=%llu inputs=%llu stores=%llu returns=%llu faults=%llu\n",
                calls, direct, sources, parameters, declined, inputs, stores, returns, faults);
    }
};
inline AudioCounts *audio_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local AudioCounts counts;
    return &counts;
}
inline bool reference_audio() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_AUDIO_SCALAR_TRANSFER", "HALO2_REFERENCE_FRAME_AUDIO_EMITTERS",
                "HALO2_REFERENCE_FRAME_OBJECT_AUDIO", "HALO2_REFERENCE_FRAME_OBJECT_SOUND",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_REFERENCE_WRITE_DISPATCH"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return false;
    }();
    return disabled;
}
inline bool reference_contrail() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CONTRAIL_SCALAR_TRANSFER",
                "HALO2_REFERENCE_CONTRAILS_UPDATE", "HALO2_VERIFY_CONTRAILS_UPDATE",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_REFERENCE_WRITE_DISPATCH"})
            if (const auto *value = std::getenv(key); value && *value) return true;
        return false;
    }();
    return disabled;
}
inline bool reference_authored() {
    static const bool disabled = [] {
        for (const char *name : {"HALO2_REFERENCE_FRAME_EFFECT_SCALAR_TRANSFER",
                                 "HALO2_REFERENCE_FRAME_EFFECT_TRANSFER",
                                 "HALO2_REFERENCE_FRAME_EFFECT_UPDATE",
                                 "HALO2_REFERENCE_EFFECT_FOLLOW", "HALO2_VERIFY_EFFECT_FOLLOW"}) {
            const auto *value = std::getenv(name);
            if (value && *value) return true;
        }
        return false;
    }();
    return disabled;
}

inline bool overlaps(Bytes x, Bytes y) noexcept {
    const auto a = reinterpret_cast<std::uintptr_t>(x.data());
    const auto b = reinterpret_cast<std::uintptr_t>(y.data());
    return a < b ? b - a < x.size() : a - b < y.size();
}

// The output is zeroed between loading the table and loading its rows.
// Refuse aliases even through a second physical mapping. On any refusal
// the original caller will still execute its entire prefix in source order.
struct Inputs {
    const SourceRuntimeMemory &bank;
    Bytes stack, output, cursor;
    bool valid{true};
    template<unsigned Width = 4>
    Word read(Word address) noexcept {
        if (!valid || address > 0u - Width) {
            valid = false;
            return 0;
        }
        Bytes field{};
        if (const auto *page = bank.direct_page(address, Width))
            field = {page->bytes + (address & 4095u), Width};
        else field = bank.try_read_view(address, Width).value_or(Bytes{});
        if (field.size() != Width || overlaps(field, stack) || overlaps(field, output) || overlaps(field, cursor)) {
            valid = false;
            return 0;
        }
        Word value{};
        std::memcpy(&value, field.data(), Width);
        return value;
    }
};

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner permit, const Services &services, const void *world, Validate validate, Unit unit, Word frame_sp = 0,
          Authored authored = nullptr, AudioAuthored audio = nullptr)
        : permit_(permit), services_(services), world_(world), validate_(validate), unit_(unit), frame_sp_(frame_sp),
          authored_(authored && !(unit == Unit::contrails ? reference_contrail() : reference_authored())
                        ? authored : nullptr),
          audio_(audio && unit == Unit::audio_frame && !reference_audio() ? audio : nullptr) {
        Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    Owner permit_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Unit unit_;
    Word frame_sp_;
    Authored authored_;
    AudioAuthored audio_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, const SourcePhysicsContactMemory &bank,
                                    const Services &services, Word *cursor, Query query) noexcept {
        return static_cast<const Scope *>(self)->run(bank, services, cursor, query);
    }};
    static void resume_audio(const void *context, SourcePhysicsContactRuntimeAbi &abi, const Prepared &input) {
        const auto &self = *static_cast<const Scope *>(context);
        auto *stats = audio_metrics();
        try {
            self.audio_(self.permit_.bank, self.services_, abi, input);
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) ++stats->returns;
    }
    bool owns(Word site) const noexcept {
        if (unit_ == Unit::effect) return site == first || site == second;
        if (unit_ == Unit::object_loop) return site == emitter || site == parameters;
        if (unit_ == Unit::audio_frame) return site == source_scale || site == parameters;
        return site == contrail;
    }
    bool admitted(const SourcePhysicsContactMemory &bank, const Services &services,
                  Word *cursor, Word site) const noexcept {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (&bank != &permit_.bank || &services != &services_ || cursor != &permit_.cursor ||
            !services.instruction || !services.required_owner || !permit_.receipts || !permit_.unwatched ||
            !owns(site) || !world_ || !validate_ || !validate_(world_, permit_, services) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services) ||
            owner::reference() || std::endian::native != std::endian::little) return false;
        if (unit_ == Unit::object_loop || unit_ == Unit::audio_frame) {
            const auto &live = services.instruction_cursor;
            if (cursor != live.position || !live.callback_type ||
                services.instruction.target_type() != *live.callback_type ||
                live.executor != std::this_thread::get_id() ||
                !physics_contact_runtime_detail::State::has_literal_service_sites(live) ||
                (live.first_trace && *live.first_trace) || (live.second_trace && *live.second_trace)) return false;
        }
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        return (control & 63u) == 63u && (_mm_getcsr() & 0x1f80u) == 0x1f80u;
#else
        return false;
#endif
    }

    Result run(const SourcePhysicsContactMemory &bank, const Services &services,
               Word *cursor, Query q) const noexcept {
        auto *stats = metrics();
        auto &[object, name, output] = q.function;
        constexpr Word bytes = 36; // three arguments, return address and five saved registers
        if (!admitted(bank, services, cursor, q.site) || q.stack < bytes ||
            q.stack - bytes < permit_.low || q.stack > permit_.high || output > 0xfffffffcu ||
            !permit_.unwatched(permit_.receipts, q.stack - bytes, bytes) ||
            !permit_.unwatched(permit_.receipts, output, 4)) {
            if (stats) ++stats->policy;
            return {};
        }
        if (unit_ == Unit::audio_frame) {
            // Both calls originate in the same 18F01D source update.
            // Recheck the live caller after every intervening service.
            const bool source = q.site == source_scale;
            const Word depth = source ? 0xecu : 0x180u;
            if ((q.stack & 3u) || std::uint64_t(q.stack) + depth != frame_sp_ || frame_sp_ > permit_.high ||
                output != q.stack + (source ? 0x24u : 0xccu) || q.saved.ecx != output ||
                (!source && q.saved.edi != output - 4u)) {
                if (stats) ++stats->policy;
                return {};
            }
            const auto caller = permit_.bank.try_read_view(frame_sp_ - 0x30u, 8u);
            const std::array<Word, 2> words{0x18f022u, q.saved.edi};
            if (!caller || std::memcmp(caller->data(), words.data(), source ? 8u : 4u)) {
                if (stats) ++stats->policy;
                return {};
            }
        }
        const auto position = std::as_bytes(std::span(cursor, 1));
        const auto scratch = permit_.bank.try_write_extent(q.stack - bytes, bytes);
        const auto result = permit_.bank.try_write_extent(output, 4);
        if (!scratch || scratch->size() != bytes || !result || result->size() != 4 ||
            overlaps(*scratch, *result) || overlaps(*scratch, position) || overlaps(*result, position)) {
            if (stats) ++stats->writes;
            return {};
        }
        Inputs view{permit_.bank, *scratch, *result, position};
        if (q.site == emitter) {
            // World::frame has already stored this triple. A callback on
            // those stores may have replaced the values or their backing.
            const std::array passed{object, name, output};
            if (std::memcmp(scratch->data() + bytes - 12, passed.data(), 12)) {
                if (stats) ++stats->inputs;
                return {};
            }
        }
        if (q.site == first) object = view.read(q.owner_address);
        // Even an unnamed function or NONE object first reaches the real
        // header, body and override bit. Cache hits can replace constants.
        const Word table = view.read(0x4ecbd0u);
        const Word rows = view.read(table + 0x44u);
        const Word body = view.read(rows + 12 * (object & 0xffffu) + 8u);
        const Word flags = view.read<2>(body + 0xc0u);
        if (!view.valid) {
            if (stats) ++stats->inputs;
            return {};
        }
        if (flags & 0x200u) {
            if (stats) ++stats->cached;
            return {};
        }
        KeyRoute key;
        try {
            key = scalar::key_route(name == 0, [&](Word pc, Word literal, Word) {
                return name == source_object_function_compiled_symbol_tu15(bank, pc, literal);
            });
        } catch (...) {
            // A failed symbol lookup must run again in the ordinary frame
            // after the genuine zero write and saved-register pushes.
            if (stats) ++stats->inputs;
            return {};
        }
        const bool authored = key == KeyRoute::lookup && object != 0xffffffffu;
        AuthoredCounts *markers = nullptr;
        AudioCounts *audio = nullptr;
        if (authored && stats) ++stats->authored;
        if (authored && unit_ == Unit::audio_frame) {
            if (!audio_) return {};
            audio = audio_metrics();
            if (audio) ++audio->calls;
            // The nested parameter builder must still be the 18D6FA
            // child of this 18F01D source update. Recheck after every
            // intervening service, even if both use the same function.
            if (previous_ || !q.audio || !services.immutable_instruction_cursor.identifies(services) ||
                (q.site == parameters && view.read(q.stack + 0x90u) != 0x18d6ffu)) {
                if (audio) ++audio->declined;
                return {};
            }
        } else if (authored && unit_ == Unit::contrails) {
            if (!authored_) return {};
            markers = authored_metrics(Unit::contrails);
            if (markers) ++markers->calls;
            // 17EAD0 reserves 16 bytes and saves EBX, EBP, ESI and EDI.
            // An earlier contrail can run services. Recheck this root,
            // its positive time step and the live scale on every call.
            const auto &policy = services.instruction_cursor;
            const auto valid_interval = [](Word value) { return value && value < 0x7f800000u; };
            if (previous_ || q.site != contrail || !q.continuation || (q.stack & 3u) ||
                std::uint64_t(q.stack) + 32u != frame_sp_ || std::uint64_t(frame_sp_) + 8u > permit_.high ||
                !services.immutable_instruction_cursor.identifies(services) ||
                !policy.callback_type || *policy.callback_type != services.instruction.target_type() ||
                policy.executor != std::this_thread::get_id() || policy.position != cursor ||
                output != q.saved.edi || std::uint64_t(q.saved.esi) + 0x14u != output ||
                view.read(frame_sp_) != 0x60300000u || !valid_interval(view.read(frame_sp_ + 4u)) || !view.valid) {
                if (markers) ++markers->declined;
                return {};
            }
        } else if (authored) {
            if (!authored_ || q.site != first || !q.continuation) return {};
            markers = authored_metrics();
            if (markers) ++markers->calls;
            // The two 17C370 marker calls can be separated by arbitrary
            // services. Only the first marker of the bound 179CD0 frame
            // may consume the already checked inputs and initial stores.
            const auto &policy = services.instruction_cursor;
            const auto caller = permit_.bank.try_read_view(q.stack + 20u, 32u);
            constexpr Word next = 0x179d1du, done = 0x60300000u;
            if (previous_ || (q.stack & 3u) || std::uint64_t(q.stack) + 48u != frame_sp_ ||
                std::uint64_t(frame_sp_) + 4u > permit_.high ||
                !services.immutable_instruction_cursor.identifies(services) ||
                !policy.callback_type || *policy.callback_type != services.instruction.target_type() ||
                policy.executor != std::this_thread::get_id() || policy.position != cursor ||
                q.owner_address != q.saved.ebp + 0x48u || output != q.saved.ebp + 0x6cu ||
                !caller || std::memcmp(caller->data(), &next, 4) || std::memcmp(caller->data() + 28, &done, 4)) {
                if (markers) ++markers->declined;
                return {};
            }
        }
        const bool one = key == KeyRoute::constant_one;
        const Word value = one ? view.read(0x46a0d0u) : 0;
        if (!view.valid) {
            if (stats) ++stats->inputs;
            return {};
        }

        const std::array ranges{SourceRuntimeNativeWriteRange{q.stack - bytes, bytes},
                                SourceRuntimeNativeWriteRange{output, 4}};
        const std::array<const void *, 1> inert{permit_.receipts};
        // Effect and contrail scales can live in the physical arena. The
        // symbol lookup has finished. Hold the page policy only for this
        // callback-free stack prefix and four-byte output, never across
        // either marker's fallback or the next marker's admission.
        using Window = SourceRuntimeNativeWriteWindow;
        const bool physical_scale = unit_ != Unit::object_loop &&
                                    q.stack <= 0x80000000u && output >= 0x80000000u;
        auto window = physical_scale
            ? Window(permit_.bank, ranges, permit_.serial, inert, Window::PinPhysicalPages{})
            : Window(permit_.bank, ranges, permit_.serial, inert);
        if (!window) {
            if (stats) ++stats->writes;
            if (markers) ++markers->declined;
            if (audio) ++audio->declined;
            return {};
        }
        const auto store = [&](Word site, Word address, Word data, unsigned size = 4) {
            *cursor = site;
            if (!window.store(address, std::as_bytes(std::span(&data, 1)).first(size))) std::terminate();
        };
        if (q.site != emitter) {
            const Word start = q.site == first ? 0x17c476u : q.site - 3u;
            store(start, q.stack - 4, output);
            store(start + 1, q.stack - 8, name);
            store(q.site - 1, q.stack - 12, object);
            store(q.site, q.stack - 16, q.site + 5);
        }
        ++owner::activity();
        store(0xbcb70u, q.stack - 20, q.saved.ecx);
        store(0xbcb74u, q.stack - 24, q.saved.ebx);
        store(0xbcb79u, q.stack - 28, q.saved.ebp);
        store(0xbcb85u, q.stack - 32, q.saved.esi);
        store(0xbcb8eu, output, 0);
        store(0xbcb99u, q.stack - 17, 0, 1);
        store(0xbcbabu, q.stack - 36, q.saved.edi);
        if (authored) {
            *cursor = 0xbcbacu;
            const Prepared input{q.function, rows, body, flags};
            if (unit_ == Unit::audio_frame) *q.audio = {resume_audio, input};
            else *q.continuation = {authored_, input};
            if (audio) {
                ++audio->direct;
                audio->sources += q.site == source_scale;
                audio->parameters += q.site == parameters;
                audio->inputs += 3;
                audio->stores += window.writes();
            }
            if (markers) {
                ++markers->direct;
                markers->inputs += 3;
                markers->stores += window.writes();
            }
            return {true, false, body, 0};
        }
        if (one) store(0xbccc8u, output, value);
        else if (key == KeyRoute::constant_zero) store(0xbcbefu, output, 0);
        *cursor = one ? 0xbccd2u : key == KeyRoute::constant_zero ? 0xbcbf9u : 0xbccdeu;
        if (stats) {
            ++stats->calls;
            stats->first_calls += q.site == first;
            stats->second_calls += q.site == second;
            stats->contrails += q.site == contrail;
            stats->emitters += q.site == emitter;
            stats->parameter_calls += q.site == parameters;
            stats->source_calls += q.site == source_scale;
            stats->one += one;
            stats->zero += key == KeyRoute::constant_zero;
            stats->absent += key == KeyRoute::lookup;
            stats->stores += window.writes();
        }
        return {true, one, body, value};
    }
};
} // namespace halo2::native_object_scalar_transfer
