#include "halo2/native_campaign_checkpoint_writer_tu15.hpp"

#include "halo2/native_campaign_checkpoint_copy_tu15.hpp"
#include "native_campaign_checkpoint_slot_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

void prepare_checkpoint(Frame &s) {
    auto &esi = s.gp[6];
    auto &edi = s.gp[7];
    s.push_word(0x126930u, esi);
    s.push_word(0x126931u, edi);
    s.at(0x126932u);
    esi = 0x47a8e0u;
    s.at(0x126937u);
    edi = 4u;
    s.at(0x12693cu);
    do {
        s.push_word(0x126940u, 0u);
        const auto target = r(s.memory, esi, 4u);
        s.call(0x126942u, target, 0x126944u, 4u);
        s.at(0x126944u);
        esi = s.flags.plus(esi, 4u, 4u);
        s.at(0x126947u);
        edi = s.flags.increment(edi, 4u, true);
        s.at(0x126948u);
    } while (!s.flags.zf);
}

} // namespace

void native_campaign_checkpoint_writer_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointWriterPhaseTu15 phase) {
    {
        FpScope controls(abi.floating_point.value_or(fp));
        Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        frame.load(abi);
        try {
            const auto return_slot = frame.gp[4] + (phase == NativeCheckpointWriterPhaseTu15::begin ? 0u : 8u);
            if (!native_campaign_checkpoint_slot_detail::is_writer_return(r(memory, return_slot, 4u)))
                throw std::runtime_error("Checkpoint writer requires an original deferred or restore caller");
            if (phase == NativeCheckpointWriterPhaseTu15::begin)
                prepare_checkpoint(frame);
            native_campaign_checkpoint_slot_detail::rotate_slot(frame);
            frame.call(0x12698cu, 0x21bc00u, 0x126991u);
        } catch (...) {
            abi = frame.save();
            throw;
        }
        abi = frame.save();
    }
    native_campaign_checkpoint_copy_tu15(memory, abi, fp, services, observe);
}

} // namespace halo2
