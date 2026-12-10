#include "halo2/native_campaign_checkpoint_prepare_physics_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "native_campaign_checkpoint_collision_tu15.hpp"
#include "native_campaign_checkpoint_fp_tu15.hpp"
#include "native_campaign_checkpoint_integration_tu15.hpp"
#include "native_campaign_checkpoint_pressure_tu15.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"
#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word scope_depth = 0x48b864u;
constexpr Word physics_active = 0x48b870u;
constexpr Word pressure_busy = 0x48b873u;
constexpr Word dirty_objects_active = 0x56dfccu;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word world = 0x52be48u;
constexpr Word active_objects = 0x52be44u;
constexpr Word component_pool = 0x52be5cu;
constexpr Word reference_manager = 0x52d880u;
constexpr Word none = 0xffffffffu;

void store(Frame &s, Word pc, Word address, Word value, unsigned bytes) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, bytes, value);
}

bool signed_less(const Frame &s) {
    return s.flags.sf != s.flags.of;
}

bool can_return_from_dirty_object_gate(SourcePhysicsContactMemory &memory) {
    return !r(memory, dirty_objects_active, 1u) || r(memory, pressure_busy, 1u);
}

void return_from_dirty_object_gate(Frame &s, Word continuation) {
    auto &esp = s.gp[4];
    s.set(0, s.read(0x282c10u, dirty_objects_active, 1u), 1u);
    s.at(0x282c15u);
    esp = s.flags.minus(esp, 0x424u, 4u);
    s.at(0x282c1bu);
    s.flags.logic(s.reg(0, 1u), 1u);
    s.at(0x282c1du);
    if (!s.flags.zf) {
        s.set(0, s.read(0x282c23u, pressure_busy, 1u), 1u);
        s.at(0x282c28u);
        s.flags.logic(s.reg(0, 1u), 1u);
        s.at(0x282c2au);
        if (s.flags.zf)
            throw std::runtime_error("Dirty-object gate changed before its native return");
    }
    s.at(0x282fc3u);
    esp = s.flags.plus(esp, 0x424u, 4u);
    s.finish(0x282fc9u, continuation);
}

void drain_dirty_objects(Frame &s, Word site, Word continuation) {
    if (!can_return_from_dirty_object_gate(s.memory)) {
        s.call(site, 0x282c10u, continuation);
        return;
    }
    s.push_word(site, continuation);
    return_from_dirty_object_gate(s, continuation);
}

void check_reserved_reference(Frame &s) {
    s.push_word(0x28203bu, 0x282040u);
    const auto route = [](auto &frame, Word target, Word site, bool tail) {
        frame.required(site, target, tail);
    };
    native_tu15_wake_world_frame::Frame source{s, route, 0u};
    source.reserved_body_reference();
}

// 282010 consumes the real deferred reference list. A zero reference count
// selects the cache-range owner and, when unprotected, the actual destructor.
void drain_references(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x282010u, edi + 0x14u);
    ecx = s.read(0x282013u, edi + 0xcu);
    s.at(0x282016u);
    eax = flags.increment(eax, 4u, false);
    s.at(0x282017u);
    flags.minus(eax, ecx, 4u);
    s.at(0x282019u);
    if (signed_less(s)) {
        s.push_word(0x28201bu, esi);
        s.at(0x28201cu);
        do {
            edx = s.read(0x282020u, edi + 0x14u);
            ecx = s.read(0x282023u, edi + 8u);
            s.at(0x282026u);
            edx = flags.increment(edx, 4u, false);
            s.store(0x282027u, edi + 0x14u, edx);
            s.at(0x28202au);
            eax = edx;
            esi = s.read(0x28202cu, ecx + eax * 4u);
            const auto refs = s.read(0x28202fu, esi + 6u, 2u);
            w(s.memory, s.observe, 0x28202fu, esi + 6u, 2u, flags.increment(refs, 2u, true));
            flags.minus(s.read(0x282033u, esi + 6u, 2u), 0u, 2u);
            s.at(0x282038u);
            if (flags.zf) {
                s.push_word(0x28203au, esi);
                check_reserved_reference(s);
                s.at(0x282040u);
                esp = flags.plus(esp, 4u, 4u);
                s.at(0x282043u);
                flags.logic(eax & 0xffu, 1u);
                s.at(0x282045u);
                if (flags.zf) {
                    edx = s.read(0x28204fu, esi);
                    s.push_word(0x282051u, 1u);
                    s.at(0x282053u);
                    ecx = esi;
                    s.call(0x282055u, s.read(0x282055u, edx), 0x282057u, 4u);
                } else {
                    store(s, 0x282047u, esi + 6u, 1u, 2u);
                    s.at(0x28204du);
                }
            }
            eax = s.read(0x282057u, edi + 0x14u);
            ecx = s.read(0x28205au, edi + 0xcu);
            s.at(0x28205du);
            eax = flags.increment(eax, 4u, false);
            s.at(0x28205eu);
            flags.minus(eax, ecx, 4u);
            s.at(0x282060u);
        } while (signed_less(s));
        esi = s.pop_word(0x282062u);
    }
    s.store(0x282063u, edi + 0x14u, none);
    s.store(0x28206au, edi + 0xcu, 0u);
    s.finish(0x282071u, 0x1cb6c2u);
}

// Release one selected object's component and retire its active-list bit.
// The dirty-island path reloads the object/active-count owners after calls.
void retire_checkpoint_object(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x1cb730u, esp + 0x2cu);
    ecx = s.read(0x1cb734u, esi + 0x44u);
    s.at(0x1cb737u);
    eax = flags.logic(eax & 0xffffu, 4u);
    s.at(0x1cb73cu);
    ebx = eax * 3u;
    s.at(0x1cb73fu);
    ebx = flags.shift(ebx, 2u, 4u);
    edx = s.read(0x1cb742u, ecx + ebx + 8u);
    s.set(0, s.read(0x1cb746u, edx + 0xc0u, 1u), 1u);
    s.at(0x1cb74cu);
    s.set(0, flags.right(eax, 6u, 1u, false), 1u);
    s.at(0x1cb74fu);
    s.set(0, flags.logic(eax & 1u, 1u), 1u);
    store(s, 0x1cb751u, esp + 0x13u, eax, 1u);
    s.at(0x1cb755u);
    if (!flags.zf) {
        native_campaign_checkpoint_pressure_tu15::drain(s, 0x1cb757u, 0x1cb75cu);
        esi = s.read(0x1cb75cu, object_pool);
        edi = s.read(0x1cb762u, active_objects);
        s.set(0, s.read(0x1cb768u, esp + 0x13u, 1u), 1u);
    }
    ecx = s.read(0x1cb76cu, esi + 0x44u);
    ecx = s.read(0x1cb76fu, ebx + ecx + 8u);
    ebp = s.read(0x1cb773u, ecx + 0xb4u);
    s.at(0x1cb779u);
    flags.minus(ebp, none, 4u);
    s.store(0x1cb77cu, esp + 0x1cu, ecx);
    s.at(0x1cb780u);
    if (!flags.zf) {
        edx = s.read(0x1cb782u, component_pool);
        edi = s.read(0x1cb788u, edx + 0x44u);
        s.at(0x1cb78bu);
        eax = ebp;
        s.at(0x1cb78du);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0x1cb792u);
        esi = eax * 5u;
        s.at(0x1cb795u);
        esi = flags.shift(esi, 5u, 4u);
        s.at(0x1cb798u);
        esi = flags.plus(esi, edi, 4u);
        edi = s.read(0x1cb79au, esi + 8u);
        s.call(0x1cb79du, 0x1d7ca0u, 0x1cb7a2u);
        edx = s.read(0x1cb7a2u, component_pool);
        s.at(0x1cb7a8u);
        eax = ebp;
        s.call(0x1cb7aau, 0x16e8a0u, 0x1cb7afu);
        esi = s.read(0x1cb7afu, object_pool);
        ecx = s.read(0x1cb7b5u, esi + 0x44u);
        s.at(0x1cb7b8u);
        edi = flags.logic(edi & 0xffffu, 4u);
        s.at(0x1cb7beu);
        eax = edi * 3u;
        eax = s.read(0x1cb7c1u, ecx + eax * 4u + 8u);
        flags.logic(s.read(0x1cb7c5u, eax + 0xc0u, 1u) & 1u, 1u);
        edi = s.read(0x1cb7ccu, active_objects);
        s.at(0x1cb7d2u);
        if (!flags.zf) {
            const auto active = s.read(0x1cb7d4u, eax + 0xc0u, 1u);
            w(s.memory, s.observe, 0x1cb7d4u, eax + 0xc0u, 1u, flags.logic(active & 0xfeu, 1u));
            const auto count = s.read(0x1cb7dbu, edi);
            w(s.memory, s.observe, 0x1cb7dbu, edi, 4u, flags.increment(count, 4u, true));
        }
        edx = s.read(0x1cb7ddu, esp + 0x1cu);
        s.set(0, s.read(0x1cb7e1u, esp + 0x13u, 1u), 1u);
        s.store(0x1cb7e5u, edx + 0xb4u, none);
    }
    ecx = s.read(0x1cb7efu, esi + 0x44u);
    ebx = s.read(0x1cb7f2u, ebx + ecx + 8u);
    flags.logic(s.read(0x1cb7f6u, ebx + 0xc0u, 1u) & 1u, 1u);
    s.at(0x1cb7fdu);
    if (!flags.zf) {
        const auto active = s.read(0x1cb7ffu, ebx + 0xc0u, 1u);
        w(s.memory, s.observe, 0x1cb7ffu, ebx + 0xc0u, 1u, flags.logic(active & 0xfeu, 1u));
        const auto count = s.read(0x1cb806u, edi);
        w(s.memory, s.observe, 0x1cb806u, edi, 4u, flags.increment(count, 4u, true));
    }
    s.at(0x1cb808u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x1cb80au);
    if (!flags.zf) {
        drain_dirty_objects(s, 0x1cb80cu, 0x1cb811u);
        native_campaign_checkpoint_pressure_tu15::drain(s, 0x1cb811u, 0x1cb816u);
        esi = s.read(0x1cb816u, object_pool);
        edi = s.read(0x1cb81cu, active_objects);
    }
}

void drain_checkpoint_objects(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x1cb6c7u, world);
    ecx = s.read(0x1cb6ccu, eax + 0x24u);
    s.at(0x1cb6cfu);
    ebx = flags.logic(0u, 4u);
    s.at(0x1cb6d1u);
    flags.minus(ecx, ebx, 4u);
    s.at(0x1cb6d3u);
    if (!flags.zf && !signed_less(s))
        s.store(0x1cb6d5u, eax + 0x24u, ebx);
    esi = s.read(0x1cb6d8u, object_pool);
    edi = s.read(0x1cb6deu, active_objects);
    s.store(0x1cb6e4u, esp + 0x14u, ebx);
    s.at(0x1cb6e8u);
    for (;;) {
        flags.minus(s.read(0x1cb6f0u, esp + 0x14u), 3u, 4u);
        s.at(0x1cb6f5u);
        if (!signed_less(s))
            break;
        s.at(0x1cb6fbu);
        eax = flags.logic(none, 4u);
        s.store(0x1cb6feu, esp + 0x24u, eax);
        s.store(0x1cb702u, esp + 0x2cu, eax);
        s.at(0x1cb706u);
        eax = esp + 0x24u;
        s.push_word(0x1cb70au, eax);
        s.store(0x1cb70bu, esp + 0x34u, 0x86868686u);
        store(s, 0x1cb713u, esp + 0x2cu, 0u, 1u);
        store(s, 0x1cb718u, esp + 0x2eu, ebx, 2u);
        s.push_word(0x1cb71du, 0x1cb722u);
        native_object_scan_detail::run_source_abi(s);
        s.at(0x1cb722u);
        flags.minus(eax, ebx, 4u);
        s.store(0x1cb724u, esp + 0x20u, eax);
        s.at(0x1cb728u);
        if (!flags.zf) {
            s.at(0x1cb72eu);
            do {
                retire_checkpoint_object(s);
                s.at(0x1cb822u);
                edx = esp + 0x24u;
                s.push_word(0x1cb826u, edx);
                s.push_word(0x1cb827u, 0x1cb82cu);
                native_object_scan_detail::run_source_abi(s);
                s.at(0x1cb82cu);
                flags.logic(eax, 4u);
                s.store(0x1cb82eu, esp + 0x20u, eax);
                s.at(0x1cb832u);
            } while (!flags.zf);
            s.at(0x1cb838u);
            ebx = flags.logic(0u, 4u);
        }
        edx = s.read(0x1cb83au, esp + 0x14u);
        eax = s.read(0x1cb83eu, component_pool);
        s.at(0x1cb843u);
        edx = flags.increment(edx, 4u, false);
        s.at(0x1cb844u);
        flags.minus(eax, ebx, 4u);
        s.store(0x1cb846u, esp + 0x14u, edx);
        s.at(0x1cb84au);
        if (flags.zf)
            break;
        flags.minus(s.read(0x1cb84cu, eax + 0x3cu), ebx, 4u);
        s.at(0x1cb84fu);
        if (flags.zf)
            break;
    }
}

void run_checkpoint_world_step(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x1cb8a5u, 0x1cb8aau);
    s.push_word(0x31b1a0u, esi);
    s.push_word(0x31b1a1u, edi);
    edi = s.read(0x31b1a2u, esp + 0xcu);
    s.push_word(0x31b1a6u, edi);
    s.at(0x31b1a7u);
    esi = ecx;
    s.push_word(0x31b1a9u, 0x31b1aeu);
    native_campaign_checkpoint_collision_tu15::collide(s);
    s.push_word(0x31b1aeu, edi);
    s.at(0x31b1afu);
    ecx = esi;
    if (native_campaign_checkpoint_integration_tu15::admits(s)) {
        s.push_word(0x31b1b1u, 0x31b1b6u);
        native_campaign_checkpoint_integration_tu15::integrate(s);
    } else {
        s.call(0x31b1b1u, 0x319f90u, 0x31b1b6u, 4u);
    }
    edi = s.pop_word(0x31b1b6u);
    esi = s.pop_word(0x31b1b7u);
    s.finish(0x31b1b8u, 0x1cb8aau, 4u);
}

void step_retired_world(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x1cb855u, 0x8001fu);
    s.push_word(0x1cb85au, 0x9001fu);
    s.push_word(0x1cb85fu, 0x1cb864u);
    native_campaign_checkpoint_fp_tu15::control(s, 0x1cb864u);
    s.store(0x1cb864u, esp + 0x24u, _mm_getcsr());
    eax = s.read(0x1cb869u, esp + 0x24u);
    s.at(0x1cb86du);
    eax = flags.logic(eax | 0x1f80u, 4u);
    s.store(0x1cb872u, esp + 0x24u, eax);
    _mm_setcsr(s.read(0x1cb876u, esp + 0x24u));
    s.xmm[0] = s.scalar(0x1cb87bu, 0x46a18cu);
    s.at(0x1cb883u);
    esp = flags.plus(esp, 8u, 4u);
    s.at(0x1cb886u);
    ecx = esp + 0x14u;
    s.store(0x1cb88au, esp + 0x14u, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = s.scalar(0x1cb890u, 0x4500b8u);
    s.push_word(0x1cb898u, ecx);
    ecx = s.read(0x1cb899u, world);
    s.store(0x1cb89fu, esp + 0x1cu, std::bit_cast<Word>(_mm_cvtss_f32(s.xmm[0])));
    run_checkpoint_world_step(s);
    s.store(0x1cb8aau, esp + 0x1cu, _mm_getcsr());
    edx = s.read(0x1cb8afu, esp + 0x1cu);
    s.at(0x1cb8b3u);
    edx = flags.logic(edx & 0xffffffc0u, 4u);
    s.store(0x1cb8b6u, esp + 0x1cu, edx);
    _mm_setcsr(s.read(0x1cb8bau, esp + 0x1cu));
    s.push_word(0x1cb8bfu, 0x1cb8c4u);
    native_campaign_checkpoint_fp_tu15::clear(s, 0x1cb8c4u);
    s.push_word(0x1cb8c4u, 0xfffffu);
    s.push_word(0x1cb8c9u, 0x9001fu);
    s.push_word(0x1cb8ceu, 0x1cb8d3u);
    native_campaign_checkpoint_fp_tu15::control(s, 0x1cb8d3u);
    s.at(0x1cb8d3u);
    esp = flags.plus(esp, 8u, 4u);
    edi = s.pop_word(0x1cb8d6u);
    esi = s.pop_word(0x1cb8d7u);
    ebp = s.pop_word(0x1cb8d8u);
    ebx = s.pop_word(0x1cb8d9u);
    s.at(0x1cb8dau);
    esp = flags.plus(esp, 0x24u, 4u);
    s.finish(0x1cb8ddu, 0x1cc0f0u);
}

void prepare_physics_scope(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1cb6b0u);
    esp = s.flags.minus(esp, 0x24u, 4u);
    s.push_word(0x1cb6b3u, ebx);
    s.push_word(0x1cb6b4u, ebp);
    s.push_word(0x1cb6b5u, esi);
    s.push_word(0x1cb6b6u, edi);
    edi = s.read(0x1cb6b7u, reference_manager);
    s.push_word(0x1cb6bdu, 0x1cb6c2u);
    drain_references(s);
    native_campaign_checkpoint_pressure_tu15::drain(s, 0x1cb6c2u, 0x1cb6c7u);
    drain_checkpoint_objects(s);
    step_retired_world(s);
}

void reset_constraint_pool(Frame &s, Word site, Word continuation) {
    struct Io {
        Frame &state;
        void at(Word pc) { state.at(pc); }
        Word rd(Word pc, Word address, unsigned width) { return state.read(pc, address, width); }
        void st(Word pc, Word address, unsigned width, std::uint64_t value) {
            at(pc);
            w(state.memory, state.observe, pc, address, width, value);
        }
    } io{s};
    s.push_word(site, continuation);
    native_tu15_leaves::Machine<decltype(s.flags)> machine{s.gp, {}, s.flags};
    machine.other_flags = s.other_flags;
    native_tu15_leaves::kernel_16e600(io, machine);
    s.gp = machine.gp;
    s.flags = machine.flags;
}

void reset_checkpoint_constraints(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    esi = s.read(0x1cc0f0u, 0x52d68cu);
    reset_constraint_pool(s, 0x1cc0f6u, 0x1cc0fbu);
    esi = s.read(0x1cc0fbu, 0x52d690u);
    reset_constraint_pool(s, 0x1cc101u, 0x1cc106u);
    store(s, 0x1cc106u, physics_active, 0u, 1u);
    esi = s.pop_word(0x1cc10du);
    s.at(0x1cc10eu);
    s.flags.logic(s.reg(3, 1u) & 2u, 1u);
    ebx = s.pop_word(0x1cc111u);
    s.at(0x1cc112u);
    const auto depth = s.read(0x1cc125u, scope_depth);
    w(s.memory, s.observe, 0x1cc125u, scope_depth, 4u, s.flags.increment(depth, 4u, false));
    s.finish(0x1cc12bu, 0x126944u, 4u);
}

void prepare_checkpoint(Frame &s) {
    if (r(s.memory, s.gp[4], 4u) != 0x126944u || r(s.memory, s.gp[4] + 4u, 4u))
        throw std::runtime_error("Physics checkpoint prepare requires its ordinary callback frame");
    s.push_word(0x1cc0e0u, s.gp[3]);
    s.set(3, s.read(0x1cc0e1u, s.gp[4] + 8u, 1u), 1u);
    s.at(0x1cc0e5u);
    s.flags.logic(s.reg(3, 1u) & 1u, 1u);
    s.at(0x1cc0e8u);
    s.push_word(0x1cc0eau, s.gp[6]);
    s.push_word(0x1cc0ebu, 0x1cc0f0u);
    prepare_physics_scope(s);
    reset_checkpoint_constraints(s);
}

void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe, auto body) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        body(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace

void native_campaign_checkpoint_prepare_physics_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(memory, abi, fp, services, observe, prepare_checkpoint);
}

void native_campaign_checkpoint_resume_prepare_physics_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if ((abi.gp[3] & 0xffu) || r(memory, abi.gp[4] + 8u, 4u) != 0x126944u ||
        r(memory, abi.gp[4] + 12u, 4u))
        throw std::runtime_error("Physics checkpoint prepare requires its returned native scope frame");
    run(memory, abi, fp, services, observe, reset_checkpoint_constraints);
}

bool native_tu15_clone_object_physics_maintenance(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    const bool pressure = call.target == 0x1496f0u &&
        (call.instruction == 0xbb894u || call.instruction == 0xbb8a5u ||
         call.instruction == 0x1cc2b9u || call.instruction == 0x1cc2c9u);
    const bool dirty = call.target == 0x282c10u &&
        (call.instruction == 0xbb8a0u || call.instruction == 0x1cc2c4u);
    if (call.tail || (!pressure && !dirty))
        return false;
    const auto continuation = call.instruction + 5u;
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Clone physics maintenance requires its original return frame");
    if (dirty && !can_return_from_dirty_object_gate(memory))
        return false;
    run(memory, abi, fp, services, observe, [&](Frame &frame) {
        if (pressure)
            native_campaign_checkpoint_pressure_tu15::drain_entered(frame, continuation);
        else
            return_from_dirty_object_gate(frame, continuation);
    });
    return true;
}
} // namespace halo2
