#pragma once
#include "physics/runtime/native_tu15_frame_vehicle_contact_scope.hpp"
#include "physics/runtime/native_tu15_frame_wheel_distance.hpp"
#include "physics/runtime/native_tu15_frame_wheel_member.hpp"
#include "physics/runtime/native_tu15_havok_contact_effect.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_vehicle_contact {
namespace contact = native_havok_contact_effect_detail;
namespace logic = native_havok_contact_effect;
using native_frame_inputs::load;
using Bytes = native_frame_inputs::Bytes;
using Window = SourceRuntimeNativeWriteWindow;
using Range = SourceRuntimeNativeWriteRange;
enum class ChildCalls { routed, wheel };

inline Bytes block(const Owner &owner, Word at, Word size) {
    if (at < owner.low || std::uint64_t(at) + size > owner.high) return {};
    const auto cursor = std::as_bytes(std::span(&owner.cursor,1));
    return native_frame_inputs::Inputs{owner.bank,cursor}.view(at,size);
}

// Delay the six caller and four callee stores only on a disjoint ordinary
// stack. Until commit the register file is private, so a refusal can retry
// the first caller PUSH without replaying an access or an observation.
template<class Base>
struct Frame : Base {
    using Base::Base;
    const Owner *owner{};
    Counts *stats{};
    ChildCalls child_calls{ChildCalls::routed};
    bool candidate{};
    bool try_distance(logic::Kept &kept, Word &energy);
    Word evaluate_energy(logic::Kept &kept) {
        Word energy;
        if (child_calls == ChildCalls::wheel && !distance::disabled() && try_distance(kept,energy))
            return energy;
        return Base::evaluate_energy(kept);
    }
    bool try_visit(Word kind, Word flag, logic::Kept &kept);
    bool decline_without_removal(logic::Kept &kept);
    bool admit_budget(logic::Kept &kept) {
        if (!decline_without_removal(kept)) return Base::admit_budget(kept);
        this->test8(this->gp[0]);
        this->reached(contact::budget_rejected);
        return false;
    }
    std::array<Word,4> saves{};
    void save_outer_regs() {
        saves[0] = this->gp[3];
        saves[1] = this->gp[5];
        this->gp[4] -= 8;
    }
    void save_esi() { saves[2] = this->gp[6]; this->gp[4] -= 4; }
    void save_edi() { saves[3] = this->gp[7]; this->gp[4] -= 4; }

    bool empty{};
    Word after_edx{};
    Member member{};
    FirstMember first_member{};
    Word find_existing(logic::Kept &kept) {
        if (member) {
            this->publish(0x1dd77au);
            member(this->s,first_member);
            this->load();
            this->refresh(kept);
            return kept.effect_handle = this->gp[6] = this->gp[0];
        }
        if (!empty) return Base::find_existing(kept);
        // The unobserved zero-iteration 1DD710 path has no external
        // child. Its POP ECX reads the loop counter, replacing the
        // initially saved descriptor. Leave the child's return state
        // available if a later caller store stops before another child.
        this->gp[1] = 0;
        this->gp[2] = after_edx;
        this->gp[0] = this->flags.logic(logic::none,4);
        this->publish(0x1dd7a2u);
        return kept.effect_handle = this->gp[6] = logic::none;
    }

    // A child may have changed both the physical backing and the four
    // nonvolatiles. Reacquire the complete pop and RET range right here.
    void finish(Word handle) {
        auto &g = this->gp;
        const auto restored = block(*owner,g[4],20);
        if (restored.empty()) return Base::finish(handle);
        g[7] = load<Word>(restored);
        g[0] = handle;
        g[6] = load<Word>(restored,4);
        g[5] = load<Word>(restored,8);
        g[3] = load<Word>(restored,12);
        g[4] += 40;
        this->publish(0x20fca1u);
        if (stats) ++stats->restored;
    }
};

// A successful fast path defers both stack stores and cursor changes.
// Reject physical aliases of either one, even for the optional list test.
struct Inputs {
    const Owner &owner;
    Bytes stack;

    Bytes view(Word address, std::size_t size) const {
        const auto bytes = native_frame_inputs::Inputs{owner.bank,stack}.view(address,size);
        if (bytes.empty()) return {};
        const std::less<const std::byte *> before;
        const auto cursor = std::as_bytes(std::span(&owner.cursor,1));
        if (before(bytes.data(),cursor.data()+cursor.size()) &&
            before(cursor.data(),bytes.data()+bytes.size())) return {};
        return bytes;
    }
};

// Both calls follow arbitrary contact evaluation. Validate the current
// owner and the new live register file again before touching any source
// argument. Any exceptional or observed path retains the original calls.
template<class F>
Bytes child_stack(F &frame, Word size, Word first, Word last) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto &s = frame.s;
    if (!frame.owner || Scope::child_owner(s) != frame.owner) return {};
    const Owner &owner = *frame.owner;
    const Word top = frame.gp[4];
    Word *cursor{};
    std::uint16_t cw;
    asm volatile("fnstcw %0" : "=m"(cw));
    if (std::endian::native != std::endian::little || s.observe || s.active_mmx || (s.other_flags & 0x400u) || s.fp.top || s.fp.count ||
        (s.fp.status & 0x8080u) || (cw & 0x3f) != 0x3f ||
        (_mm_getcsr() & 0xffff1f80u) != 0x1f80u ||
        !native_object_tick_detail::admitted(s,first,last,cursor,false) ||
        !s.immutable_cursor.cursor || cursor != &owner.cursor || top < size ||
        !owner.receipts || !owner.unwatched || !owner.unwatched(owner.receipts,top-size,size))
        return {};
    return block(owner,top-size,size);
#else
    return {};
#endif
}

struct ChildInputs {
    Inputs mem;
    bool valid{true};
    template<class T=Word> T get(Word address) {
        if (!valid) return {};
        const auto view = mem.view(address,sizeof(T));
        if (view.empty()) {
            valid = false;
            return {};
        }
        return load<T>(view);
    }
};

template<class Base>
bool Frame<Base>::try_distance(logic::Kept &kept, Word &energy) {
    if (stats) ++stats->distance_calls;
    const auto &g = this->gp;
    const Word source = kept.descriptor + logic::desc_field::energy_input;
    distance::Scan scan;
    {
        const auto stack = child_stack(*this,20,0x22c660u,0x231031u);
        if (stack.empty() || this->cursor != &owner->cursor || this->trace || g[5] != kept.descriptor)
            return false;
        ChildInputs fields{{*owner,stack}};
        if (!scan.collect(fields,source,g[1],g[2])) return false;
    }
    {
        Window w(owner->bank,Range{g[4]-20,20},owner->serial,
                 std::array{owner->receipts},Window::PinPhysicalPages{});
        if (!w) return false;
        Word at = g[4];
        // 20FC01, 20FC06 and 230F68..6A remain five ordered Xbox writes.
        for (const Word value : {distance::Scan::selector,0x20fc0bu,g[5],g[6],g[7]}) {
            at -= 4;
            if (!w.store(at,std::as_bytes(std::span(&value,1)))) std::terminate();
        }
        if (stats) stats->distance_stores += w.writes();
    }
    energy = scan.evaluate(*this,source);
    this->refresh(kept);
    if (stats) { ++stats->distance_direct; stats->distance_rows += scan.size; }
    // 20FC13 stores this scalar. Keep the actual reload at 20FC24
    // because the intervening 20FC1F child can change the slot.
    return true;
}

template<class Base>
bool Frame<Base>::try_visit(Word kind, Word flag, logic::Kept &kept) {
    // Empty describes the earlier 1DD710 list. Use it only to avoid a
    // failed attempt. The energy child can replace the object and list.
    candidate = child_calls == ChildCalls::wheel && (empty || flag != 0u);
    if (stats && child_calls == ChildCalls::wheel) {
        ++stats->children;
        stats->candidates += candidate;
    }
    if (!candidate) return false;
    static const bool checked = std::getenv("HALO2_REFERENCE_FRAME_WHEEL_CHILDREN") ||
                                std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_UPDATES");
    auto &g = this->gp;
    if (checked || flag != g[0] || kind != g[1] || flag > 255u) return false;
    const Word top = g[4], bytes = flag ? 20u : 28u;
    const auto stack = child_stack(*this,bytes,0x20fcb0u,0x20fd6bu);
    if (stack.empty() || std::uint64_t(top)+24u > owner->high) return false;
    ChildInputs fields{{*owner,stack}};
    // 20FC1A reloads the object AFTER the energy callback. Its current
    // backing and all fields below must be disjoint from deferred stores.
    const Word object = fields.get(top+20);
    const Word id = fields.get(object);
    const Word objects = fields.get(logic::objects_global);
    const Word data = fields.get(objects+0x44);
    const Word row = fields.get(data+12*(id&0xffffu)+8);
    const Word handle = fields.get(row+0xb4)&0xffffu;
    Word d = fields.get(logic::physics_states_global);
    Word c = fields.get(d+0x44);
    Word a = (handle&0xff00u)|flag; // 20FCDB clears the upper half before MOV AL.
    if (!flag) {
        const Word state = c+160*handle;
        c = fields.get(0x52d690u);
        a = fields.get(state+0x20);
        d = 0;
        if (a != logic::none) {
            const Word base = fields.get(c+0x44);
            const auto count = fields.get<std::int16_t>(base+64*(a&0xffffu)+2);
            if (count > 0) return false;  // The list can change after a release.
            d = Word(std::int32_t(count));
        }
    }
    if (!fields.valid) return false;
    {
        Window w(owner->bank,Range{top-bytes,bytes},owner->serial,
                 std::array{owner->receipts},Window::PinPhysicalPages{});
        if (!w) return false;
        Word at = top;
        const auto push = [&](Word value) {
            at -= 4;
            if (!w.store(at,std::as_bytes(std::span(&value,1)))) std::terminate();
        };
        push(flag); push(kind); push(0x20fc24u); push(g[5]); push(g[7]);
        if (!flag) { push(g[3]); push(g[6]); }
        if (stats) stats->child_stores += w.writes();
    }
    g[0] = a;
    g[1] = c;
    g[2] = d;
    if (flag) this->flags.logic(flag,1);
    else this->flags.minus(0,d,4);
    this->publish(0x20fd6bu);
    this->refresh(kept);
    if (stats) { ++stats->visits; stats->skipped += flag != 0; stats->child_inputs += 2; }
    return true;
}

template<class Base>
bool Frame<Base>::decline_without_removal(logic::Kept &kept) {
    if (!candidate) return false;
    static const bool checked = std::getenv("HALO2_REFERENCE_FRAME_WHEEL_CHILDREN") ||
                                std::getenv("HALO2_REFERENCE_CONTACT_PAIR") ||
                                std::getenv("HALO2_REFERENCE_OBJECT_QUERIES");
    auto &g = this->gp;
    if (checked || (g[1] | kept.effect_handle) != logic::none ||
        kept.physics_state != g[7]) return false;
    const Word top = g[4], bytes = 28;
    const auto stack = child_stack(*this,bytes,0x1dd7b0u,0x1dd942u);
    if (stack.empty()) return false;
    ChildInputs fields{{*owner,stack}};
    Word d = fields.get(kept.physics_state+0x20);
    Word a = logic::none;
    const bool list = d != logic::none;
    // A count of exactly 15 triggers the SSE candidate scan and may
    // release a contact. A count above 15 declines before the global test.
    bool full = false;
    if (list) {
        const Word owners = fields.get(0x52d690u);
        const Word data = fields.get(owners+0x44);
        const auto count = fields.get<std::int16_t>(data+64*(d&0xffffu)+2);
        if (count == 15) return false;
        full = count > 15;
    }
    bool select = false;
    if (!full) {
        a = fields.get(logic::contact_effects_global);
        const auto count = fields.get<std::int32_t>(a+0x3c);
        if (count < 32) return false; // Retain late reload at 1DD909.
        if (count == 32) {
            Word *pc{};
            if (!native_object_tick_detail::admitted(this->s,0x22dd90u,0x22ddc2u,pc,false) ||
                pc != &owner->cursor || fields.get(0x50ec10u) != logic::none) return false;
            // 22DD90 reports an empty selection stack in EAX and EDX.
            d = logic::none;
            select = true;
        }
    }
    if (!fields.valid) return false;
    {
        const Word extent = list || select ? 28u : 24u;
        Window w(owner->bank,Range{top-extent,extent},owner->serial,
                 std::array{owner->receipts},Window::PinPhysicalPages{});
        if (!w) return false;
        const auto store = [&](Word offset, Word value) {
            if (!w.store(top-offset,std::as_bytes(std::span(&value,1)))) std::terminate();
        };
        store(4,kept.physics_state); store(8,0x20fc32u);
        // 1DD7BB overwrites the saved ECX even when both are -1.
        store(12,logic::none); store(16,g[3]); store(20,g[6]);
        store(12,logic::none); store(24,g[7]);
        if (list) store(28,g[5]);
        if (select) store(28,0x1dd8b9u);
        if (stats) stats->child_stores += w.writes();
    }
    g[0] = a & 0xffffff00u;
    g[1] = logic::none;
    g[2] = d;
    this->flags.logic(0,1);
    this->publish(0x1dd882u);
    this->refresh(kept);
    if (stats) { ++stats->declines; stats->lists += list; stats->selected += select; ++stats->child_inputs; }
    return true;
}

template<class F>
struct Fields {
    F &frame;
    const Request &args;
    Inputs inputs;
    bool valid{true};
    Word load32(logic::Access access, Word address) {
        if (!valid) return 0;
        Word value;
        if (access == logic::Access::arg_object_ptr) value = args.object;
        else if (access == logic::Access::arg_descriptor) value = args.descriptor;
        else {
            const auto bytes = inputs.view(address,4);
            if (bytes.empty()) {
                valid = false;
                return 0;
            }
            value = load<Word>(bytes);
        }
        frame.loaded(access,address,value);
        return value;
    }
};

template<class F>
void prepare_member(F &frame, Word top, Bytes stack, Word group, Word rows, Word descriptor) {
    const auto &owner = *frame.owner;
    const auto member = Scope::member(frame.s,owner);
    if (!member || frame.trace || frame.cursor != &owner.cursor || top < 76 ||
        !owner.unwatched(owner.receipts,top-76,76)) return;
    const auto full = block(owner,top-76,76);
    if (full.empty() || full.data()+8 != stack.data()) return;
    ChildInputs fields{{owner,full}};
    const Word effect = fields.get(rows + ((group & 0xffffu)<<6) + 4u);
    const Word table = fields.get(0x52d68cu);
    const Word data = fields.get(table+0x44u);
    if (!fields.valid) return;
    frame.first_member = {descriptor,group,rows,table,effect,data};
    frame.member = member;
}

template<class F>
bool prepare(F &frame, const Request &args, Word top, logic::Kept &kept) {
    const auto &owner = *frame.owner;
    if (!owner.receipts || !owner.unwatched || top < 40 ||
        !owner.unwatched(owner.receipts,top-40,40)) return false;
    const auto stack = block(owner,top-40,40);
    if (stack.empty()) return false;
    Fields<F> fields{frame,args,{owner,stack}};
    kept = logic::resolve_contact(fields,frame);
    if (!fields.valid) return false;

    // 1DD710 can return without entering its arbitrary contact predicate.
    // For a nonempty list the first predicate has a known zero argument.
    // Aliases and missing pages keep the ordinary call and fault ordering.
    static const bool checked = std::getenv("HALO2_REFERENCE_CONTACT_PROPERTIES") ||
                                std::getenv("HALO2_REFERENCE_FRAME_WHEEL_LOOKUP");
    bool missing = false;
    if (!checked && top >= 68 && owner.unwatched(owner.receipts,top-68,68)) {
        const auto all = block(owner,top-68,68);
        if (!all.empty() && all.data()+28 == stack.data()) {
            const Inputs list{owner,all};
            const auto id = list.view(kept.physics_state+32,4);
            if (!id.empty()) {
                const Word handle = load<Word>(id);
                if (handle == logic::none) {
                    missing = frame.empty = true;
                    frame.after_edx = frame.gp[2];
                } else {
                    const auto table = list.view(0x52d690u,4);
                    if (!table.empty()) {
                        const auto data = list.view(load<Word>(table)+0x44,4);
                        if (!data.empty()) {
                            frame.after_edx = (handle & 0xffffu)<<6;
                            const auto count = list.view(load<Word>(data)+frame.after_edx+2,2);
                            if (!count.empty()) {
                                frame.empty = load<std::int16_t>(count) <= 0;
                                if (!frame.empty)
                                    prepare_member(frame,top,all,handle,load<Word>(data),kept.descriptor);
                            }
                        }
                    }
                }
            }
        }
    }
    const Word extent = frame.member ? 76 : frame.empty ? 68 : 40;
    Window window(owner.bank,Range{top-extent,extent},owner.serial,
                  std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!window) return false;
    const std::array values{args.response,args.material,args.point,args.descriptor,args.object,
                            args.site + 0x4905u,frame.saves[0],frame.saves[1],frame.saves[2],frame.saves[3]};
    Word address = top;
    for (const Word word : values) {
        address -= 4;
        if (!window.store(address,std::as_bytes(std::span(&word,1)))) std::terminate();
    }
    if (frame.empty || frame.member) {
        const std::array words{0u,0x20fbfau,kept.descriptor,frame.gp[3],frame.gp[5],frame.gp[6],frame.gp[7]};
        for (const Word word : words) {
            address -= 4;
            if (!window.store(address,std::as_bytes(std::span(&word,1)))) std::terminate();
        }
        const Word zero = 0;
        if (!window.store(top-52,std::as_bytes(std::span(&zero,1)))) std::terminate();
        if (frame.member) {
            // Preserve the two argument slots and both original return
            // words. A rejecting predicate may modify the outer argument.
            const Word next = 0x1dd77fu;
            if (!window.store(top-72,std::as_bytes(std::span(&zero,1))) ||
                !window.store(top-76,std::as_bytes(std::span(&next,1)))) std::terminate();
            if (frame.stats) ++frame.stats->members;
        } else if (frame.stats) {
            ++frame.stats->empty;
            frame.stats->missing += missing;
        }
    }
    if (frame.stats) {
        ++(args.site == 0x20ad4cu ? frame.stats->first : frame.stats->second);
        frame.stats->stores += window.writes();
        frame.stats->inputs += 2;
    }
    return true;
}

template<class Live, ChildCalls Calls = ChildCalls::routed, class Route, class Update>
bool deliver(State &parent, const Owner &owner, const Services &live, const Request &args,
             Route route, Update update) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const Word top = parent.gp[4];
    const bool first = args.site == 0x20ad4cu;
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    if (std::endian::native != std::endian::little || (!first && args.site != 0x20ad85u) ||
        args.object != parent.gp[3] || args.descriptor != top+0x11cu || args.point != top+0x44u ||
        args.material != parent.gp[6] || args.response != parent.gp[0] ||
        std::uint64_t(top)+0x11cu > owner.high || parent.active_mmx || parent.observe ||
        &parent.memory != &owner.bank || parent.fp.count || parent.fp.top ||
        (parent.fp.status & 0x8080u) || (control & 0x3fu) != 0x3fu ||
        (_mm_getcsr() & 0xffff1f80u) != 0x1f80u || contact::reference_mode() || contact::verify_mode())
        return false;
    Live child{parent.memory,parent.observe,live,parent.image};
    Word *pc{};
    if (!native_object_tick_detail::admitted(child,0x20fbb0u,0x20fca1u,pc,false) ||
        pc != &owner.cursor || !child.immutable_cursor.cursor) return false;
    native_frame_tick::copy_live_state(child,parent);
    // Retain the exact state at callee entry for a fault before 1DD710.
    child.gp[first ? 1 : 0] = args.point;
    child.gp[first ? 2 : 1] = args.descriptor;
    child.gp[4] -= 24;
    using Base = contact::Adapter<Live,Route,Update>;
    Frame<Base> frame{child,pc,nullptr,route,update};
    frame.load();
    frame.owner = &owner;
    frame.stats = metrics();
    frame.child_calls = Calls;
    logic::Kept kept{};
    if (!prepare(frame,args,top,kept)) return false;

    // 20FC1A can reload the first argument after the child, and 20FC13
    // can overwrite the second with energy. All subsequent accesses use
    // the current memory, including the three trailing update arguments.
    native_object_tick_detail::boundary::Memory<Frame<Base>> memory{frame};
    try {
        logic::update_resolved(memory,frame,kept);
    } catch (...) {
        native_frame_tick::copy_live_state(parent,child);
        if (frame.stats) ++frame.stats->faults;
        throw;
    }
    contact::coverage().fetch_or(frame.hit,std::memory_order_relaxed);
    native_frame_tick::copy_live_state(parent,child);
    return true;
#else
    return false;
#endif
}
} // namespace halo2::native_frame_vehicle_contact
