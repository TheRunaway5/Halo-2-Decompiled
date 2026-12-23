#pragma once

#include "physics/runtime/native_tu15_frame_effect_iterator.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"

namespace halo2::native_frame_effect_transfer {
struct IteratorCounts : native_frame_effect_systems::Reads {
    unsigned long long calls{}, direct{}, declined{}, clusters{}, colors{}, sounds{}, stores{}, returns{};
    ~IteratorCounts() {
        if (calls) std::fprintf(stderr,
            "Native effect iterator transfer: calls=%llu direct=%llu declined=%llu clusters=%llu colors=%llu "
            "sounds=%llu stores=%llu returns=%llu cursors=%llu modes=%llu effects=%llu\n",
            calls, direct, declined, clusters, colors, sounds, stores, returns,
            (unsigned long long)cursors, (unsigned long long)modes, (unsigned long long)effects);
    }
};
inline IteratorCounts *iterator_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local IteratorCounts counts;
    return &counts;
}
inline bool reference_iterator() {
    static const bool disabled = reference("HALO2_REFERENCE_FRAME_EFFECT_TRANSFER") ||
        reference("HALO2_REFERENCE_FRAME_ITERATOR_TRANSFER") ||
        reference("HALO2_REFERENCE_WARM_SCALAR_STORE") ||
        reference("HALO2_REFERENCE_DIRECT_WRITE_FUSION") ||
        reference("HALO2_REFERENCE_WEAPON_EFFECT_LOCATION_ITERATOR");
    return disabled;
}

class IteratorScope : private Stack {
public:
    IteratorScope(Owner owner, const Services &services, const void *world, Validate validate, Iterator::Run run)
        : Stack(owner, services, world, validate, 0), run_(run) {
        Iterator::current = previous_ || !run || reference_iterator() ? nullptr : &provider_;
    }
    ~IteratorScope() { Iterator::current = previous_; }
    IteratorScope(const IteratorScope &) = delete;
    IteratorScope &operator=(const IteratorScope &) = delete;
private:
    Iterator::Run run_;
    const Iterator *previous_ = Iterator::current;
    const Iterator provider_{this,
        [](const void *context, Memory &memory, Iterator::Registers &gp, Word &flags,
           const Services &services, const Observer &observer, Word site, const Owner *creation) {
            return static_cast<const IteratorScope *>(context)->transfer(
                memory, gp, flags, services, observer, site, creation);
        }};

    bool push(Iterator::Registers &gp, Word &flags, Word site, Iterator::Input &input) const {
        const bool colors = site == 0x17e550u;
        const Word top = gp[4];
        // The cluster cursor is a local. The color sampler reuses its
        // second argument after storing the first location at 17E51F.
        if (top < 28u || (!colors && site != 0x17b8deu)) return false;
        const auto *saved = frame(top - 28u, 28u + (colors ? 96u : 16u), gp, flags);
        if (!saved || word(saved + 28u + (colors ? 84u : 12u)) !=
            (colors ? 0x179017u : 0x178ff3u)) return false;
        const Word cursor = top + (colors ? 0x5cu : 8u);
        const Word mode = colors ? 3u : 0u;
        const std::array<Lease::CallWord, 4> words{{
            {site - 8u, mode}, {site - 2u, cursor}, {site - 1u, gp[6]}, {site, site + 5u}}};
        if (!Lease::try_push_call_four(owner_.bank, top, owner_.cursor, words, owner_.serial)) return false;
        gp[colors ? 0 : 2] = cursor;
        gp[4] = top - 16u;
        input = {gp[6], cursor, mode, nullptr};
        return true;
    }
    bool sound(Iterator::Registers &gp, Word &flags, Iterator::Input &input) const {
        // 17A20B stores the cursor between the arguments and the CALL.
        // Both restart paths already performed those writes in order.
        const Word top = gp[4];
        if (top < 12u || gp[2] != top + 36u) return false;
        const auto *saved = frame(top - 12u, 52u, gp, flags);
        if (!saved || word(saved + 12) != 0x17a214u || word(saved + 16) != gp[3] ||
            word(saved + 20) != gp[2] || word(saved + 24) != 3u) return false;
        const Word parent = word(saved + 44);
        if (parent != 0x17902fu && parent != 0x17e04bu && parent != 0x17c53eu) return false;
        input = {gp[3], gp[2], 3u, nullptr};
        return true;
    }
    bool same_owner(const Owner &parent) const {
        return &parent.bank == &owner_.bank && &parent.serial == &owner_.serial &&
            parent.receipts == owner_.receipts && &parent.cursor == &owner_.cursor &&
            parent.low == owner_.low && parent.high == owner_.high && parent.unwatched == owner_.unwatched;
    }
    bool transfer(Memory &m, Iterator::Registers &gp, Word &flags, const Services &s,
                  const Observer &o, Word site, const Owner *creation) const {
        auto *stats = iterator_metrics();
        if (stats) ++stats->calls;
        const auto decline = [stats] {
            if (stats) ++stats->declined;
            return false;
        };
        Iterator::Input input{};
        const bool restart = site == 0x17a20fu;
        if (!permitted(m, flags, o, s) ||
            (creation && (!restart || run_ != Iterator::run || !same_owner(*creation))) ||
            !(restart ? sound(gp, flags, input) : push(gp, flags, site, input))) return decline();

        if (restart) {
            const std::array ranges{SourceRuntimeNativeWriteRange{gp[4] - 12u, 52u}};
            const std::array inert{owner_.receipts};
            if (creation) {
                // Creation closed its 56-byte window before CALL. Its pushes
                // need not have warmed scalar dispatch. Recheck this subset
                // for the selector's three saves and the cursor at ESP+36.
                // Mode 3 accepts the first node and cannot recurse or call out.
                SourceRuntimeNativeWriteWindow stack(owner_.bank, ranges, owner_.serial, inert);
                if (!stack) return decline();
                input.sound_stack = &stack;
                return run(m, gp, flags, s, o, site, stats, input);
            }
            const auto lease = Lease::for_call_boundary(owner_.bank, ranges, owner_.serial, inert);
            if (!lease) return decline();
        }
        return run(m, gp, flags, s, o, site, stats, input);
    }
    bool run(Memory &m, Iterator::Registers &gp, Word &flags, const Services &s,
             const Observer &o, Word site, IteratorCounts *stats, Iterator::Input &input) const {
        const bool restart = site == 0x17a20fu;
        if (stats) {
            ++stats->direct;
            stats->clusters += site == 0x17b8deu;
            stats->colors += site == 0x17e550u;
            stats->sounds += restart;
            stats->stores += restart ? 0u : 4u;
            input.reads = stats;
        }
        gp[0] = run_(m, gp, flags, s, o, input);
        if (stats) ++stats->returns;
        return true;
    }
};
} // namespace halo2::native_frame_effect_transfer
