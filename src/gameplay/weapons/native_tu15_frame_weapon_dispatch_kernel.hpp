#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "gameplay/weapons/native_tu15_frame_weapon_dispatch.hpp"
#include "halo2/native_weapon_effect_birth_color_observer.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace halo2::native_frame_weapon {
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
using Range = SourceRuntimeNativeWriteRange;
using native_frame_inputs::Inputs;
using native_frame_inputs::load;
constexpr Word none = ~Word{};

struct Counts {
    Word locations{}, objects{}, dispatches{}, refreshes{}, restarts{}, creates{}, sounds{}, returns{}, declined{};
    ~Counts() {
        if (locations || objects || dispatches || refreshes || sounds || declined)
            std::fprintf(stderr, "Native weapon frames: locations=%u objects=%u dispatches=%u refreshes=%u restarts=%u creates=%u sounds=%u returns=%u declined=%u\n",
                locations,objects,dispatches,refreshes,restarts,creates,sounds,returns,declined);
    }
};
inline Counts* metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// All speculative reads are direct views and cannot change the ABI or
// advance the service cursor. Reject any overlap, including an alias through
// a second mapping, with stack residue that would precede the read on Xbox.
struct Frame {
    const Owner &owner;
    Abi &abi;
    Counts *counts;
    const Word top = abi.gp[4];
    std::array<Word,8> g = abi.gp;
    Flags flags{};
    Inputs inputs{owner.bank, {}};
    bool valid = true;

    bool prepare(Word scratch, Word arguments) {
        if ((top & 3u) || top < scratch || top - scratch < owner.low ||
            std::uint64_t(top) + arguments > owner.high) return false;
        if (scratch) {
            const auto frame = owner.bank.try_write_extent(top - scratch, scratch);
            if (!frame || !owner.unwatched(owner.receipts, top - scratch, scratch)) return false;
            inputs.stack = *frame;
        }
        return !arguments || !inputs.view(top, arguments).empty();
    }
    template<class T=Word> Word read(Word address) {
        if (!valid) return 0;
        const auto view = inputs.view(address, sizeof(T));
        if (view.empty()) { valid = false; return 0; }
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        const auto value = load<T>(view);
        execution_accounting::RequiredCall::copied(inputs.bank, address, sizeof(T));
        return value;
#else
        return load<T>(view);
#endif
    }
    static Word signed_index(Word value) {
        return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }
    bool stack(std::span<const Word> words) const {
        return valid && source_runtime_try_write_words(owner.bank, top - Word(words.size_bytes()), words,
                                                        owner.serial, std::array{owner.receipts});
    }
    Next finish(Word cursor, Next next, bool arithmetic=true) {
        abi.gp = g;
        if (arithmetic) abi.eflags = (abi.eflags & ~0x8d5u) | flags.bits();
        owner.cursor = cursor;
        return next;
    }

    // 17DDEA -> 169376 -> 16945E. Pass the node and weapon as native
    // values. The two weapon slots use a different stride from the user.
    Next location() {
        if (g[0] == none || !prepare(28,0)) return Next::declined;
        const Word node = g[1], handle = read(g[2] + 0x48), table = read(0x4f6498);
        const Word user = g[0] * 0x20cc;
        Word slot = 0;
        while (slot < 2 && read(table + user + 16 + slot * 0x1010) != handle) ++slot;
        const Word offset = (slot == 2 ? none : slot) * 0x1010;
        const Word index = flags.plus(signed_index(node) * 52 + table, offset, 4);
        const std::array residue{g[0], 0x169384u, handle, g[6], 0x17ddf4u, handle, node};
        if (!stack(residue)) return Next::declined;
        g[0] = index + user + 0x314;
        g[1] = index;
        g[2] = slot;
        if (counts) ++counts->locations;
        return finish(0x1693a8, Next::done);
    }

    struct Object {
        Word handle, header, body, tags, selected, last;
    };
    Object select(Word handle) {
        const Word rows = read(read(0x4ecbd0) + 0x44);
        const Word header = rows + (handle & 0xffff) * 12;
        const Word hidden = read<std::uint8_t>(header + 2) & 0x10;
        const Word body = read(header + 8);
        const Word tag = read(body) & 0xffff;
        const Word tags = read(0x4f0414);
        const Word definition = read(tags + tag * 16 + 8);
        Word selected = handle, last = body;
        bool parent = hidden || (read<std::uint8_t>(body + 4) & 1);
        if (!parent) {
            flags.minus(read(definition + 0x38), none, 4);
            parent = flags.zf;
        }
        if (parent) {
            last = read(body + 0x14);
            flags.minus(last, none, 4);
            if (!flags.zf) selected = last;
        }
        return {handle, header, body, tags, selected, last};
    }
    Next object() {
        if (!prepare(12,4)) return Next::declined;
        const auto row = select(g[0]);
        if (!stack(std::array{g[7],g[6],g[3]})) return Next::declined;
        g[0] = row.selected;
        g[1] = row.header;
        g[2] = row.last;
        g[4] += 4;
        if (counts) ++counts->objects;
        return finish(0x106fe4, Next::done);
    }

    // 108A70 folds the local 106F90 lookup. The effect manager retains
    // ownership of refresh and creation. Their results can change any
    // caller-saved register or stack word, so return reads are fresh.
    Next dispatch() {
        const Word tag = g[0];
        if (tag == none || !prepare(32,16)) return Next::declined;
        const auto row = select(g[1]);
        const Word parent = (read<std::uint8_t>(row.body + 0x12c) & 1) ? read(row.body + 0x154) : none;
        const Word group = read(row.tags + signed_index(tag) * 16);
        if (group != 0x65666665) return Next::declined;
        const Word handle = read(top + 4);
        const std::array saved{none, row.handle, tag, 0x108a8bu, g[5], g[7], g[6], g[3]};
        if (!valid) return Next::declined;
        const Word bottom = top - 32;
        const Range range{bottom,32};
        SourceRuntimeNativeWriteWindow out(owner.bank, std::span(&range,1), owner.serial, std::array{owner.receipts});
        if (!out) return Next::declined;
        // Two of the selector's discarded words become the child argument
        // and return address. Keep both groups in the mutation serial.
        if (!out.store_words(bottom,saved) || !out.store_words(top - 24,std::array{0x108affu,tag}))
            std::terminate();
        flags.minus(group,0x65666665,4);
        g = {group, parent, row.tags, tag, top - 24, row.selected, row.handle & 0xffff, handle};
        if (counts) ++counts->dispatches;
        return finish(0x108afa, Next::refresh);
    }

    Next refresh() {
        if (!prepare(16, 8)) return Next::declined;
        const Word handle = g[7];
        Word instance = 0, base = 0;
        if (handle != none) {
            g[2] = read(0x4f720c);
            g[0] = read(g[2] + 56);
            g[1] = handle & 0xffff;
            if (std::int32_t(g[1]) < std::bit_cast<std::int32_t>(g[0])) {
                const Word stride = read(g[2] + 36);
                base = read(g[2] + 68);
                g[0] = base + g[1] * stride;
                g[1] = read<std::uint16_t>(g[0]);
                if (g[1]) {
                    g[2] = signed_index(handle >> 16);
                    g[1] = signed_index(g[1]);
                    if (g[1] == g[2]) instance = g[0];
                }
            }
        }
        g[0] &= 0xffffff00u;
        flags.logic(instance,4);
        if (instance) {
            g[2] = read(instance + 4);
            flags.minus(g[2], read(top + 4), 4);
        }
        const std::array saved{g[6], g[3]};
        if (!instance || !flags.zf) {
            if (!stack(saved)) return Next::declined;
            g[4] += 8;
            if (counts) ++counts->refreshes;
            return finish(0x17e04f, Next::done);
        }
        // Publish the restart bit between the caller's saves and the
        // child arguments, in the same order as the effect manager.
        const Word address = instance + 2;
        const std::byte mask{std::uint8_t(read<std::uint8_t>(address) & 0xbf)};
        if (!valid || !owner.unwatched(owner.receipts, address, 1)) return Next::declined;
        const std::array ranges{Range{top - 16,16},Range{address,1}};
        // A live effect can occupy a host physical allocation. Pin the
        // writable byte and stack together until the final ordered store.
        // The restart service runs only after this window is destroyed.
        SourceRuntimeNativeWriteWindow out(owner.bank, ranges, owner.serial, std::array{owner.receipts},
                                            SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
        if (!out) return Next::declined;
        if (!out.store_words(top - 8,saved) || !out.store(address,{&mask,1}) ||
            !out.store_words(top - 16,std::array{0x17e04bu,handle})) std::terminate();
        flags.logic(std::to_integer<Word>(mask),1);
        g[3] = (base & 0xffffff00u) | 1u;
        g[4] -= 16;
        g[6] = instance;
        if (counts) { ++counts->refreshes; ++counts->restarts; }
        return finish(0x17e046, Next::restart);
    }

    Next restarted() {
        if (!prepare(0,12)) return Next::declined;
        g[0] = (g[0] & 0xffffff00u) | (g[3] & 0xff);
        g[6] = read(top);
        g[3] = read(top + 4);
        if (!valid) return Next::declined;
        g[4] += 16;
        if (counts) ++counts->returns;
        return finish(0x17e04f, Next::done, false);
    }

    Next restore(bool created) {
        if (!prepare(0,20)) return Next::declined;
        if (!created) {
            flags.logic(g[0] & 255,1);
            g[0] = g[7];
        }
        g[5] = read(top);
        g[7] = read(top + 4);
        g[6] = read(top + 8);
        g[3] = read(top + 12);
        if (!valid) return Next::declined;
        g[4] += 32;
        if (counts) ++counts->returns;
        return finish(created ? 0x108b20 : 0x108af2, Next::done, !created);
    }
    Next refreshed() {
        if (g[0] & 255) return restore(false);
        if (!prepare(20,32)) return Next::declined;
        g[1] = read(top + 28);
        const Word value = read(top + 24);
        if (!stack(std::array{0x108b1cu, g[3], g[1], 0u, 0u})) return Next::declined;
        abi.xmm[0] = {value,0,0,0};
        g[2] = g[5];
        g[3] = flags.logic(0,4);
        g[4] -= 20;
        if (counts) ++counts->creates;
        return finish(0x108b17, Next::create);
    }

    Next zoom() {
        if (!prepare(0x60,8)) return Next::declined;
        const Word argument = read(top + 4);
        if (!valid) return Next::declined;
        const Range range{top - 0x60,0x60};
        SourceRuntimeNativeWriteWindow out(owner.bank, std::span(&range,1), owner.serial, std::array{owner.receipts});
        if (!out) return Next::declined;
        const Word base = top - 0x58;
        // The sound event has unsupplied fields between the initialized
        // members. Those bytes remain exactly as the caller left them.
        const auto put = [&](Word address, Word value, std::size_t width=4) {
            if (!out.store(address,std::as_bytes(std::span(&value,1)).first(width))) std::terminate();
        };
        put(base + 2,0,1);
        put(base,0,2);
        put(base + 3,0,1);
        put(base + 8,0);
        put(base + 0x50,0);
        put(base + 0x4c,0);
        put(base + 0x54,0);
        put(base - 4,argument);
        put(base + 4,abi.xmm[0][0]);
        put(base + 0x48,none);
        put(base + 0x44,none);
        put(base - 8,0x18c4f0);
        g[0] = base;
        g[1] = flags.logic(none,4);
        g[4] = base - 8;
        if (counts) ++counts->sounds;
        return finish(0x18c4eb, Next::sound);
    }
    Next sounded() {
        if (!prepare(0,0x5c)) return Next::declined;
        g[4] = flags.plus(top,0x58,4) + 8;
        if (counts) ++counts->returns;
        return finish(0x18c4f3, Next::done);
    }

    Next run(Segment segment) {
        switch (segment) {
        case Segment::location:  return location();
        case Segment::object:    return object();
        case Segment::dispatch:  return dispatch();
        case Segment::refresh:   return refresh();
        case Segment::restarted: return restarted();
        case Segment::refreshed: return refreshed();
        case Segment::created:   return restore(true);
        case Segment::zoom:      return zoom();
        case Segment::sounded:   return sounded();
        }
        return Next::declined;
    }
};

class Scope {
    Owner owner_;
    const Services &live_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this, [](const void *context, Segment segment, Memory &memory, Abi &abi,
                               const Observer &observer, const Services &services) {
        return static_cast<const Scope *>(context)->submit(segment, memory, abi, observer, services);
    }};

    Next submit(Segment segment, Memory &memory, Abi &abi,
                const Observer &observer, const Services &services) const {
        auto *counts = metrics();
        const auto &pc = services.instruction_cursor;
        Next result = Next::declined;
        if (std::endian::native == std::endian::little && &memory == &owner_.bank && &services == &live_ &&
            services.instruction && services.required_owner && pc.callback_type &&
            services.instruction.target_type() == *pc.callback_type && pc.executor == std::this_thread::get_id() &&
            State::has_literal_service_sites(pc) && pc.position == &owner_.cursor &&
            !(pc.first_trace && *pc.first_trace) && !(pc.second_trace && *pc.second_trace) &&
            owner_.receipts && owner_.unwatched && !abi.active_mmx && !abi.x87_depth &&
            (!observer || NativeWeaponEffectBirthColorCollector::qualified(observer))) {
            result = Frame{owner_,abi,counts}.run(segment);
        }
        if (counts && result == Next::declined) ++counts->declined;
        return result;
    }
public:
    // Only the world executor can supply the immutable service table
    // and an unobserved stack. Each return rechecks the actual caller.
    Scope(Owner owner, const Services &live) : owner_(owner), live_(live) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_WEAPON_DISPATCH", "HALO2_REFERENCE_EFFECT_RUNTIME"})
                if (const char *value = std::getenv(name); value && *value) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_weapon
