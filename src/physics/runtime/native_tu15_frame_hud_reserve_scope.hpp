#pragma once
#include "physics/runtime/native_tu15_frame_hud_reserve.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_linked_object_query_systems.hpp"
#include "physics/runtime/native_tu15_team_query_systems.hpp"
#include "gameplay/units/native_tu15_seat_sum_systems.hpp"
#include <cstdio>

namespace halo2::native_frame_hud_reserve {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using native_frame_inputs::load;
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, team{}, mask{}, linked{}, vehicle{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame HUD reserve: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu writes=%llu team=%llu mask=%llu linked=%llu vehicle=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, team, mask, linked, vehicle, stores);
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
        for (const auto *key : {"HALO2_REFERENCE_FRAME_HUD_RESERVE", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_WEAPON_HUD_SNAPSHOT", "HALO2_VERIFY_WEAPON_HUD_SNAPSHOT",
                "HALO2_REFERENCE_SEAT_SUM", "HALO2_VERIFY_SEAT_SUM",
                "HALO2_REFERENCE_LINKED_OBJECT_QUERY", "HALO2_VERIFY_LINKED_OBJECT_QUERY",
                "HALO2_REFERENCE_TEAM_QUERY", "HALO2_VERIFY_TEAM_QUERY",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

enum class Result { done, inputs, writes };

namespace seats = native_seat_sum::seat_sum;
namespace links = native_linked_object_query::linked_object_query;
namespace teams = native_team_query::team_query;

// The three existing TU1.5 systems own the data-dependent decisions.
// Their only writes are private stack words, plus the vehicle pointer
// stored over the caller's second argument. Reject any field sharing
// those bytes, even under a different retained address.
struct Query {
    native_frame_inputs::Inputs inputs;
    native_frame_inputs::Bytes cursor;
    Arguments args;
    Word sp;
    physics_contact_runtime_detail::Flags flags{};
    Word local{}, vehicle{}, team_handle{}, edx{}, current{}, tag{}, seat_index{};
    bool valid{true}, asked{}, mask{}, linked_result{}, seated{}, through_vehicle{}, last_added{};

    template<class T> Word field(Word at) {
        if (!valid) return 0;
        const auto bytes = inputs.view(at, sizeof(T));
        const std::less<const std::byte *> before;
        if (bytes.empty() || (before(bytes.data(), cursor.data() + cursor.size()) &&
                             before(cursor.data(), bytes.data() + bytes.size()))) {
            valid = false;
            return 0;
        }
        return load<T>(bytes);
    }
    // Semantic slots, supplied by the host. No stack field is re-imported
    // by the nested queries, including 15C7F0's low team byte.
    Word handle_slot() const { return sp + 4; }
    Word skip_slot() const { return sp + 8; }
    Word local_slot() const { return sp - 4; }
    Word argument() const { return sp - 32; }

    Word load32(links::Access, Word at) { return field<Word>(at); }
    Word load8(links::Access, Word at) { return field<std::uint8_t>(at); }
    Word load32(teams::Access, Word at) { return field<Word>(at); }
    Word load16(teams::Access, Word at) { return field<std::uint16_t>(at); }
    Word load8(teams::Access role, Word at) {
        if (role != teams::Access::team) return field<std::uint8_t>(at);
        mask = true;
        return team_handle & 255;
    }
    Word ask(Word handle) {
        asked = true;
        team_handle = handle;
        return teams::takes_part(*this, *this);
    }
    Word linked(seats::Kept &, Word handle) {
        Word result{};
        links::query(*this, *this, handle, result);
        linked_result = result != 0;
        return result;
    }

    bool last() const { return seated && seat_index == 3; }
    void seat(Word i) { seated = true; seat_index = i; }
    void added(const seats::Kept &kept, Word word) {
        flags.plus(kept.sum - word, word, 4);
        last_added = last() && linked_result;
    }
    void store32(seats::Access role, Word, Word value) {
        if (role == seats::Access::local_store) local = value;
        else {
            through_vehicle = true;
            vehicle = value; // 105A5E, in place of the skip byte
        }
    }
    Word load8(seats::Access, Word) {
        edx &= ~255u;  // MOV DL,[ESP+1C], the HUD always pushes zero.
        return 0;
    }
    Word load16(seats::Access role, Word at) {
        const auto value = field<std::uint16_t>(at);
        // The final seat's unlinked MOVSX writes ECX, preserving the
        // occupant in EDX. Its linked MOVSX writes EDX as usual.
        if (seated && (!last() || role == seats::Access::entry_word))
            edx = native_seat_sum::widen16(value);
        return value;
    }
    Word load32(seats::Access role, Word at) {
        using enum seats::Access;
        // Preserve the terminal compare or addition and the last EDX.
        // ECX always returns the scaled index, restored from 1059E7.
        if (role == handle || role == seat_handle) {
            if (role == seat_handle) flags.minus(current, args.handle, 4);
            return args.handle;
        }
        if (role == local) {
            if (!seated) edx = this->local;
            return this->local;
        }
        if (role == vehicle_reload) return this->vehicle;
        const auto value = field<Word>(at);
        switch (role) {
        case tags: if (!last()) edx = value; break;
        case count: flags.minus(value, args.index, 4); break;
        case entries: if (!last()) edx = args.index * native_seat_sum::definition::entry_size; break;
        case vehicle: flags.minus(value, ~0u, 4); break;
        case seat: current = value; flags.minus(value, ~0u, 4); break;
        case occupant: edx = value; break;
        case occupant_tag: this->tag = value; break;
        case object_tag: flags.minus(this->tag, value, 4); break;
        default: break;
        }
        return value;
    }
};

inline Result reserve(const Owner &owner, State &s, Arguments args, Counts *stats) {
    const Word sp = s.gp[4];
    // Five saved registers, the linked call and EBX, then the optional
    // team argument, return word and ESI. Both caller words may have
    // changed between their PUSH and the end of the actual CALL.
    if (sp < 40 || sp - 40 < owner.low || std::uint64_t(sp) + 12 > owner.high ||
        args.handle != s.gp[1] || args.index != s.gp[0]) return Result::inputs;
    const auto stack = owner.bank.try_read_view(sp - 40, 52);
    if (!stack || load<Word>(*stack, 44) != args.handle || load<Word>(*stack, 48) != 0)
        return Result::inputs;
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const std::less<const std::byte *> before;
    if (before(stack->data(), cursor.data() + cursor.size()) &&
        before(cursor.data(), stack->data() + stack->size())) return Result::inputs;
    Query q{{owner.bank, *stack}, cursor, args, sp};
    const Word sum = seats::sum(q, q, args.index);
    if (!q.valid) return Result::inputs;

    const Word depth = q.mask ? 40 : q.asked ? 36 : 28;
    if (!owner.unwatched(owner.receipts, sp - depth, depth + 12)) return Result::writes;
    const std::array ranges{Range{sp-depth, depth}, Range{sp+8, 4}};
    Window window(owner.bank, std::span(ranges).first(q.through_vehicle ? 2u : 1u), owner.serial,
                  std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return Result::writes;

    // All stores remain in source order, even the overwritten ECX save.
    // The caller already published its two arguments, HUD field and CALL.
    const auto write = [&](Word at, Word value) {
        if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    write(sp-4, args.handle);
    write(sp-8, s.gp[3]);
    write(sp-12, s.gp[5]);
    write(sp-16, s.gp[6]);
    write(sp-20, s.gp[7]);
    write(sp-4, q.local);
    write(sp-24, 0x1059f4);
    write(sp-28, 0);
    if (q.asked) {
        write(sp-32, q.team_handle);
        write(sp-36, 0x10b147);
        if (q.mask) write(sp-40, args.index);
    }
    if (q.through_vehicle) write(sp+8, q.vehicle);
    s.gp[0] = sum;
    s.gp[1] = q.local;
    s.gp[2] = q.edx;
    s.gp[4] = sp + 12;
    s.flags = q.flags;
    s.fp.status = s.fp.word();
    owner.cursor = q.last_added ? 0x105bf0u : 0x105c08u;
    if (stats) {
        stats->team += q.asked;
        stats->mask += q.mask;
        stats->linked += q.linked_result;
        stats->vehicle += q.through_vehicle;
        stats->stores += window.writes();
    }
    return Result::done;
}

template<class World> class Scope {
    const Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *pc, Arguments args) {
        return static_cast<const Scope *>(p)->invoke(s, pc, args);
    }};
    bool invoke(State &s, Word *cursor, Arguments a) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, services_, s, cursor) ||
            owner_.cursor != site || s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = reserve(owner_, s, a, stats);
        if (stats) {
            switch (result) {
            case Result::inputs: ++stats->inputs; break;
            case Result::writes: ++stats->writes; break;
            case Result::done: ++stats->direct; break;
            }
        }
        return result == Result::done;
#else
        return false;
#endif
    }
public:
    Scope(const Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
          const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_hud_reserve
