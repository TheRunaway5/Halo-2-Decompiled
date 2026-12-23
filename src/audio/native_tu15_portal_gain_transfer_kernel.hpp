#pragma once

#include "audio/native_tu15_object_sound_request_kernel.hpp"
#include "audio/native_tu15_portal_gain_transfer.hpp"
#include <cstring>

namespace halo2::native_portal_gain_transfer {

struct Counts {
    unsigned long long calls{}, direct{}, stores{}, inputs{}, returns{}, declined{};
    ~Counts() {
        std::fprintf(stderr, "Native frame portal gain: calls=%llu direct=%llu stores=%llu "
                     "inputs=%llu returns=%llu declined=%llu\n", calls, direct, stores, inputs, returns, declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counters;
    return &counters;
}

template<class World>
class Scope {
    using Owner = native_frame_tick::Owner;
    using Services = native_object_sound_transfer::Services;
    using Request = native_object_sound_transfer::RequestProvider;
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Word frame_sp_;
    const Request *request_ = Request::current;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *context, State &s, Word *cursor, const Registers &gp,
                                     const Flags &flags, Inputs args) {
        return static_cast<const Scope *>(context)->enter(s, cursor, gp, flags, args);
    }};

    bool enter(State &s, Word *cursor, const Registers &gp, const Flags &flags, Inputs args) const {
        if (Request::current != request_) return false;
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto *pc = s.immutable_cursor.cursor;
        if (&s.memory != &owner_.bank || &s.services != &services_ || s.observe || s.active_mmx ||
            s.fp.count || (s.other_flags & 0x400u) || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            !owner_.receipts || !owner_.unwatched || cursor != &owner_.cursor || *cursor != 0x140be6u ||
            pc != &services_.instruction_cursor || pc->position != cursor || !s.has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !services_.instruction || !pc->callback_type || pc->executor != std::this_thread::get_id() ||
            services_.instruction.target_type() != *pc->callback_type || !services_.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services_) ||
            world_.execution_depth || world_.nested_caller_frame || !world_.loop_sound_request_observer ||
            !World::valid_frame_transfer(&world_, owner_, services_)) return decline();

        // At 140BE8 the four saves in 140BC0 and the four words at
        // 14094C..140951 are below 140910's 104h-byte local frame. Both
        // 19077F and 190CDF pass &local[38h], followed at 238h by indices.
        constexpr Word sort = 0x10u + 0x10u + 0x104u;
        constexpr Word gains = sort + 0x10u + 0x38u;
        constexpr Word count = (0x238u - 0x38u) / 4u;
        constexpr Word end = gains + count * 4u;
        const Word top = gp[4];
        if (std::endian::native != std::endian::little || (top & 3u) || top < 16u || top - 16u < owner_.low ||
            frame_sp_ > owner_.high || std::uint64_t(top) + end > frame_sp_ ||
            args.gains != top + gains || args.best >= count || args.candidate >= count ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u)) return decline();

        // Only read the indirect CALL target ahead of the three pushes
        // within one ordinary extent disjoint from the live cursor. The
        // gain loads stay after all four stores and cannot fault here.
        const auto stack = owner_.bank.try_write_extent(top - 16u, end + 16u);
        if (!stack) return decline();
        const auto first = reinterpret_cast<std::uintptr_t>(stack->data());
        const auto address = reinterpret_cast<std::uintptr_t>(cursor);
        if (address < first + stack->size() && first < address + sizeof(Word)) return decline();
        const auto read = [&](Word offset) {
            Word value;
            std::memcpy(&value, stack->data() + 16u + offset, sizeof(value));
            return value;
        };
        if (read(0x18u) != 0x18dc40u || read(0x10u) != 0x140956u ||
            (read(sort) != 0x190784u && read(sort) != 0x190ce4u)) return decline();

        std::uint16_t control, status;
        asm volatile("fnstcw %0\n\tfnstsw %1" : "=m"(control), "=m"(status) :: "memory");
        const auto mxcsr = _mm_getcsr();
        if ((control & 63u) != 63u || (mxcsr & 0x1f80u) != 0x1f80u || (status & 0x80u)) return decline();
        using Lease = SourceRuntimeNativeWriteLease;
        using Store = Lease::CallWord;
        if (!Lease::try_push_call_four(owner_.bank, top, *cursor,
                {Store{0x140be8u, args.gains}, Store{0x140be9u, args.best},
                 Store{0x140beau, args.candidate}, Store{0x140bebu, 0x140befu}}, owner_.serial)) return decline();

        // 18DC40 uses MOVSS and COMISS/JBE. Leave MXCSR's new sticky
        // status live, including for NaNs. RET 12 restores top and
        // leaves the entire call frame in the source bank.
        const auto gain = [&](Word index) { return _mm_set_ss(std::bit_cast<float>(read(gains + 4u * index))); };
        s.gp = gp;
        s.flags = flags;
        s.fp.status = s.fp.word();
        s.gp[1] = args.candidate;
        s.gp[2] = args.best;
        s.xmm[0] = gain(args.candidate);
        Flags compared{};
        compared.scalar_compare(s.xmm[0], gain(args.best), false);
        s.gp[0] = !compared.cf && !compared.zf;
        if (stats) {
            ++stats->direct;
            stats->stores += 4u;
            stats->inputs += 3u;
            ++stats->returns;
        }
        return true;
#else
        return decline();
#endif
    }

public:
    Scope(Owner owner, const Services &services, const World &world, Word frame_sp)
        : owner_(owner), services_(services), world_(world), frame_sp_(frame_sp) {
        Provider::current = request_ && !previous_ ? &provider_ : nullptr;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_portal_gain_transfer
