#pragma once
#include "physics/runtime/native_tu15_frame_channel_position.hpp"
#include "physics/runtime/native_tu15_frame_descriptor_nodes_kernel.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "gameplay/units/native_tu15_animation_fraction.hpp"
#include "gameplay/units/native_tu15_animation_clamp.hpp"
#include "gameplay/animation/native_tu15_event_window.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_channel_position {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
using native_frame_inputs::Bytes;
namespace nodes = native_frame_descriptor_nodes;
namespace fraction = native_animation_fraction_detail;
namespace clamp = native_animation_clamp_detail;
namespace events = native_event_window_detail;
using native_frame_inputs::load;

struct Counts {
    unsigned long long calls{}, positions{}, clamps{}, policy{}, inputs{}, descriptor{}, writes{}, requests{},
        reuses{}, stores{}, faults{};
    ~Counts() {
        if (calls)
            std::fprintf(
                stderr,
                "Native animation positions: calls=%llu positions=%llu clamps=%llu policy=%llu inputs=%llu "
                "descriptor=%llu writes=%llu requests=%llu reuses=%llu stores=%llu faults=%llu\n",
                calls, positions, clamps, policy, inputs, descriptor, writes, requests, reuses, stores, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool overlap(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}

// The graph, links and resource bits must be independent of every store
// between 1CE8F6, 1CE839 and 1CEC91, including aliased host allocations.
struct Inputs {
    const SourceRuntimeMemory &bank;
    Bytes stack, channel, cursor, state;
    Bytes view(Word at, std::size_t count) const {
        const auto bytes = bank.try_read_view(at, count);
        if (!bytes || overlap(*bytes, stack) || overlap(*bytes, channel) || overlap(*bytes, cursor) ||
            overlap(*bytes, state))
            return {};
        return *bytes;
    }
};

// Nothing here outlives one call. In particular the 1E5C80 resource check
// can change the graph between calls even for the same channel and key.
struct Selection {
    Word channel, top;
    nodes::Query query{};
    nodes::Answer answer{};
    Word saved{}, linked{};
    Word table{}, tag{};
    Bytes node{}, events{};
    Word event_base{}, count{};
    bool resolve(const Inputs &in) {
        const auto key = load<Word>(in.channel, 4);
        if ((key >> 16) == 0xffff) return false;
        const auto tags = in.view(0x4f0414u, 4);
        if (tags.empty()) return false;
        table = load<Word>(tags);
        tag = table + ((load<Word>(in.channel) & 0xffffu) << 4) + 8u;
        const auto graph = in.view(tag, 4);
        if (graph.empty()) return false;
        query = {load<Word>(graph), key, 0};
        if (!nodes::resolve(in, query, answer, saved, linked)) return false;
        node = in.view(answer.node, 0x54);
        if (node.empty()) return false;
        count = load<Word>(node, 0x4cu);
        if (std::bit_cast<std::int32_t>(count) <= 0) return true;
        event_base = load<Word>(node, 0x50u);
        const auto extent = std::uint64_t(count) * 4u;
        if (std::uint64_t(event_base) + extent > 0x100000000ull) return false;
        events = in.view(event_base, extent);
        return !events.empty();
    }
};

struct Packet {
    const Selection &a;
    const Inputs &in;
    Window &window;
    Word &pc;
    Counts *stats;
    Word argument;
    bool delivered{};
    void put(Word site, Word address, unsigned bytes, Word value) {
        pc = site;
        window.store_channel(address, std::as_bytes(std::span(&value, 1)).first(bytes));
        if (address == a.top + 4) argument = value;
    }
    template <class Frame> Word lookup(Frame &frame, Word resume) {
        auto &g = frame.gp;
        // Reissue every source stack word with the registers live at this
        // call. Preserve the original logical store count in this unobserved window.
        const auto words = nodes::stack_words(g, {a.query.descriptor, a.query.animation, resume}, a.answer);
        window.store_channel_words(g[4] - 8 - a.saved * 4, std::span(words).subspan(7 - a.saved));
        pc = 0x1e31d3u;
        if (auto *n = nodes::metrics()) {
            ++n->typed;
            n->record(resume, true);
            if (!delivered) n->linked += a.linked;
            n->words += a.saved + 2;
            ++n->batches;
        }
        if (stats) {
            ++stats->requests;
            stats->reuses += delivered;
        }
        delivered = true;
        g[0] = a.answer.node;
        g[1] = a.answer.cursor;
        g[2] = a.query.descriptor;
        frame.flags.logic(0, 4);
        return g[0];
    }
};

template <class Base> struct Frame : Base {
    Packet &packet;
    template <class... Children>
    Frame(State &s, Packet &p, Children &...children) : Base(s, &p.pc, nullptr, p, children...), packet(p) {}
    Word read(Word pc, Word at, unsigned size) {
        this->at(pc);
        const auto &a = packet.a;
        if (size == 4 && at == a.top + 4) return packet.argument;
        if (size == 4 && at == 0x4f0414u) return a.table;
        if (size == 4 && at == a.tag) return a.query.descriptor;
        if (pc == 0x1cedf1) return a.count;

        // Channel writes are visible immediately to the later event scan.
        const auto field = [size](Bytes record, Word offset) {
            Word value{};
            std::memcpy(&value, record.data() + offset, size);
            return value;
        };
        if (at - a.channel <= 32 - size) return field(packet.in.channel, at - a.channel);
        if (at - a.answer.node <= 0x54 - size) return field(a.node, at - a.answer.node);
        const auto offset = at - a.event_base;
        if (std::uint64_t(offset) + size <= a.events.size()) return field(a.events, offset);
        // Keep globals and the optional game clock at their original fault sites.
        return physics_step_detail::r(this->s.memory, at, size);
    }
    void store(Word pc, Word at, unsigned n, Word value) {
        this->at(pc);
        packet.put(pc, at, n, value);
    }
    void push(Word pc, Word value) { store(pc, this->gp[4] -= 4, 4, value); }
    void done(Word pc, Word bytes) {
        this->at(pc);
        this->gp[4] += bytes;
        this->publish(pc);
    }
};
inline void execute(auto &frame, auto &coverage) {
    frame.load();
    frame.run_prepared();
    coverage.fetch_or(frame.hit, std::memory_order_relaxed);
}

template <class T> using Memory = native_object_tick_detail::boundary::Memory<T>;
// The semantic owners still select the scaled frame, held bit and event
// window. This adapter only supplies their three original call boundaries.
struct Event : Frame<events::Adapter<State, Packet>> {
    using Frame::Frame;
    void put(Word pc, Word value) {
        push(pc, value);
        depth += 4;
    }
    Word saved_ebp{}, saved_edi{};
    void saving_edi() { put(0x1cec8a, saved_edi = gp[7]); }
    Word animation_of(Word, Word, events::Kept &kept) {
        auto answer = packet.lookup(*this, 0x1cec91);
        kept = {gp[6], gp[7], gp[3]};
        return answer;
    }
    void saving_ebp() {
        put(0x1cecc8, saved_ebp = gp[5]);
        walked = true;
    }
    void restoring() {
        gp[5] = saved_ebp;
        gp[7] = saved_edi;
    }
    void run_prepared() {
        // 1CECCF reuses the ECX save for the event count. All other saves
        // are immutable across the event walk and can stay in host locals.
        const Word ebx = gp[3];
        put(0x1cec60, gp[1]);
        put(0x1cec61, ebx);
        Memory<Event> memory{*this};
        reached(unsigned(events::logic::event_window::mark(memory, *this, {gp[6], gp[7], gp[3]})));
        gp[3] = ebx;
        gp[1] = packet.a.count;
        done(0x1cee52, depth + 4);
    }
};
struct Clamp : Frame<clamp::Clamp<State, Packet, Packet>> {
    // Both the descriptor and event child use this packet.
    Clamp(State &s, Packet &packet) : Frame(s, packet, packet) {}
    Word animation(Kept &kept) {
        const auto node = packet.lookup(*this, 0x1ce839);
        kept = {gp[6]};
        reached(clamp::animated);
        return node;
    }
    void update(Kept &kept, bool marked) {
        marked_call = marked;
        push(marked ? 0x1ce8a9 : 0x1ce8b8, marked ? 0x1ce8ae : 0x1ce8bd);
        enter(0x1cec60, [&](State &v) {
            Event frame(v, packet);
            execute(frame, events::coverage());
        });
        kept = {gp[6]};
    }
    void run_prepared() {
        const Word esi = gp[6];
        push(0x1ce810, esi);
        gp[6] = gp[0];
        gp[0] = flags.logic(0, 4);
        Memory<Clamp> memory{*this};
        clamp::logic::animation_clamp::place(memory, *this, Kept{gp[6]});
        const auto pc = marked_call ? 0x1ce8aeu : 0x1ce8bdu;
        gp[6] = esi;
        done(pc + 1, 12);
    }
};
struct Fraction : Frame<fraction::Adapter<State, Packet>> {
    using Frame::Frame;
    Word lookup_animation(Word, Word) {
        reached(fraction::lookup);
        return packet.lookup(*this, 0x1ce8f6);
    }
    void run_prepared() {
        gp[0] = flags.logic(0, 4);
        Memory<Fraction> memory{*this};
        const auto which = fraction::logic::position(memory, *this, gp[6]);
        gp[0] = gp[6];
        at(which == fraction::Exit::negative ? 0x1ce928 : 0x1ce948);
        // JMP 1CE810 shares the fraction's return word and final argument.
        enter(0x1ce810, [&](State &v) {
            v.fp.status = v.fp.word();
            Clamp frame(v, packet);
            try {
                execute(frame, clamp::coverage());
            } catch (...) {
                v.fp.status = v.fp.word();
                throw;
            }
            v.fp.status = v.fp.word();
        });
    }
};
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_CHANNEL_POSITION",
                                "HALO2_REFERENCE_ANIMATION_FRACTION",
                                "HALO2_VERIFY_ANIMATION_FRACTION",
                                "HALO2_REFERENCE_ANIMATION_CLAMP",
                                "HALO2_VERIFY_ANIMATION_CLAMP",
                                "HALO2_REFERENCE_EVENT_WINDOW",
                                "HALO2_VERIFY_EVENT_WINDOW",
                                "HALO2_LIVE_DISPATCH_STATS",
                                "HALO2_REFERENCE_FRAME_DESCRIPTOR_NODES",
                                "HALO2_REFERENCE_NODE_DESCRIPTOR_LOOKUP",
                                "HALO2_REFERENCE_NODE_RESOURCE_LIFECYCLE",
                                "HALO2_REFERENCE_NODE_RESOURCE",
                                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                                "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                                "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                                "HALO2_REFERENCE_WARM_SCALAR_STORE",
                                "HALO2_REFERENCE_SCOPED_ACCESS",
                                "HALO2_CENSUS_NATIVE_BRIDGES",
                                "HALO2_REFERENCE_WRITE_DISPATCH",
                                "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                                "HALO2_REFERENCE_FRAME_WORDS",
                                "HALO2_REFERENCE_SCALAR_STACK_POPS",
                                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                                "HALO2_REFERENCE_LIVE_ENTRY_SCAN",
                                "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES",
                                "HALO2_VERIFY_PHYSICS_WORLD_LEAVES"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

template <class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *ctx, State &s, Word *pc, Entry entry) {
                                 return static_cast<const Scope *>(ctx)->invoke(s, pc, entry);
                             }};
    bool invoke(State &s, Word *pc, Entry entry) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        if (!nodes::Provider::current || world_.execution_depth != 1 || world_.nested_caller_frame) return false;
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto refuse = [&](auto field) {
            if (stats) ++(stats->*field);
            return false;
        };
        if (!clamp::backend || std::endian::native != std::endian::little || s.fp.top > 7 ||
            (s.other_flags & 0xcd5u) || !native_motion_transfer::admit(world_, owner_, services_, s, pc))
            return refuse(&Counts::policy);
        // admit requires the three literal World service sites. None are in this chain.
        const bool position = entry == Entry::fraction;
        const Word channel = s.gp[position ? 6 : 0], top = s.gp[4];
        // Saved ESI, event return, saved ECX/EBX/EDI, then at most
        // nine descriptor words. The argument and return are above it.
        if ((top & 3u) || top < 56 || top - 56 < owner_.low || std::uint64_t(top) + 8 > owner_.high ||
            std::uint64_t(channel) + 32 > 0x100000000ull)
            return refuse(&Counts::inputs);
        const auto stack = owner_.bank.try_write_extent(top - 56, 64);
        const auto body = owner_.bank.try_write_extent(channel, 32);
        const auto cursor = std::as_bytes(std::span(pc, 1));
        const auto state = std::as_bytes(std::span(&s, 1));
        if (!stack || !body || overlap(*stack, *body) || overlap(*stack, cursor) || overlap(*body, cursor) ||
            overlap(*stack, state) || overlap(*body, state))
            return refuse(&Counts::inputs);
        const Inputs in{owner_.bank, *stack, *body, cursor, state};
        Selection select{channel, top};
        if (!select.resolve(in)) return refuse(&Counts::descriptor);
        const auto ranges = std::array{Range{top - 56, 56}, Range{top + 4, 4}, Range{channel + 0x11, 1},
                                       Range{channel + 0x16, 2}, Range{channel + 0x1c, 4}};
        for (auto r : ranges)
            if (!owner_.unwatched(owner_.receipts, r.address, r.bytes)) return refuse(&Counts::writes);
        Window window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts}, Window::ChannelPosition{});
        if (!window) return refuse(&Counts::writes);
        Packet packet{select, in, window, *pc, stats, load<Word>(*stack, 60)};
        try {
            if (position) {
                if (stats) ++stats->positions;
                Fraction f(s, packet);
                execute(f, fraction::coverage());
            } else {
                if (stats) ++stats->clamps;
                Clamp f(s, packet);
                execute(f, clamp::coverage());
            }
        } catch (...) {
            if (stats) {
                ++stats->faults;
                stats->stores += window.writes();
            }
            throw;
        }
        if (stats) stats->stores += window.writes();
        return true;
#else
        return false;
#endif
    }

public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_channel_position
