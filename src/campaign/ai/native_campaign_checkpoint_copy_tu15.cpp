#include "halo2/native_campaign_checkpoint_copy_tu15.hpp"

#include "native_campaign_checkpoint_slot_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word checkpoint_slot = 0x4f0434u;
constexpr Word checkpoint_slots = 0x4f0438u;
constexpr Word arena_metadata = 0x4f2964u;
constexpr Word slot_bytes = 0x1288u;
constexpr Word present = 0x4f0432u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word physics_islands = 0x52be48u;
constexpr Word none = 0xffffffffu;

void store(Frame &s, Word pc, Word address, Word value, unsigned bytes) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, bytes, value);
}

void scan_checkpoint_objects(Frame &s) {
    native_object_scan_detail::run_source_abi(s);
}

// The 1CDC60 return for a registered island owner with an empty list.
void finish_empty_islands(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1cdc60u);
    esp = flags.minus(esp, 0x10u, 4u);
    eax = s.read(0x1cdc63u, physics_islands);
    ecx = s.read(0x1cdc68u, eax + 0xcu);
    s.push_word(0x1cdc6bu, esi);
    s.at(0x1cdc6cu);
    esi = flags.logic(0u, 4u);
    s.at(0x1cdc6eu);
    flags.logic(ecx, 4u);
    s.store(0x1cdc70u, esp + 0x10u, esi);
    s.at(0x1cdc74u);
    if (!flags.zf && !flags.sf)
        throw std::runtime_error("Checkpoint island list changed before its native return");
    esi = s.pop_word(0x1cdd57u);
    s.at(0x1cdd58u);
    esp = flags.plus(esp, 0x10u, 4u);
    s.finish(0x1cdd5bu, 0x1cb691u);
}

// Rebuild the ordinary post-save physics object list. Both original passes
// use the shared BCEE0 iterator with its actual stack cursor and mask.
void rebuild_checkpoint_objects(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1cb5b0u);
    esp = flags.minus(esp, 0x14u, 4u);
    s.push_word(0x1cb5b3u, ebx);
    s.push_word(0x1cb5b4u, ebp);
    s.push_word(0x1cb5b5u, esi);
    s.push_word(0x1cb5b6u, edi);
    s.at(0x1cb5b7u);
    eax = esp + 0x14u;
    s.at(0x1cb5bbu);
    edi = flags.logic(none, 4u);
    s.at(0x1cb5beu);
    ebx = flags.logic(0u, 4u);
    s.at(0x1cb5c0u);
    ebp = 0x86868686u;
    s.push_word(0x1cb5c5u, eax);
    s.store(0x1cb5c6u, esp + 0x24u, ebp);
    s.store(0x1cb5cau, esp + 0x18u, edi);
    store(s, 0x1cb5ceu, esp + 0x1cu, ebx, 1u);
    store(s, 0x1cb5d2u, esp + 0x1eu, ebx, 2u);
    s.store(0x1cb5d7u, esp + 0x20u, edi);
    s.push_word(0x1cb5dbu, 0x1cb5e0u);
    scan_checkpoint_objects(s);
    s.at(0x1cb5e0u);
    flags.minus(eax, ebx, 4u);
    esi = s.read(0x1cb5e2u, object_pool);
    s.store(0x1cb5e8u, esp + 0x10u, eax);
    s.at(0x1cb5ecu);
    if (!flags.zf)
        s.at(0x1cb5eeu);
    while (!flags.zf) {
        eax = s.read(0x1cb5f0u, esp + 0x1cu);
        edx = s.read(0x1cb5f4u, esi + 0x44u);
        s.at(0x1cb5f7u);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0x1cb5fcu);
        ecx = eax * 3u;
        eax = s.read(0x1cb5ffu, edx + ecx * 4u + 8u);
        s.at(0x1cb603u);
        ecx = esp + 0x14u;
        s.push_word(0x1cb607u, ecx);
        s.store(0x1cb608u, eax + 0xb4u, edi);
        s.push_word(0x1cb60eu, 0x1cb613u);
        scan_checkpoint_objects(s);
        s.at(0x1cb613u);
        flags.minus(eax, ebx, 4u);
        s.store(0x1cb615u, esp + 0x10u, eax);
        s.at(0x1cb619u);
    }
    s.at(0x1cb61bu);
    edx = esp + 0x14u;
    s.push_word(0x1cb61fu, edx);
    s.store(0x1cb620u, esp + 0x24u, ebp);
    s.store(0x1cb624u, esp + 0x18u, edi);
    store(s, 0x1cb628u, esp + 0x1cu, ebx, 1u);
    store(s, 0x1cb62cu, esp + 0x1eu, ebx, 2u);
    s.store(0x1cb631u, esp + 0x20u, edi);
    s.push_word(0x1cb635u, 0x1cb63au);
    scan_checkpoint_objects(s);
    s.at(0x1cb63au);
    flags.minus(eax, ebx, 4u);
    s.store(0x1cb63cu, esp + 0x10u, eax);
    s.at(0x1cb640u);
    while (!flags.zf) {
        ebp = s.read(0x1cb642u, esp + 0x1cu);
        ecx = s.read(0x1cb646u, esi + 0x44u);
        s.at(0x1cb649u);
        eax = ebp;
        s.at(0x1cb64bu);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0x1cb650u);
        eax *= 3u;
        edx = s.read(0x1cb653u, ecx + eax * 4u + 8u);
        flags.minus(s.read(0x1cb657u, edx + 0xb4u), edi, 4u);
        s.at(0x1cb65du);
        if (flags.zf) {
            s.call(0x1cb65fu, 0x1496f0u, 0x1cb664u);
            s.push_word(0x1cb664u, ebp);
            s.call(0x1cb665u, 0x1cc190u, 0x1cb66au, 4u);
            s.call(0x1cb66au, 0x282c10u, 0x1cb66fu);
            s.call(0x1cb66fu, 0x1496f0u, 0x1cb674u);
            esi = s.read(0x1cb674u, object_pool);
        }
        s.at(0x1cb67au);
        eax = esp + 0x14u;
        s.push_word(0x1cb67eu, eax);
        s.push_word(0x1cb67fu, 0x1cb684u);
        scan_checkpoint_objects(s);
        s.at(0x1cb684u);
        flags.minus(eax, ebx, 4u);
        s.store(0x1cb686u, esp + 0x10u, eax);
        s.at(0x1cb68au);
    }
    if (std::bit_cast<std::int32_t>(r(s.memory, r(s.memory, physics_islands, 4u) + 0xcu, 4u)) <= 0) {
        s.push_word(0x1cb68cu, 0x1cb691u);
        finish_empty_islands(s);
    } else {
        s.call(0x1cb68cu, 0x1cdc60u, 0x1cb691u);
    }
    ecx = s.read(0x1cb691u, 0x51df54u);
    edx = s.read(0x1cb697u, ecx + 8u);
    edi = s.pop_word(0x1cb69au);
    esi = s.pop_word(0x1cb69bu);
    ebp = s.pop_word(0x1cb69cu);
    s.store(0x1cb69du, 0x48b86cu, edx);
    ebx = s.pop_word(0x1cb6a3u);
    s.at(0x1cb6a4u);
    esp = flags.plus(esp, 0x14u, 4u);
    s.finish(0x1cb6a7u, 0x1cc184u);
}

// 1CC130's zero-argument route reopens the ordinary physics scope after
// the bytes have been copied. Other policy bits use distinct callers.
void finish_ordinary_checkpoint_scope(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x1cc130u, 0x48b864u);
    s.push_word(0x1cc136u, ebx);
    s.set(3, s.read(0x1cc137u, esp + 8u, 1u), 1u);
    s.at(0x1cc13bu);
    ecx = flags.increment(ecx, 4u, true);
    s.at(0x1cc13cu);
    flags.logic(s.reg(3, 1u) & 2u, 1u);
    s.store(0x1cc13fu, 0x48b864u, ecx);
    s.at(0x1cc145u);
    s.at(0x1cc172u);
    flags.logic(s.reg(3, 1u) & 1u, 1u);
    ebx = s.pop_word(0x1cc175u);
    s.at(0x1cc176u);
    store(s, 0x1cc178u, 0x48b870u, 1u, 1u);
    s.push_word(0x1cc17fu, 0x1cc184u);
    rebuild_checkpoint_objects(s);
    s.finish(0x1cc184u, 0x1269c0u, 4u);
}

void copy_checkpoint(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    // Only the two real rotating slots own checkpoint record storage.
    const auto continuation = r(s.memory, esp + 8u, 4u);
    if (r(s.memory, checkpoint_slot, 2u) > 1u ||
        !native_campaign_checkpoint_slot_detail::is_writer_return(continuation) ||
        r(s.memory, 0x47a8f0u, 4u) != 0x1cc130u)
        throw std::runtime_error("Checkpoint copy requires its original ordinary slot and writer frame");
    edi = std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x126991u, checkpoint_slot, 2u)));
    esi = s.read(0x126998u, arena_metadata);
    s.at(0x12699eu);
    edi = flags.product(edi, slot_bytes);
    store(s, 0x1269a4u, present, 1u, 1u);
    s.at(0x1269abu);
    ecx = slot_bytes / 4u;
    s.at(0x1269b0u);
    edi = flags.plus(edi, checkpoint_slots, 4u);
    s.push_word(0x1269b6u, 0u);
    const auto stride = (s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
    while (ecx) {
        const auto value = s.read(0x1269b8u, esi);
        w(s.memory, s.observe, 0x1269b8u, edi, 4u, value);
        esi += stride;
        edi += stride;
        --ecx;
    }
    if (s.read(0x1269bau, 0x47a8f0u) != 0x1cc130u)
        throw std::runtime_error("Checkpoint scope callback identity changed");
    s.push_word(0x1269bau, 0x1269c0u);
    finish_ordinary_checkpoint_scope(s);
    ecx = s.read(0x1269c0u, 0x4922d0u);
    edx = s.read(0x1269c6u, 0x4922d4u);
    edi = s.pop_word(0x1269ccu);
    s.store(0x1269cdu, 0x4f2c68u, ecx);
    s.store(0x1269d3u, 0x4f2c6cu, edx);
    esi = s.pop_word(0x1269d9u);
    s.finish(0x1269dau, continuation);
}

void prepare_activity(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x69480u, 0x4dc040u, 1u), 1u);
    s.at(0x69485u);
    flags.logic(s.reg(0, 1u), 1u);
    s.at(0x69487u);
    if (!flags.zf) {
        s.set(0, s.read(0x69489u, esp + 4u, 1u), 1u);
        s.at(0x6948du);
        s.set(2, 1u, 1u);
        s.at(0x6948fu);
        flags.logic(s.reg(0, 1u) & s.reg(2, 1u), 1u);
        s.at(0x69491u);
        if (flags.zf) {
            ecx = s.read(0x69493u, 0x4dc04cu);
            eax = s.read(0x69499u, ecx + 8u);
            s.at(0x6949cu);
            flags.minus(eax, 3u, 4u);
            s.at(0x6949fu);
            if (!flags.zf) {
                s.at(0x694a1u);
                flags.minus(eax, 5u, 4u);
                s.at(0x694a4u);
                if (!flags.zf)
                    store(s, 0x694a6u, ecx + 0x2eu, s.reg(2, 1u), 1u);
            }
        }
    }
    s.finish(0x694a9u, 0x126944u, 4u);
}

void with_frame(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe, void (*body)(Frame &)) {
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

void native_campaign_checkpoint_copy_tu15(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    with_frame(memory, abi, fp, services, observe, copy_checkpoint);
}

void native_campaign_checkpoint_prepare_activity_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, abi.gp[4], 4u) != 0x126944u)
        throw std::runtime_error("Checkpoint prepare owner requires its original table frame");
    with_frame(memory, abi, fp, services, observe, prepare_activity);
}
} // namespace halo2
