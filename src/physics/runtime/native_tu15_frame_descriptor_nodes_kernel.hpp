#pragma once
#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_descriptor_nodes {
using Owner = native_frame_tick::Owner;
using native_frame_inputs::Bytes;
using native_frame_inputs::Inputs;
using native_frame_inputs::load;

struct Counts {
    std::uint64_t typed{}, entered{}, declined{}, linked{}, words{}, batches{};
    // Keep the return sites separate so moving a caller off the original
    // argument frame can be checked against the very same input tape.
    struct Caller { Word resume{}; std::uint64_t calls{}; };
    std::array<Caller, 64> stack_callers{}, typed_callers{};
    std::uint64_t stack_overflow{}, typed_overflow{};
    void record(Word resume, bool direct) {
        auto &callers = direct ? typed_callers : stack_callers;
        for (auto &caller : callers)
            if (!caller.calls || caller.resume == resume) {
                caller.resume = resume;
                ++caller.calls;
                return;
            }
        ++(direct ? typed_overflow : stack_overflow);
    }
    static void print(const char *which, const std::array<Caller, 64> &callers, std::uint64_t overflow) {
        for (auto caller : callers) if (caller.calls)
            std::fprintf(stderr, "%s: pc_%x=%llu\n", which, caller.resume, (unsigned long long)caller.calls);
        if (overflow)
            std::fprintf(stderr, "%s: other=%llu\n", which, (unsigned long long)overflow);
    }
    ~Counts() {
        if (typed || entered || declined) std::fprintf(stderr,
            "Native descriptor nodes: typed=%llu entered=%llu declined=%llu linked=%llu words=%llu batches=%llu\n",
            (unsigned long long)typed, (unsigned long long)entered, (unsigned long long)declined,
            (unsigned long long)linked, (unsigned long long)words, (unsigned long long)batches);
        print("Native descriptor returns", stack_callers, stack_overflow);
        print("Native descriptor typed returns", typed_callers, typed_overflow);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

struct Node {
    static constexpr Word stride = 0x6c, flags = 0x16, resource = 0x24, head = 0x30, next = 0x32;
    static Word address(Word table, std::int16_t index) { return table + Word(index) * stride; }
    Bytes fields;
    std::int16_t link(Word offset) const { return load<std::int16_t>(fields, offset - flags); }
    bool read(const auto &in, Word at) {
        fields = in.view(at + flags, next + 2 - flags);
        return !fields.empty();
    }
    // Enabled resources can change the links during the owner's callback.
    // Decline the entire sequence while the original input is untouched.
    bool inactive(const auto &in, Word descriptor, Word &cursor) const {
        if (!(load<std::uint8_t>(fields) & 0x10)) return true;
        const auto table = in.view(descriptor + 0xb0, 4);
        if (table.empty()) return false;
        const Word base = load<Word>(table);
        const Word index = load<Word>(fields, resource - flags);
        const auto enabled = in.view(base + index * 20 + 16, 1);
        if (enabled.empty() || load<std::uint8_t>(enabled)) return false;
        cursor = base & ~255u;
        return true;
    }
};

// 1E3150, 1E5C80 and 1E5AF0 without an external resource call. The first
// resource belongs to the requested node even when its chain has a distinct
// head. Later resources belong to the successors of that head.
inline bool resolve(const auto &in, Query query, Answer &answer, Word &saved, Word &linked) {
    const auto index = std::bit_cast<std::int16_t>(std::uint16_t(query.animation >> 16));
    if (index == -1) { answer.cursor = 0xffff; return true; }
    if (std::uint16_t(query.animation) != 0xffff) return false;
    const auto nodes = in.view(query.descriptor + 0x30, 4);
    if (nodes.empty()) return false;
    const Word table = load<Word>(nodes);
    answer = {Node::address(table, index), table};
    saved = 2;
    if (!answer.node) return true;
    saved = 4;
    const auto controls = in.view(0x51df20, 2);
    if (controls.empty()) return false;
    if (!load<std::uint8_t>(controls) || !load<std::uint8_t>(controls, 1)) return true;

    saved = 7;
    Node node;
    answer.cursor = answer.node;
    if (!node.read(in, answer.node) || !node.inactive(in, query.descriptor, answer.cursor)) return false;
    auto next = node.link(Node::next);
    const auto head = node.link(Node::head);
    if (head != -1) {
        const auto link = in.view(Node::address(table, head) + Node::next, 2);
        if (link.empty()) return false;
        next = load<std::int16_t>(link);
    }
    while (next != -1) {
        // Long or cyclic lists remain the responsibility of the full owner.
        if (++linked > 64) return false;
        Word at = Node::address(table, next);
        if (!node.read(in, at) || !node.inactive(in, query.descriptor, answer.cursor)) return false;
        answer.cursor = at;
        next = node.link(Node::next);
    }
    return true;
}

inline auto stack_words(const Registers &g, Query query, Answer answer) {
    return std::array{0x1e5cfeu, g[7], answer.node, 0x1e31cfu, query.animation,
                      g[6], g[3], query.resume, query.animation};
}

inline bool submit(const Owner &owner, State &s, const Registers &g, Query query, Answer &answer) {
    auto *stats = metrics();
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const auto *pc = s.live_instruction_cursor();
    const Word top = g[4];
    if (std::endian::native != std::endian::little || !pc || pc->position != &owner.cursor ||
        !State::has_literal_service_sites(*pc) || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        s.observe || s.active_mmx || &s.memory != &owner.bank || !owner.receipts || !owner.unwatched ||
        top < 36 || top > owner.high || (top & 3)) return decline();
    for (auto site : pc->service_sites)
        if ((site >= 0x1e3150 && site <= 0x1e31d3) || (site >= 0x1e5c80 && site <= 0x1e5d5d) ||
            (site >= 0x1e5af0 && site <= 0x1e5b24)) return decline();
    const Word frame = top - (query.resume ? 8 : 0);
    if (frame - 28 < owner.low || owner.high - frame < 8) return decline();
    const auto stack = owner.bank.try_write_extent(frame - 28, top - (frame - 28));
    if (!stack) return decline();
    const Inputs in{owner.bank, *stack};
    Word return_address{};
    if (!query.resume) {
        const auto entry = in.view(frame, 8);
        if (entry.empty()) return decline();
        if (stats) return_address = load<Word>(entry, 0);
        query.animation = load<Word>(entry, 4);
    }

    Word saved = 0, linked = 0;
    if (!resolve(in, query, answer, saved, linked)) return decline();
    // The surviving frame words are observable later. Publish once, in
    // increasing address order, with the original logical store count.
    const Word start = frame - saved * 4;
    const auto count = (top - start) / 4;
    const auto words = stack_words(g, query, answer);
    if (count && (!owner.unwatched(owner.receipts, start, count * 4) ||
                  !source_runtime_try_write_words(owner.bank, start, std::span(words).subspan(7 - saved, count),
                                                  owner.serial, std::array{owner.receipts}))) return decline();
    owner.cursor = 0x1e31d3;
    if (stats) {
        stats->typed += query.resume != 0;
        stats->entered += !query.resume;
        stats->record(query.resume ? query.resume : return_address, query.resume != 0);
        stats->linked += linked;
        stats->words += count;
        stats->batches += count != 0;
    }
    return true;
}

class Scope {
    Owner owner_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&owner_,
        [](const void *ctx, State &s, const Registers &g, Query q, Answer &answer) {
            return submit(*static_cast<const Owner *>(ctx), s, g, q, answer);
        }};
public:
    explicit Scope(Owner owner) : owner_(owner) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_DESCRIPTOR_NODES", "HALO2_REFERENCE_NODE_DESCRIPTOR_LOOKUP",
                                     "HALO2_REFERENCE_NODE_RESOURCE_LIFECYCLE", "HALO2_REFERENCE_NODE_RESOURCE"})
                if (const char *v = std::getenv(name); v && *v) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_descriptor_nodes
