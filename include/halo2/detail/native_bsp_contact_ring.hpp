#pragma once

#include <cstdint>

namespace halo2::native_bsp_contact_ring_detail {

enum class RingProgress { next, complete, outside };

struct RingStep {
    std::uint32_t edge;
    RingProgress progress;
};

inline RingStep follow_edge(std::uint32_t next, std::uint32_t first) {
    return {next, next == first ? RingProgress::complete : RingProgress::next};
}

// Each access policy determines the next edge and may reread the ring's
// first edge. The physical ABI keeps those rereads visible to its caller.
template<class VisitEdge>
bool walk_ring(std::uint32_t edge, VisitEdge visit) {
    for (;;) {
        const auto step = visit(edge);
        if (step.progress != RingProgress::next)
            return step.progress == RingProgress::complete;
        edge = step.edge;
    }
}

} // namespace halo2::native_bsp_contact_ring_detail
