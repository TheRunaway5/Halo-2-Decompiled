#pragma once

#include "physics/runtime/native_tu15_frame_wake_chain.hpp"
#include "gameplay/objects/native_tu15_wake_chain.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>

namespace halo2::native_frame_wake_chain {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long awake{}, no_object{}, woken{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wake chain: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "awake=%llu no_object=%llu woken=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, awake, no_object, woken, stores);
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
                "HALO2_REFERENCE_FRAME_WAKE_CHAIN", "HALO2_REFERENCE_WAKE_CHAIN",
                "HALO2_VERIFY_WAKE_CHAIN", "HALO2_REFERENCE_OBJECT_PLACEMENT",
                "HALO2_VERIFY_OBJECT_PLACEMENT", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

using Branch = native_wake_chain_detail::Branch;
namespace logic = native_wake_chain;

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    const Word stack_bytes = r.tail ? 8u : 12u;
    if (top < stack_bytes || (top & 3u) || top - stack_bytes < o.low ||
        (r.tail ? (std::uint64_t(top) + 4u > o.high) : (top > o.high)) ||
        r.handle != r.gp[0] || std::endian::native != std::endian::little)
        return Result::inputs;
    const auto stack = o.bank.try_write_extent(top - stack_bytes, stack_bytes);
    if (!stack) return Result::inputs;
    const auto separate = [state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        const std::less<const std::byte *> before;
        const auto disjoint = [&](Bytes v) {
            return !before(bytes.data(), v.data() + v.size()) || !before(v.data(), bytes.data() + bytes.size());
        };
        return disjoint(state) && disjoint(caller) && disjoint(pc);
    };
    if (!separate(*stack)) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    if (r.tail) {
        const auto ret_slot = o.bank.try_read_view(top, 4u);
        if (!ret_slot || !separate(*ret_slot) || overlaps(*ret_slot, *stack))
            return Result::inputs;
    }

    constexpr unsigned kMaxChain = 2u;
    std::array<Bytes, 64u> read_views{};
    unsigned read_count = 0u;
    bool valid = true;
    const auto read = [&](Word address, unsigned width) -> Word {
        if (!valid || address > 0u - width || read_count >= read_views.size()) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, width))
            field = {p->bytes + (address & 4095u), width};
        else
            field = o.bank.try_read_view(address, width).value_or(Bytes{});
        if (field.size() != width || !separate(field) || overlaps(field, *stack)) {
            valid = false;
            return 0u;
        }
        read_views[read_count++] = field;
        Word value{};
        std::memcpy(&value, field.data(), width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, address, width);
#endif
        return value;
    };

    Registers gp = r.gp;
    auto fl = s.flags;
    using namespace native_object_tick_detail::boundary;
    std::uint64_t hit = 0u;

    gp[edx] = gp[eax];
    const Word table = read(logic::globals::object_headers, 4);
    gp[esi] = table;
    const Word data = read(table + offsetof(logic::DataArray, data), 4);
    gp[ecx] = data;
    gp[edx] = fl.logic(gp[edx] & 0xffffu, 4) * 3u;
    const Word first_addr = data + gp[edx] * 4u + offsetof(logic::ObjectHeader, flags);
    const Word first_flags = read(first_addr, 1);
    fl.logic(first_flags & logic::header_flags::awake, 1);

    struct FlagWrite { Word address; std::uint8_t value; Bytes view; };
    std::array<FlagWrite, kMaxChain> writes{};
    unsigned write_count = 0u;

    if (first_flags & logic::header_flags::awake) {
        hit |= std::uint64_t{1} << unsigned(Branch::awake);
    } else {
        fl.minus(gp[eax], logic::none, 4);
        if (gp[eax] == logic::none) {
            hit |= std::uint64_t{1} << unsigned(Branch::no_object);
        } else {
            Word current = gp[eax];
            Word current_data = data;
            while (current != logic::none) {
                if (!valid || write_count >= kMaxChain) return Result::inputs;
                gp[eax] = fl.shift(fl.logic(current & 0xffffu, 4) * 3u, 2u, 4);
                const Word faddr = current_data + gp[eax] + offsetof(logic::ObjectHeader, flags);
                const Word fval = read(faddr, 1);
                gp[ecx] = faddr;
                const std::uint8_t updated = std::uint8_t(fl.logic((fval | logic::header_flags::awake) & 0xffu, 1));
                set_low_byte(gp[ebx], updated);
                const auto fview = o.bank.try_write_extent(faddr, 1u);
                if (!fview || !separate(*fview) || overlaps(*fview, *stack)) return Result::inputs;
                // Require no duplicate or aliased flag byte writes across the chain.
                for (unsigned k = 0; k < write_count; ++k)
                    if (overlaps(*fview, writes[k].view)) return Result::inputs;
                writes[write_count++] = {faddr, updated, *fview};

                current_data = read(table + offsetof(logic::DataArray, data), 4);
                gp[ecx] = current_data;
                const Word obj = read(current_data + gp[eax] + offsetof(logic::ObjectHeader, object), 4);
                gp[eax] = obj;
                const Word parent = read(obj + logic::object_parent, 4);
                gp[eax] = parent;
                fl.minus(parent, logic::none, 4);
                current = parent;
            }
            // Ensure none of the heap flag-byte writes alias any pointer/table/object read in the chain.
            // (The 1-byte flag reads themselves at faddr match writes[k].address and are intentionally updated.)
            for (unsigned w = 0; w < write_count; ++w) {
                for (unsigned rv = 0; rv < read_count; ++rv) {
                    if (read_views[rv].size() == 1u && read_views[rv].data() == writes[w].view.data())
                        continue;
                    if (overlaps(writes[w].view, read_views[rv])) return Result::inputs;
                }
            }
            hit |= std::uint64_t{1} << unsigned(Branch::woken);
            if (write_count > 1u) hit |= std::uint64_t{1} << unsigned(Branch::next_parent);
            hit |= std::uint64_t{1} << unsigned(Branch::last_parent);
        }
    }
    if (!valid) return Result::inputs;

    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes)) return Result::writes;
    for (unsigned i = 0; i < write_count; ++i)
        if (!o.unwatched(o.receipts, writes[i].address, 1u)) return Result::writes;

    std::array<SourceRuntimeNativeWriteRange, kMaxChain + 1u> ranges{};
    ranges[0] = {top - stack_bytes, stack_bytes};
    for (unsigned i = 0; i < write_count; ++i) ranges[1u + i] = {writes[i].address, 1u};
    {
        using Window = SourceRuntimeNativeWriteWindow;
        Window window(o.bank, {ranges.data(), 1u + write_count}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        Word offset = 4u;
        if (!r.tail) {
            o.cursor = r.site;
            if (!window.store(top - offset, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
            offset += 4u;
        }
        o.cursor = 0xb9390u;
        if (!window.store(top - offset, std::as_bytes(std::span(&r.gp[ebx], 1)))) std::terminate();
        offset += 4u;
        o.cursor = 0xb9393u;
        if (!window.store(top - offset, std::as_bytes(std::span(&r.gp[esi], 1)))) std::terminate();
        for (unsigned i = 0; i < write_count; ++i) {
            o.cursor = 0xb93c8u;
            if (!window.store(writes[i].address, std::as_bytes(std::span(&writes[i].value, 1))))
                std::terminate();
        }
    }
    s.gp = r.gp;
    s.gp[eax] = gp[eax];
    s.gp[ecx] = gp[ecx];
    s.gp[edx] = gp[edx];
    s.gp[esp] = r.tail ? (top + 4u) : top;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = 0xb93dbu;
    native_wake_chain_detail::coverage().fetch_or(hit, std::memory_order_relaxed);
    if (stats) {
        stats->awake += (hit & (std::uint64_t{1} << unsigned(Branch::awake))) != 0u;
        stats->no_object += (hit & (std::uint64_t{1} << unsigned(Branch::no_object))) != 0u;
        stats->woken += write_count > 0u;
        stats->stores += (r.tail ? 2u : 3u) + write_count;
    }
    return Result::completed;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (r.site == 0x110227u ||
            !native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->inputs += result == Result::inputs;
            stats->writes += result == Result::writes;
        }
        return result == Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_wake_chain
