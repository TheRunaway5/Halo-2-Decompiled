#pragma once
#include "physics/runtime/native_tu15_frame_definition.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_effect_reference_element_frame.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_definition {
using native_frame_inputs::Inputs;
using native_frame_inputs::load;
using native_frame_inputs::Bytes;
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Flags = physics_contact_runtime_detail::Flags;
using Group = native_effect_reference_element_detail::Group;

struct Counts {
    std::uint64_t elements{}, effects{}, fixed{}, missing{}, accessors{}, bound{}, fields{}, stores{}, declined{};
    ~Counts() {
        if (elements || accessors || declined) std::fprintf(stderr,
            "Native frame definitions: elements=%llu effects=%llu fixed=%llu missing=%llu accessors=%llu bound=%llu fields=%llu stores=%llu declined=%llu\n",
            (unsigned long long)elements, (unsigned long long)effects, (unsigned long long)fixed,
            (unsigned long long)missing, (unsigned long long)accessors, (unsigned long long)bound,
            (unsigned long long)fields, (unsigned long long)stores, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// Classification uses a signed tag index. Definition lookup later uses
// the unsigned low half of the same handle, even for a negative index.
inline Word group_address(Word table, Word handle) {
    const auto index = std::bit_cast<std::int16_t>(std::uint16_t(handle));
    return table + Word(index) * 16u;
}
inline Word definition_address(Word table, Word handle) {
    return table + (handle & 0xffffu) * 16u + 8;
}

// These views are consumed before any publication. Only the simple
// definitions are leaves. A particle's parent can invoke arbitrary live
// methods, so the full ordered call still owns that route.
struct Element {
    const Inputs &input;
    Bytes row;
    Answer &out;
    Word table, handle, pc{}, fields{3};
    Group kind{};
    bool valid{true};

    Word read(Word at) {
        if (!valid) return 0;
        const auto view = input.view(at, 4);
        if (view.empty()) { valid = false; return 0; }
        ++fields;
        return load<Word>(view);
    }
    Word group() { return read(group_address(table, handle)); }
    void classified(Word group) {
        out.index = group;
        kind = native_effect_reference_element_detail::classify(group);
    }
    void finish(Word base) {
        Flags flags{};
        out.value = flags.plus(Word(load<std::uint16_t>(row)) * 56, base, 4);
        out.flags = flags.bits();
    }
    void static_element() {
        out.table = read(definition_address(table, handle));
        out.index = read(out.table + 0x18);
        finish(out.index);
        pc = 0x1780b8;
    }
    void effect_element() {
        const Word definition = read(definition_address(table, handle));
        out.table = read(definition + 0x18);
        out.index = load<Word>(row, 6) * 56;
        ++fields;
        finish(read(out.table + out.index + 0x34));
        pc = 0x1780dc;
    }
    void parent_element() { valid = false; }
    void missing() {
        Flags flags{};
        out.value = flags.logic(0, 4);
        out.flags = flags.bits();
        out.table = table;
        pc = 0x1780e8;
    }
};

struct Binding {
    Owner owner;
    const Services &live;
    bool submit(const SourcePhysicsContactMemory &memory, const Services &services, Word *position,
                Query q, Answer &out) const {
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        const auto &pc = services.instruction_cursor;
        const Word bottom = q.top - (q.accessor ? 16 : 8);
        if (std::endian::native != std::endian::little || &memory != &owner.bank || &services != &live ||
            !services.instruction || !pc.callback_type || services.instruction.target_type() != *pc.callback_type ||
            pc.executor != std::this_thread::get_id() || !State::has_literal_service_sites(pc) ||
            pc.position != &owner.cursor || position != pc.position ||
            (pc.first_trace && *pc.first_trace) || (pc.second_trace && *pc.second_trace) ||
            !owner.receipts || !owner.unwatched || (q.top & 3) || bottom > q.top ||
            bottom < owner.low || q.top > owner.high) return decline();
        const auto stack = owner.bank.try_write_extent(bottom, q.top - bottom);
        if (!stack) return decline();
        const Inputs input{owner.bank, *stack};
        const auto global = input.view(0x4f0414, 4);
        if (global.empty()) return decline();
        const Word table = load<Word>(global);
        if (!q.accessor) {
            if (q.reference > 0xffffffffu - 0x17) return decline();
            const auto row = input.view(q.reference + 14, 10);
            if (row.empty()) return decline();
            Element view{input, row, out, table, load<Word>(row, 2)};
            native_effect_reference_element_detail::resolve(view);
            const std::array words{q.saved, q.resume};
            if (!view.valid || !owner.unwatched(owner.receipts, bottom, 8) ||
                !source_runtime_try_write_words(owner.bank, bottom, words, owner.serial,
                                                std::array{owner.receipts})) return decline();
            owner.cursor = view.pc;
            if (stats) {
                ++stats->elements;
                stats->effects += view.kind == Group::effect;
                stats->fixed += view.kind == Group::static_definition;
                stats->missing += view.kind == Group::unknown;
                stats->fields += view.fields;
                stats->stores += 2;
            }
            return true;
        }
        const auto type = input.view(group_address(table, q.reference), 4);
        if (type.empty()) return decline();
        const Word group = load<Word>(type);
        const bool model = group == 0x5052544d;
        Flags flags{};
        if (!model && group != 0x70727433) {
            const std::array words{q.saved, q.resume};
            if (!owner.unwatched(owner.receipts, q.top - 8, 8) ||
                !source_runtime_try_write_words(owner.bank, q.top - 8, words, owner.serial,
                                                std::array{owner.receipts})) return decline();
            flags.minus(group, 0x70727433, 4);
            out = {0, group, q.reference, flags.bits()};
            owner.cursor = 0x13a6f3;
            if (stats) { ++stats->accessors; stats->fields += 2; stats->stores += 2; }
            return true;
        }

        // The authored accessor stores the handle before reading the
        // definition. Check the actual method and reject all overlaps
        // with that store, including aliased backing at another address.
        const Word instance = model ? 0x486048 : 0x48603c;
        const auto object = input.view(instance, 12);
        if (object.empty()) return decline();
        const Word methods = load<Word>(object);
        const auto target = input.view(methods + 0x50, 4);
        if (target.empty() || load<Word>(target) != 0x22b790) return decline();
        const Word address = definition_address(table, q.reference);
        const auto definition = input.view(address, 4);
        if (definition.empty() || Inputs{owner.bank, object}.view(address, 4).empty() ||
            !owner.unwatched(owner.receipts, bottom, 16) ||
            !owner.unwatched(owner.receipts, instance + 4, 8)) return decline();
        const std::array words{model ? 0x13a6f0u : 0x13a6dfu, q.reference, q.saved, q.resume};
        const std::array binding{q.reference, load<Word>(definition)};
        const std::array ranges{Range{bottom, 16}, Range{instance + 4, 8}};
        SourceRuntimeNativeWriteWindow output(owner.bank, ranges, owner.serial, std::array{owner.receipts});
        if (!output) return decline();
        if (!output.store_words(bottom, words) || !output.store_words(instance + 4, binding))
            std::terminate();
        // 22B790 returns the host's observed SHL flags, including the
        // unspecified auxiliary carry bit. Reuse its exact instruction.
        struct { Flags flags{}; } scaled;
        const auto index = scaled.flags.logic(q.reference & 0xffffu, 4);
        native_effect_reference_element_detail::scaled<false>(scaled, index);
        out = {instance, instance, table, scaled.flags.bits()};
        owner.cursor = model ? 0x13a6f3 : 0x13a6e2;
        if (stats) {
            ++stats->accessors;
            ++stats->bound;
            stats->stores += output.writes();
            stats->fields += 6;
        }
        return true;
    }
};

class Scope {
    Binding binding_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&binding_, [](const void *ctx, const SourcePhysicsContactMemory &memory,
                                    const Services &services, Word *pc, Query q, Answer &out) {
        return static_cast<const Binding *>(ctx)->submit(memory, services, pc, q, out);
    }};
public:
    Scope(Owner owner, const Services &services) : binding_{owner, services} {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_EFFECT_REFERENCE_ELEMENT", "HALO2_REFERENCE_FRAME_DEFINITION"})
                if (const auto *value = std::getenv(name); value && *value) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_definition
