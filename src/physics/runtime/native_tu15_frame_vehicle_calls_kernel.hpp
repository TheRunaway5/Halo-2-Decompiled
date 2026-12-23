#pragma once
#include "physics/runtime/native_tu15_frame_vehicle_calls.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_vehicle_suspension_update.hpp"
#include "gameplay/animation/native_tu15_animation_request.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_vehicle_calls {
using namespace native_object_tick_detail::boundary;
using native_frame_inputs::load;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
namespace suspension = native_vehicle_suspension_update_detail;
namespace animation = native_animation_request;

// Only borrow the current backing across uninterrupted reads. A callback
// can remount a region or retarget the instruction cursor into that region.
inline native_frame_inputs::Bytes block(const Owner &owner, Word at, unsigned size) {
    if (at < owner.low || std::uint64_t(at) + size > owner.high) return {};
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    return native_frame_inputs::Inputs{owner.bank, cursor}.view(at, size);
}
template<class T>
void store(Window &window, Word at, T value) noexcept {
    if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
}

struct Arguments {
    const Call &call;
    const Owner &owner;
    Word top;
    Totals *stats;

    bool push_arguments() const {
        // Both children pop eight bytes. Leave the exact arguments and
        // selected return address available to all subsequent callbacks.
        if (!owner.receipts || !owner.unwatched || top < 12 ||
            !owner.unwatched(owner.receipts, top-12, 12) || block(owner, top-12, 12).empty())
            return false;
        Window window(owner.bank, Range{top-12, 12}, owner.serial,
                      std::array{owner.receipts}, Window::PinPhysicalPages{});
        if (!window) return false;
        store(window, top-4, call.argument);
        store(window, top-8, call.handle);
        store(window, top-12, call.resume);
        if (stats) {
            ++stats->handles;
            stats->stores += window.writes();
            if (call.operation == Operation::animation) ++stats->animation;
            else if (call.operation == Operation::suspension) ++stats->suspension;
            else ++stats->idle;
        }
        return true;
    }

    // 113DB7..113DEB. Only the two supplied, nonzero activities take
    // all four stores. The actual request is read after 115FF0. One
    // contiguous span proves that the pointer, request and writes cannot
    // physically overlap, even with alternate mounts in the same bank.
    template<class Frame>
    bool activities(Frame &f) const {
        const Word bottom = f.g[esp];
        if (f.reopened || f.cursor != &owner.cursor || top < 0x9cu || bottom != top-0x9cu)
            return false;
        Word base, overlay;
        std::uint8_t options;
        {
            const auto bytes = block(owner, bottom, 0x9c+0x29);
            if (bytes.empty() || load<Word>(bytes,0x98) != call.argument) return false;
            const auto request = bytes.subspan(0x9c+0x20);
            base = load<Word>(request);
            overlay = load<Word>(request,4);
            if (!base || base == animation::none || !overlay || overlay == animation::none) return false;
            options = load<std::uint8_t>(request,8);
        }
        // The intervening local byte +13h remains untouched.
        const std::array ranges{Range{bottom+0x12,6}, Range{bottom+0x20,4}, Range{bottom+0x48,1}};
        for (const auto &r : ranges)
            if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return false;
        Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
        if (!window) return false;
        store(window, bottom+0x12, std::uint8_t(f.g[eax]));
        store(window, bottom+0x14, base);
        store(window, bottom+0x20, overlay);
        store(window, bottom+0x48, options);
        f.g[ecx] = call.argument;
        f.g[eax] = f.flags.logic(overlay,4);
        f.s.set(edx, options, 1);
        *f.cursor = 0x113debu;
        if (stats) {
            ++stats->requests;
            stats->fields += 3;
            stats->writes += window.writes();
        }
        return true;
    }

    // 113E55..113E5F. Only the default base activity needs the high
    // option byte. The first child may also have changed the unit handle.
    template<class Frame>
    bool resolution(Frame &f) const {
        if (f.reopened || f.cursor != &owner.cursor || top < 0x9cu || f.g[esp] != top-0x9cu)
            return false;
        const auto bytes = block(owner, top-8, 8+0x2a);
        if (bytes.empty()) return false;
        const auto pointer = load<Word>(bytes,4);
        if (pointer != call.argument) return false;
        f.g[edx] = pointer;
        f.s.set(edx, load<std::uint8_t>(bytes,8+0x29), 1);
        f.g[eax] = load<Word>(bytes);
        *f.cursor = 0x113e5fu;
        if (stats) { ++stats->resolves; stats->resolve_fields += 3; }
        return true;
    }

    // After the final child, recover the actual four saved words. The
    // borrowed range also validates the RET 8 slot, whose value is discarded.
    template<class Frame>
    bool restore(Frame &f) const {
        if (f.reopened || f.cursor != &owner.cursor) return false;
        auto &gp = f.g;
        const auto bytes = block(owner, gp[esp], 0x94);
        if (bytes.empty()) return false;
        gp[edi] = load<Word>(bytes);
        gp[esi] = load<Word>(bytes,4);
        gp[ebp] = load<Word>(bytes,8);
        f.s.set(eax, f.flags.logic(f.s.reg(eax,1) | f.s.reg(ebx,1),1), 1);
        gp[ebx] = load<Word>(bytes,12);
        gp[esp] = f.flags.plus(gp[esp]+16u,0x80u,4) + 12u;
        *f.cursor = animation::exit;
        if (stats) ++stats->returns;
        return true;
    }
};

template<class Base>
struct PreparedSuspension : Base {
    using Base::Base;
    const Arguments *arguments{};
    // All later handle and update-flag reads follow real children. Keep
    // those reads in their source order, including both sides of the loop.
    struct Fields : Memory<PreparedSuspension> {
        Word load32(suspension::Access access, Word address) {
            if (access != suspension::Access::arg_obj_handle)
                return Memory<PreparedSuspension>::load32(access, address);
            auto &p = this->b;
            p.at(0xf8bd6u);
            const auto handle = p.arguments->call.handle;
            p.loaded(access,address,handle);
            return handle;
        }
    };
    bool restore_saved(Word pc) {
        auto &gp = this->gp;
        const auto bytes = block(arguments->owner,gp[esp],0xfc);
        if (bytes.empty()) return false;
        gp[edi] = load<Word>(bytes);
        gp[esi] = load<Word>(bytes,4);
        gp[ebx] = load<Word>(bytes,8);
        gp[esp] = this->flags.plus(gp[esp]+12u,0xecu,4) + 12u;
        this->publish(pc);
        if (arguments->stats) ++arguments->stats->returns;
        return true;
    }
    void finish_set() { if (!restore_saved(0xf910bu)) Base::finish_set(); }
    void finish_clear() { if (!restore_saved(0xf911eu)) Base::finish_clear(); }
    void run(const Arguments &a) {
        arguments = &a;
        this->load();
        Fields fields{{*this}};
        suspension::logic::update_suspension(fields,*this);
        suspension::coverage().fetch_or(this->hit,std::memory_order_relaxed);
    }
};

template<class Live, class Route, class Direct>
bool deliver(State &parent, const Owner &owner, const Services &live, const Call &call, Route route, Direct direct) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const bool animated = call.operation == Operation::animation;
    if (animated ? !animation::enabled() : suspension::reference_mode() || suspension::verify_mode())
        return false;
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    if (parent.fp.count || parent.fp.top || (parent.fp.status & 0x8080u) ||
        (control & 0x3fu) != 0x3fu || (_mm_getcsr() & 0xffff1f80u) != 0x1f80u)
        return decline(&Totals::policy);
    Live child{parent.memory,parent.observe,live,parent.image};
    Word *pc{};
    if (!native_object_tick_detail::admitted(child,call.target,animated ? animation::exit : 0xf911eu,pc,false) ||
        pc != &owner.cursor || (animated && !child.immutable_cursor.cursor))
        return decline(&Totals::policy);
    const Arguments args{call,owner,parent.gp[esp],counts()};
    if (!args.push_arguments()) return decline(&Totals::layout);
    native_frame_tick::copy_live_state(child,parent);
    child.gp[esp] -= 12;
    try {
        if (animated) {
            child.set(ebx,child.gp[eax],1); // F2BB9 MOV BL, AL
            animation::Frame<Live,false>{child,pc}.run(route,&args);
        } else {
            // The adapter keeps GP and flags private between calls. A
            // failed local access needs that partial state, whereas an
            // interrupted child has already published its own changes.
            bool stopped_child=false;
            const auto guarded = [&](auto &fn) {
                return [&](Live &state, Word target, auto... site) {
                    try { fn(state,target,site...); }
                    catch (...) { stopped_child=true; throw; }
                };
            };
            auto routed=guarded(route);
            auto known=guarded(direct);
            using Base = suspension::Adapter<Live,decltype(routed),decltype(known)>;
            PreparedSuspension<Base> frame{child,pc,nullptr,routed,known};
            try { frame.run(args); }
            catch (...) {
                if (!stopped_child) { child.gp=frame.gp; child.flags=frame.flags; }
                throw;
            }
        }
    } catch (...) {
        native_frame_tick::copy_live_state(parent,child);
        if (args.stats) ++args.stats->faults;
        throw;
    }
    native_frame_tick::copy_live_state(parent,child);
    return true;
#else
    return false;
#endif
}
} // namespace halo2::native_frame_vehicle_calls
