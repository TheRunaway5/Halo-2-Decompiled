#include "halo2/native_campaign_checkpoint_locations_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_bsp_leaves.hpp"
#include "physics/runtime/native_tu15_point_location.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word selected_bsp = 0x474c24u;
constexpr Word local_player_state = 0x4f54f0u;
constexpr Word location_state = 0x51df70u;
constexpr Word first_point = 0x4f655cu;
constexpr Word view_stride = 0x358u;
constexpr Word end_points = first_point + 4u * view_stride;
constexpr Word none = 0xffffffffu;

Word sign_half(Word bits) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(bits)));
}

void publish_locations(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x171e50u, esp + 4u);
    s.at(0x171e54u);
    eax = flags.right(eax, 4u, 4u, false);
    s.at(0x171e57u);
    s.set(0, ~eax, 1u);
    s.at(0x171e59u);
    esp = flags.minus(esp, 8u, 4u);
    s.at(0x171e5cu);
    flags.logic(eax & 1u, 1u);
    s.at(0x171e5eu);
    if (!flags.zf) {
        ecx = sign_half(s.read(0x171e64u, selected_bsp, 2u));
        edx = s.read(0x171e6bu, local_player_state);
        s.push_word(0x171e71u, ebx);
        ebx = s.read(0x171e72u, location_state);
        s.push_word(0x171e78u, ebp);
        s.push_word(0x171e79u, esi);
        s.at(0x171e7au);
        edx = flags.plus(edx, 0xcu, 4u);
        s.store(0x171e7du, ebx, ecx);
        s.push_word(0x171e7fu, edi);
        s.at(0x171e80u);
        ebx = flags.plus(ebx, 4u, 4u);
        s.at(0x171e83u);
        edi = first_point;
        s.store(0x171e88u, esp + 0x1cu, edx);
        s.at(0x171e8cu);
        ebp = flags.logic(0u, 4u);
        s.at(0x171e8eu);
        do {
            s.at(0x171e90u);
            flags.minus(ebp, 0u - view_stride, 4u);
            s.store(0x171e96u, ebx, none);
            s.at(0x171e9cu);
            if (!flags.zf) {
                eax = s.read(0x171e9eu, esp + 0x1cu);
                flags.minus(s.read(0x171ea2u, eax), none, 4u);
                s.at(0x171ea5u);
                s.set(0, !flags.zf, 1u);
                s.at(0x171ea8u);
                flags.logic(eax & 0xffu, 1u);
                s.at(0x171eaau);
                if (!flags.zf) {
                    s.at(0x171eacu);
                    edx = edi;
                    s.at(0x171eaeu);
                    esi = esp + 0x10u;
                    s.call(0x171eb2u, 0x11e600u, 0x171eb7u);
                    ecx = sign_half(s.read(0x171eb7u, esp + 0x14u, 2u));
                    s.store(0x171ebcu, ebx, ecx);
                }
            }
            edx = s.read(0x171ebeu, esp + 0x1cu);
            s.at(0x171ec2u);
            edi = flags.plus(edi, view_stride, 4u);
            s.at(0x171ec8u);
            edx = flags.plus(edx, 4u, 4u);
            s.at(0x171ecbu);
            ebp = flags.plus(ebp, view_stride, 4u);
            s.at(0x171ed1u);
            ebx = flags.plus(ebx, 4u, 4u);
            s.at(0x171ed4u);
            flags.minus(edi, end_points, 4u);
            s.store(0x171edau, esp + 0x1cu, edx);
            s.at(0x171edeu);
        } while (flags.sf != flags.of);
        edi = s.pop_word(0x171ee0u);
        esi = s.pop_word(0x171ee1u);
        ebp = s.pop_word(0x171ee2u);
        ebx = s.pop_word(0x171ee3u);
    }
    s.at(0x171ee4u);
    esp = flags.plus(esp, 8u, 4u);
    s.finish(0x171ee7u, 0x126944u, 4u);
}

void walk_checkpoint_bsp(Frame &s) {
    namespace leaves = native_tu15_leaves;
    struct Io {
        Frame &frame;
        Word rd(Word pc, Word address, unsigned width) { return frame.read(pc, address, width); }
        void st(Word pc, Word address, unsigned width, Word value) {
            frame.at(pc);
            w(frame.memory, frame.observe, pc, address, width, value);
        }
    } io{s};
    leaves::Machine<decltype(s.flags)> machine{s.gp, {}, s.flags};
    for (unsigned i = 0; i < 8u; ++i)
        machine.x[i] = s.xmm[i];
    try {
        leaves::kernel_14cdb0(io, machine);
    } catch (...) {
        machine.materialize_fault_flags();
        leaves::publish_machine(s, machine);
        throw;
    }
    leaves::publish_machine(s, machine);
}

void locate_checkpoint_point(Frame &s) {
    const auto caller = s.gp[4];
    if (s.active_mmx || r(s.memory, caller, 4u) != 0x171eb7u)
        throw std::runtime_error("Checkpoint location requires its original camera point frame");
    Word cursor = 0x11e600u;
    auto leaf = [](Frame &child) { walk_checkpoint_bsp(child); };
    native_point_location_detail::PointLocation<Frame, decltype(leaf)> location(s, &cursor, nullptr, leaf);
    location.load();
    location.run();
    s.at(cursor);
    if (s.gp[4] != caller + 4u)
        throw std::runtime_error("Checkpoint location left an unbalanced camera point frame");
}

void run_location(void (*body)(Frame &), SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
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

void native_campaign_checkpoint_locations_tu15(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    run_location(publish_locations, memory, abi, fp, services, observe);
}

void native_campaign_checkpoint_point_location_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_location(locate_checkpoint_point, memory, abi, fp, services, observe);
}

} // namespace halo2
