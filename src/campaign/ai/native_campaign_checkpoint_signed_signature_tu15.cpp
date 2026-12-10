#include "halo2/native_campaign_checkpoint_signed_signature_tu15.hpp"

#include "campaign/native_campaign_cache_sha1_tu15.hpp"
#include "campaign/native_campaign_cache_signature_lifecycle_tu15.hpp"
#include "campaign/native_campaign_cache_signature_sdk_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word begin_signature = 0x2e07e5u;
constexpr Word update_signature = 0x2e07f9u;
constexpr Word close_signature = 0x2e0847u;

bool worker_signature_call(Word site, Word entry) {
    return (entry == begin_signature && (site == 0x2b7728u || site == 0x2b789fu)) ||
        (entry == update_signature && (site == 0x2b7745u || site == 0x2b766au || site == 0x2b78b5u || site == 0x2b7a75u)) ||
        (entry == close_signature && (site == 0x2b756du || site == 0x2b75c3u || site == 0x2b7b2eu || site == 0x2b7ba8u));
}

void dispatch(Frame &frame, Word owner, Word site) {
    using native_campaign_cache_signature_sdk_tu15::SignatureSdk;
    using native_campaign_cache_signature_lifecycle_tu15::SignatureLifecycle;
    if (native_campaign_cache_sha1_tu15::run(frame, owner))
        return;
    switch (owner) {
    case begin_signature: SignatureSdk(frame, dispatch).begin(); return;
    case update_signature: SignatureSdk(frame, dispatch).update(); return;
    case close_signature: SignatureSdk(frame, dispatch).close(); return;
    case 0x2e073fu: SignatureSdk(frame, dispatch).update_sha1(); return;
    case 0x2e07a4u: SignatureLifecycle(frame, dispatch).begin_request(); return;
    case 0x2e06a7u: SignatureLifecycle(frame, dispatch).close_keyed(); return;
    default: break;
    }
    if ((owner != 0x2de70eu || site != 0x2db434u) && (owner != 0x2dee89u || site != 0x2db448u))
        throw std::runtime_error("Checkpoint signature escaped its current-title native services");
    const auto sp = frame.gp[4];
    if (sp > UINT32_MAX - 16u || r(frame.memory, sp, 4u) != site + 5u)
        throw std::runtime_error("Checkpoint signature lost its process heap frame");
    frame.required(site, owner, false);
    if (frame.gp[4] != sp + 16u)
        throw std::runtime_error("Checkpoint signature received an unbalanced process heap frame");
}

} // namespace

bool native_campaign_checkpoint_signed_signature_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if (!worker_signature_call(call.instruction, call.target))
        return false;
    const auto sp = abi.gp[4];
    if (call.tail || sp > UINT32_MAX - 16u || r(memory, sp, 4u) != call.instruction + 5u)
        throw std::runtime_error("Checkpoint signature requires its original worker frame");
    const auto argument = r(memory, sp + 4u, 4u);
    if (call.target == begin_signature ? argument != 0u : !argument || argument == UINT32_MAX || r(memory, argument, 4u))
        throw std::runtime_error("Checkpoint signature requires its current-title keyed context");

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame, call.target, call.instruction);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2
