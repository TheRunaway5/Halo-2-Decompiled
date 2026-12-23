#pragma once
#include "halo2/native_tu15_collection_inputs.hpp"
#include "physics/runtime/native_tu15_frame_contact_key.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>

namespace halo2::native_frame_contact_key {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_CONTACT_KEY", "HALO2_REFERENCE_FRAME_WORLD_CONTACTS",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORLD_UPDATE",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (const auto *value = std::getenv(name); value && *value) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, indexed{}, pairs{}, matches{}, arguments{}, stores{}, moving_calls{}, moving_direct{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame contact key: calls=%llu direct=%llu policy=%llu "
                "inputs=%llu writes=%llu indexed=%llu pairs=%llu matches=%llu arguments=%llu stores=%llu moving_calls=%llu moving_direct=%llu\n",
                calls, direct, policy, inputs, writes, indexed, pairs, matches, arguments, stores, moving_calls, moving_direct);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// 22DEF0 passes the two object pairs through EAX, ECX, EDX and EDI.
// Both node pairs are zero extended. Only the contact material and
// the two hierarchy indices are sign extended before comparison.
struct Pair {
    Word first, second;
    bool same(Pair other) const {
        return (first == other.first && second == other.second) ||
               (first == other.second && second == other.first);
    }
};
struct Key {
    Pair objects, nodes;
    Word material, group, hierarchy;
    static Key contact(Bytes fields) {
        return {{load<Word>(fields, 36), load<Word>(fields, 40)},
                {load<std::uint16_t>(fields, 44), load<std::uint16_t>(fields, 46)},
                Word(std::int32_t(load<std::int8_t>(fields, 13))), load<std::uint8_t>(fields, 14),
                Word(std::int32_t(load<std::int16_t>(fields, 156)))};
    }
    static Key candidate(Bytes fields) {
        return {{load<Word>(fields, 4), load<Word>(fields, 16)},
                {load<std::uint16_t>(fields, 12), load<std::uint16_t>(fields, 24)},
                load<Word>(fields, 52), load<std::uint8_t>(fields, 56),
                Word(std::int32_t(load<std::int16_t>(fields, 58)))};
    }
};

struct Comparison {
    Key contact, candidate;
    bool indexed = contact.group && candidate.group;
    bool pairs = !contact.group && !candidate.group && contact.objects.same(candidate.objects);

    // All three routines are integer-only. In this sealed interval
    // 22E000 has no services and its six stores are disjoint from the
    // four arguments consumed at 22E0AB..22E0B9 on a successful match.
    bool run(State &s, auto &window, Word &cursor) const {
        const auto store = [&](Word pc, Word at, Word value) {
            cursor = pc;
            if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        auto &[a, c, d, b, sp, bp, si, di] = s.gp;
        const Word top = sp;
        store(0x22def0, top - 4, c);
        store(0x22defc, top - 8, bp);
        store(0x22defd, top - 12, di);
        store(0x22defe, top - 16, candidate.hierarchy);
        store(0x22deff, top - 20, contact.hierarchy);
        store(0x22df13, top - 4, candidate.objects.first);
        store(0x22df17, top - 24, candidate.group);
        store(0x22df1b, top - 28, contact.group);
        store(0x22df20, top - 32, candidate.material);
        store(0x22df21, top - 36, contact.material);
        store(0x22df2e, top - 40, candidate.nodes.second);
        store(0x22df35, top - 44, candidate.nodes.first);
        store(0x22df3c, top - 48, contact.nodes.second);
        store(0x22df3f, top - 52, contact.nodes.first);
        store(0x22df43, top - 56, candidate.objects.first);
        store(0x22df44, top - 60, 0x22df49);
        store(0x22e044, top - 64, b);
        store(0x22e04b, top - 68, si);
        if (pairs) {
            store(0x22e09a, top - 72, candidate.nodes.second);
            store(0x22e09f, top - 76, candidate.nodes.first);
            store(0x22e0a0, top - 80, contact.nodes.second);
            store(0x22e0a1, top - 84, contact.nodes.first);
            store(0x22e0a2, top - 88, 0x22e0a7);
            store(0x22e010, top - 92, candidate.objects.first);
        }
        c = bp = candidate.objects.second;
        di = contact.objects.second;
        d = contact.objects.first;
        a = candidate.objects.first;
        bool same = false;
        if (indexed || pairs) {
            a = candidate.nodes.first;
            c = contact.nodes.first;
            d = contact.nodes.second;
            same = contact.nodes.same(candidate.nodes);
            if (pairs && same) {
                c = contact.hierarchy;
                same = c == candidate.hierarchy;
                if (same) {
                    d = contact.material;
                    same = d == candidate.material;
                }
            }
        }
        // Success leaves an equal CMP. Failure ends with XOR AL,AL.
        // Both clear carry, auxiliary carry, overflow and sign.
        s.flags.logic(0, 1);
        s.set(0, Word(same), 1, 0);
        sp = top - 12;
        s.fp.status = s.fp.word();
        cursor = same ? 0x22e0c3 : 0x22e0ca;
        return same;
    }
};

inline bool overlaps(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

template<class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    Word parent_stack_{};
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word *cursor) {
        return static_cast<const Scope *>(self)->invoke(s, cursor);
    }};
    bool invoke(State &s, Word *cursor) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [stats](auto reason) {
            if (stats) ++(stats->*reason);
            return false;
        };
        const auto controls = parent_stack_ ?
            native_motion_transfer::admit<World, 2>(world_, owner_, services_, s, cursor) :
            native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        if (!controls || std::endian::native != std::endian::little)
            return decline(&Counts::policy);
        const auto &g = s.gp;
        const Word sp = g[4];
        if ((sp & 3u) || sp < 92 || sp - 92 < owner_.low || sp > owner_.high ||
            (parent_stack_ && std::uint64_t(sp) + 8 > parent_stack_))
            return decline(&Counts::inputs);
        const auto frame = owner_.bank.try_read_view(sp - 92, 92);
        if (!frame) return decline(&Counts::inputs);
        const native_frame_inputs::Inputs view{owner_.bank, *frame};
        const auto contact = view.view(g[3], 158);
        const auto candidate = view.view(g[6], 60);
        const auto position = std::as_bytes(std::span(cursor, 1));
        if (contact.empty() || candidate.empty() || overlaps(*frame, position) ||
            overlaps(contact, position) || overlaps(candidate, position))
            return decline(&Counts::inputs);
        const Comparison comparison{Key::contact(contact), Key::candidate(candidate)};
        const Word bytes = comparison.pairs ? 92 : 68;
        if (!owner_.unwatched(owner_.receipts, sp - bytes, bytes)) return decline(&Counts::writes);
        Window window(owner_.bank, Range{sp - bytes, bytes}, owner_.serial,
                      std::array{owner_.receipts}, Window::PinPhysicalPages{});
        if (!window) return decline(&Counts::writes);
        const bool same = comparison.run(s, window, *cursor);
        if (stats) {
            ++stats->direct;
            stats->indexed += comparison.indexed;
            stats->pairs += comparison.pairs;
            stats->matches += same;
            stats->arguments += 11 + 4*comparison.pairs;
            stats->stores += window.writes();
        }
        return true;
#else
        (void)s; (void)cursor;
        return false;
#endif
    }
    // A convex confirmation already owns the provider slot. Use its live
    // child stack only for this comparison, without publishing a second scope.
    Scope(const Owner &frame, const Services &services, const World &world, Word parent_sp)
        : owner_(frame), services_(services), world_(world), parent_stack_(parent_sp) {}
public:
    static bool moving(const Owner &frame, const Services &services, const World &world,
                       const State &parent, State &s, Word *cursor) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_MOVING_CONTACT_KEY") ||
            std::getenv("HALO2_REFERENCE_CONVEX_PROCESS_PREFIX_2F8B60") ||
            std::getenv("HALO2_VERIFY_CONVEX_PROCESS_PREFIX_2F8B60") ||
            std::getenv("HALO2_REFERENCE_CONTACT_CACHE_UPDATE_30CD00") ||
            std::getenv("HALO2_VERIFY_CONTACT_CACHE_UPDATE_30CD00") ||
            std::getenv("HALO2_REFERENCE_CONTACT_PROPERTIES");
        if (disabled || reference()) return false;
        auto *stats = metrics();
        if (stats) ++stats->moving_calls;
        if (!native_motion_transfer::admit<World, 2>(world, frame, services, parent, cursor)) {
            if (stats) { ++stats->calls; ++stats->policy; }
            return false;
        }
        const Scope child(frame, services, world, parent.gp[4]);
        const bool direct = child.invoke(s, cursor);
        if (stats) stats->moving_direct += direct;
        return direct;
#else
        (void)frame; (void)services; (void)world; (void)parent; (void)s; (void)cursor;
        return false;
#endif
    }
    Scope(Owner frame, const Services &services, const World &world)
        : owner_(frame), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    // The island integration callers enter 304350 one level below the frame.
    // Limit this permit to their synchronous typed packet and its child stack.
    Scope(Owner frame, const Services &services, const World &world,
          const NativeTu15CollectionInputs &collection, const SourcePhysicsWorldRuntimeAbi &entry)
        : Scope(frame, services, world) {
        if (world.execution_depth != 2 || !entry.floating_point || entry.x87_depth || entry.active_mmx ||
            !collection.stack || (collection.stack & 3u) || collection.stack != entry.gp[4] ||
            collection.receiver != entry.gp[1] || collection.stack < frame.low ||
            std::uint64_t(collection.stack) + 20 > frame.high) {
            Provider::current = nullptr;
            return;
        }
        parent_stack_ = collection.stack;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_contact_key
