#include "halo2/native_campaign_cinematic_clone_physics_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = UINT32_MAX;
constexpr Word object_pool = 0x4ecbd0u;

Word header(const SourcePhysicsContactMemory &memory, Word object) {
    return r(memory, r(memory, object_pool, 4u) + 0x44u, 4u) + (object & 0xffffu) * 12u;
}

void reject_weapon_component(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x1cc190u, object_pool);
    frame.push_word(0x1cc195u, g[ebx]);
    frame.push_word(0x1cc196u, g[ebp]);
    g[ebp] = frame.read(0x1cc197u, g[esp] + 0xcu);
    frame.push_word(0x1cc19bu, g[esi]);
    g[esi] = frame.read(0x1cc19cu, g[eax] + 0x44u);
    frame.at(0x1cc19fu);
    g[eax] = g[ebp];
    frame.at(0x1cc1a1u);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    frame.at(0x1cc1a6u);
    g[ecx] = g[eax] * 3u;
    frame.at(0x1cc1a9u);
    g[ebx] = g[esi] + g[ecx] * 4u;
    frame.set(ecx, frame.read(0x1cc1acu, g[ebx] + 3u, 1u), 1u);
    frame.at(0x1cc1afu);
    g[edx] = 1u;
    frame.at(0x1cc1b4u);
    g[edx] = frame.flags.shift(g[edx], frame.reg(ecx, 1u), 4u);
    frame.at(0x1cc1b6u);
    frame.flags.logic(g[edx] & 0x1883u, 4u);
    frame.at(0x1cc1bcu);
    if (!frame.flags.zf)
        throw std::runtime_error("Cinematic clone escaped the weapon component guard");
    g[esi] = frame.pop_word(0x1cc281u);
    g[ebp] = frame.pop_word(0x1cc282u);
    g[ebx] = frame.pop_word(0x1cc283u);
    frame.finish(0x1cc284u, 0x1cc2c4u, 4u);
}

void refresh_weapon(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x1cc290u, object_pool);
    g[edx] = frame.read(0x1cc296u, g[ecx] + 0x44u);
    frame.push_word(0x1cc299u, g[esi]);
    frame.push_word(0x1cc29au, g[edi]);
    g[edi] = frame.read(0x1cc29bu, g[esp] + 0x10u);
    frame.at(0x1cc29fu);
    g[eax] = g[edi];
    frame.at(0x1cc2a1u);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    frame.at(0x1cc2a6u);
    g[eax] *= 3u;
    g[eax] = frame.read(0x1cc2a9u, g[edx] + g[eax] * 4u + 8u);
    frame.flags.minus(frame.read(0x1cc2adu, g[eax] + 0xb4u), none, 4u);
    g[esi] = frame.read(0x1cc2b4u, g[eax] + 0x10u);
    frame.at(0x1cc2b7u);
    if (frame.flags.zf) {
        frame.call(0x1cc2b9u, 0x1496f0u, 0x1cc2beu);
        frame.push_word(0x1cc2beu, g[edi]);
        frame.push_word(0x1cc2bfu, 0x1cc2c4u);
        reject_weapon_component(frame);
        frame.call(0x1cc2c4u, 0x282c10u, 0x1cc2c9u);
        frame.call(0x1cc2c9u, 0x1496f0u, 0x1cc2ceu);
    }
    frame.at(0x1cc2ceu);
    frame.flags.minus(g[esi], none, 4u);
    frame.at(0x1cc2d1u);
    if (!frame.flags.zf)
        throw std::runtime_error("Cinematic clone weapon refresh encountered a child list");
    g[edi] = frame.pop_word(0x1cc30bu);
    g[esi] = frame.pop_word(0x1cc30cu);
    frame.finish(0x1cc30du, 0xbb8a0u, 8u);
}
} // namespace

bool native_campaign_clone_weapon_physics_owner_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    const bool refresh = call.instruction == 0xbb89bu && call.target == 0x1cc290u;
    const bool guard = call.instruction == 0x1cc2bfu && call.target == 0x1cc190u;
    if (call.tail || (!refresh && !guard)) return false;
    const auto sp = abi.gp[esp];
    if (sp < 0x10u || sp > none - 12u || r(memory, sp, 4u) != (refresh ? 0xbb8a0u : 0x1cc2c4u))
        throw std::runtime_error("Cinematic clone weapon refresh requires the original call frame");
    const auto object = r(memory, sp + 4u, 4u);
    if (object == none || (refresh && object != r(memory, sp + 8u, 4u)))
        throw std::runtime_error("Cinematic clone weapon refresh requires the selected object datum");
    const auto row = header(memory, object);
    if (r(memory, row, 2u) != object >> 16u || r(memory, row + 3u, 1u) != 2u)
        throw std::runtime_error("Cinematic clone weapon refresh requires the live weapon row");
    if (refresh) {
        const auto body = r(memory, row + 8u, 4u);
        if (!body || r(memory, body + 0x10u, 4u) != none)
            throw std::runtime_error("Cinematic clone weapon refresh requires a leaf weapon");
    }
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        if (refresh) refresh_weapon(frame);
        else reject_weapon_component(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2
