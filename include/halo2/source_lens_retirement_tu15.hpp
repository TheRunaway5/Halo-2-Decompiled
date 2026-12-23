#pragma once

#include "halo2/physics_contact_record.hpp"
#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

namespace halo2 {

// The command's 2E1C0 can complete with an empty table while its display
// still holds queries for that object index. Keep the call arguments, never
// query slots or masks, until the next command publication. Both banks and
// their executors must outlive this binding. Only the command executor
// records calls. Only the designated display executor may replay them.
class SourceLensRetirementTu15 final {
    enum class Phase { recording, published, replaying };
    struct Binding {
        const SourcePhysicsContactMemory& command;
        SourcePhysicsContactMemory& display;
        const std::thread::id recipient;
        std::vector<std::uint32_t> objects;
        std::uint64_t generation{};
        std::atomic<Phase> phase{Phase::recording};
        Binding(const SourcePhysicsContactMemory& source,SourcePhysicsContactMemory& target,
                std::thread::id executor):command(source),display(target),recipient(executor) {}
    };
    std::shared_ptr<Binding> binding_;
    inline static thread_local std::weak_ptr<Binding> active_;
public:
    SourceLensRetirementTu15(const SourcePhysicsContactMemory& command,SourcePhysicsContactMemory& display,
                             std::thread::id recipient=std::this_thread::get_id());
    SourceLensRetirementTu15(const SourceLensRetirementTu15&)=delete;
    SourceLensRetirementTu15& operator=(const SourceLensRetirementTu15&)=delete;

    // Called only after the complete native routine (including RET). The
    // generated ABI owner and typed factory share this observation point.
    static void completed(const SourcePhysicsContactMemory& command,std::uint32_t object);

    // A published packet owns the object sequence up to this boundary.
    // Completions arriving later belong to the next display, even if the
    // recipient has yet to consume this one. No pointer into a query table
    // or command vector is handed to the recipient.
    class Packet final {
        friend class SourceLensRetirementTu15;
        std::weak_ptr<Binding> origin_;
        std::vector<std::uint32_t> objects_;
        std::uint64_t generation_{};
        Packet()=default;
    public:
        Packet(Packet&&)=default;
        Packet& operator=(Packet&&)=default;
    };
    Packet publish(std::uint64_t generation);
    // After the previous lens finish (including rollback), before begin.
    // A rejected handoff leaves the packet with its sender.
    void replay(Packet&&);
};

namespace detail {
// Typed 2E1C0 uses the caller's actual view for reads and stores. A nested
// factory can supply its underlying World separately for identity only.
void retire_object_lens_queries_tu15(SourcePhysicsContactMemory& memory,std::uint32_t object,
                                     const SourcePhysicsContactMemory& owner);
}
} // namespace halo2
