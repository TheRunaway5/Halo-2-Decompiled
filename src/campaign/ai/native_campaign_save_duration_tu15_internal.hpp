#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_campaign_save_duration_detail {
using namespace native_campaign_ai_behavior_score_detail;

inline void store_ticks(Frame &frame, Word site, Word address, Word single_bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    namespace x87 = native_raw_x87_detail;
    x87::Scope scope(frame);
    scope.require_capacity(1);
    asm volatile("flds %0" :: "m"(single_bits) : "memory", "st");
    scope.io([&] { frame.at(site); });

    // FISTP consumes ST(0) only after the destination write commits.
    const auto before = x87::capture();
    Word ticks{};
    asm volatile("fistpl %0" : "=m"(ticks) :: "memory", "st");
    const auto after = x87::capture();
    x87::restore(before);
    bool written = false;
    try {
        scope.io([&] {
            const SourcePhysicsContactRecordObserver committed = frame.observe
                ? SourcePhysicsContactRecordObserver([&](const auto &store) {
                      written = true;
                      frame.observe(store);
                  })
                : SourcePhysicsContactRecordObserver{};
            w(frame.memory, committed, site, address, 4u, ticks);
        });
    } catch (...) {
        if (written)
            x87::restore(after);
        throw;
    }
    x87::restore(after);
#else
    throw std::runtime_error("Campaign save timer requires a native x87 backend");
#endif
}
} // namespace halo2::native_campaign_save_duration_detail
