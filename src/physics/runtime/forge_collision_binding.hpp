#pragma once
#include <cstdint>
#include <functional>
#include <utility>

namespace halo2 {
class SourcePhysicsContactMemory;

// Some projectile movement calls reach the TU1.5 segment owner directly,
// inside a translated unit. Bind the current world's additional geometry
// at that common owner, including when an online rewind reruns the query.
class ForgeCollisionBinding {
public:
    using Query = std::function<bool(std::uint32_t origin, std::uint32_t displacement,
                                     std::uint32_t result)>;
    ForgeCollisionBinding(SourcePhysicsContactMemory &bank, Query callback)
        : query(std::move(callback)), bank_(bank), previous_(active_) { active_ = this; }
    ForgeCollisionBinding(const ForgeCollisionBinding &) = delete;
    ForgeCollisionBinding &operator=(const ForgeCollisionBinding &) = delete;
    ~ForgeCollisionBinding() { active_ = previous_; }

    static const ForgeCollisionBinding *find(const SourcePhysicsContactMemory &bank) {
        return active_ && &active_->bank_ == &bank ? active_ : nullptr;
    }
    const Query query;
private:
    SourcePhysicsContactMemory &bank_;
    const ForgeCollisionBinding *previous_;
    static inline thread_local const ForgeCollisionBinding *active_{};
};
} // namespace halo2
