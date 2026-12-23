#pragma once

#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "gameplay/objects/native_tu15_wake_tree.hpp"
#include "gameplay/objects/native_tu15_wake_children.hpp"
#include "gameplay/objects/native_tu15_wake_chain.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_wake_tree {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, declined_complex{}, inputs{}, writes{};
    unsigned long long childless{}, with_children{}, active_marked{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wake tree: calls=%llu direct=%llu policy=%llu complex=%llu inputs=%llu writes=%llu "
            "childless=%llu with_children=%llu active=%llu stores=%llu\n",
            calls, direct, policy, declined_complex, inputs, writes, childless, with_children, active_marked, stores);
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
                "HALO2_REFERENCE_FRAME_WAKE_TREE", "HALO2_REFERENCE_WAKE_TREE",
                "HALO2_VERIFY_WAKE_TREE", "HALO2_REFERENCE_WAKE_CHAIN",
                "HALO2_VERIFY_WAKE_CHAIN", "HALO2_REFERENCE_OBJECT_MOTION_TAIL",
                "HALO2_VERIFY_OBJECT_MOTION_TAIL", "HALO2_REFERENCE_FRAME_WORDS",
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

namespace logic = native_wake_tree;
enum class Result { completed, complex, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr unsigned kMaxChildren = 4u;
    constexpr Word kMaxStack = 52u;
    const auto top = r.gp[4];
    if (top < kMaxStack || (top & 3u) || top - kMaxStack < o.low || top > o.high ||
        r.handle != r.gp[0] || std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_max = o.bank.try_write_extent(top - kMaxStack, kMaxStack);
    if (!stack_max) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack_max)) return Result::inputs;

    std::array<Bytes, 48> read_views{};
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
        if (field.size() != width || !separate(field) || overlaps(field, *stack_max)) {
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

    const Word table = read(logic::globals::object_headers, 4u);
    if (!valid || table > 0xffffffbbu) return Result::inputs;
    const Word datums = read(table + offsetof(logic::DataArray, data), 4u);
    const Word root_off = (r.handle & 0xffffu) * Word(sizeof(logic::ObjectHeader));
    if (!valid || std::uint64_t(datums) + root_off + sizeof(logic::ObjectHeader) > 0x100000000ull)
        return Result::inputs;
    const Word root_hdr = datums + root_off;
    const Word root_flags = read(root_hdr + offsetof(logic::ObjectHeader, flags), 1u);
    if (!valid) return Result::inputs;
    if (root_flags & logic::header_flags::indirect) return Result::complex;

    const bool active = (root_flags & logic::header_flags::active) != 0u;
    if (active && !(root_flags & native_wake_chain::header_flags::awake)) return Result::complex;

    const Word root_obj = read(root_hdr + offsetof(logic::ObjectHeader, object), 4u);
    const Word root_type = read(root_hdr + offsetof(logic::ObjectHeader, type), 1u);
    if (!valid || root_obj > 0xffffffecu) return Result::inputs;
    const bool root_woken = ((1u << (root_type & 31u)) & logic::woken_types) != 0u;
    if (root_woken && !(root_flags & native_wake_chain::header_flags::awake)) return Result::complex;

    const Word first_child = read(root_obj + logic::first_child, 4u);
    if (!valid) return Result::inputs;

    struct ChildStep {
        Word handle, hdr, obj, type;
        bool woken;
    };
    std::array<ChildStep, kMaxChildren> children{};
    unsigned child_count = 0u;
    Word cur = first_child;
    while (cur != logic::none) {
        if (child_count >= kMaxChildren) return Result::complex;
        const Word coff = (cur & 0xffffu) * Word(sizeof(logic::ObjectHeader));
        if (std::uint64_t(datums) + coff + sizeof(logic::ObjectHeader) > 0x100000000ull)
            return Result::inputs;
        const Word chdr = datums + coff;
        const Word cobj = read(chdr + offsetof(logic::ObjectHeader, object), 4u);
        const Word ctype = read(chdr + offsetof(logic::ObjectHeader, type), 1u);
        const bool cwoken = ((1u << (ctype & 31u)) & logic::woken_types) != 0u;
        if (cwoken) {
            const Word cflags = read(chdr + offsetof(logic::ObjectHeader, flags), 1u);
            if (!valid) return Result::inputs;
            if (!(cflags & native_wake_chain::header_flags::awake)) return Result::complex;
        }
        if (!valid || cobj > 0xffffffecu) return Result::inputs;
        const Word grandchild = read(cobj + logic::first_child, 4u);
        if (!valid) return Result::inputs;
        if (grandchild != logic::none) return Result::complex;
        const Word next_sib = read(cobj + logic::next_sibling, 4u);
        if (!valid) return Result::inputs;
        children[child_count++] = {cur, chdr, cobj, ctype, cwoken};
        cur = next_sib;
    }

    // Track exact final stack image (index k = top - 4*(k+1)).
    std::array<Word, 13> sw{};
    unsigned max_words = 0u;
    const auto set_sw = [&](unsigned depth_words, Word val) {
        sw[depth_words - 1u] = val;
        if (depth_words > max_words) max_words = depth_words;
    };
    set_sw(1u, r.resume);
    set_sw(2u, r.gp[3]);
    set_sw(3u, r.gp[6]);
    set_sw(4u, r.gp[7]);
    if (active) {
        set_sw(5u, 0xbda93u);
        set_sw(6u, datums);
        set_sw(7u, r.handle);
    }
    // 0xbda97: PUSH handle; 0xbda98: CALL be7e0; 0xbe7fb: PUSH esi (handle)
    set_sw(5u, r.handle);
    set_sw(6u, 0xbda9du);
    set_sw(7u, r.handle);
    if (root_woken) {
        set_sw(8u, 0xbe816u);
        set_sw(9u, datums);
        set_sw(10u, root_obj);
    }
    bool any_child_woken = false;
    for (unsigned i = 0u; i < child_count; ++i) {
        const auto &c = children[i];
        set_sw(8u, c.handle);
        set_sw(9u, 0xbe83cu);
        set_sw(10u, c.hdr);
        if (c.woken) {
            any_child_woken = true;
            set_sw(11u, 0xbe816u);
            set_sw(12u, datums);
            set_sw(13u, c.obj);
        }
    }

    const Word stack_bytes = 4u * max_words;
    const Word flag_addr = root_hdr + offsetof(logic::ObjectHeader, flags);
    std::uint8_t updated_flags = std::uint8_t((root_flags | logic::header_flags::moved) & 0xffu);
    if (active) {
        const auto fview = o.bank.try_write_extent(flag_addr, 1u);
        if (!fview || !separate(*fview) || overlaps(*fview, *stack_max)) return Result::inputs;
        for (unsigned i = 0u; i < read_count; ++i) {
            if (read_views[i].size() == 1u && read_views[i].data() == fview->data()) continue;
            if (overlaps(*fview, read_views[i])) return Result::inputs;
        }
    }

    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes)) return Result::writes;
    if (active && !o.unwatched(o.receipts, flag_addr, 1u)) return Result::writes;

    {
        using Window = SourceRuntimeNativeWriteWindow;
        std::array<SourceRuntimeNativeWriteRange, 2> ranges{};
        ranges[0] = {top - stack_bytes, stack_bytes};
        const std::size_t rcount = active ? 2u : 1u;
        if (active) ranges[1] = {flag_addr, 1u};
        Window window(o.bank, {ranges.data(), rcount}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        for (unsigned k = 0u; k < max_words; ++k) {
            o.cursor = k == 0u ? r.site : 0xbda50u;
            if (!window.store(top - 4u * (k + 1u), std::as_bytes(std::span(&sw[k], 1)))) std::terminate();
        }
        if (active) {
            o.cursor = 0xbda93u;
            if (!window.store(flag_addr, std::as_bytes(std::span(&updated_flags, 1)))) std::terminate();
        }
    }

    s.gp = r.gp;
    if (child_count == 0u) {
        s.gp[0] = r.handle;
        s.gp[1] = logic::none;
        s.gp[2] = root_woken ? ((r.handle & 0xffffu) * 3u) : (1u << (root_type & 31u));
    } else {
        const auto &last = children[child_count - 1u];
        s.gp[0] = last.obj;
        s.gp[1] = logic::none;
        s.gp[2] = last.woken ? ((last.handle & 0xffffu) * 3u) : (1u << (last.type & 31u));
    }
    s.flags.minus(logic::none, logic::none, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0xbdaa0u;

    // Update coverage masks to match reference execution.
    std::uint64_t wt_cov = std::uint64_t{1} << unsigned(native_wake_tree_detail::Branch::direct);
    wt_cov |= std::uint64_t{1} << unsigned(active ? native_wake_tree_detail::Branch::active
                                                  : native_wake_tree_detail::Branch::inactive);
    native_wake_tree_detail::wake_coverage().fetch_or(wt_cov, std::memory_order_relaxed);

    std::uint64_t wc_cov = std::uint64_t{1} << unsigned(root_woken ? native_wake_children_detail::Branch::woken_type
                                                                   : native_wake_children_detail::Branch::other_type);
    if (child_count == 0u) {
        wc_cov |= std::uint64_t{1} << unsigned(native_wake_children_detail::Branch::no_children);
    } else {
        wc_cov |= std::uint64_t{1} << unsigned(native_wake_children_detail::Branch::no_children);
        wc_cov |= std::uint64_t{1} << unsigned(native_wake_children_detail::Branch::last_child);
        if (child_count > 1u)
            wc_cov |= std::uint64_t{1} << unsigned(native_wake_children_detail::Branch::next_child);
        for (unsigned i = 0u; i < child_count; ++i)
            wc_cov |= std::uint64_t{1} << unsigned(children[i].woken ? native_wake_children_detail::Branch::woken_type
                                                                     : native_wake_children_detail::Branch::other_type);
    }
    native_wake_children_detail::children_coverage().fetch_or(wc_cov, std::memory_order_relaxed);
    if (active || root_woken || any_child_woken)
        native_wake_chain_detail::coverage().fetch_or(
            std::uint64_t{1} << unsigned(native_wake_chain_detail::Branch::awake), std::memory_order_relaxed);

    if (stats) {
        stats->childless += child_count == 0u;
        stats->with_children += child_count > 0u;
        stats->active_marked += active;
        stats->stores += max_words + (active ? 1u : 0u);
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
        if (r.site == 0x11022eu ||
            !native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->declined_complex += result == Result::complex;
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
} // namespace halo2::native_frame_wake_tree
