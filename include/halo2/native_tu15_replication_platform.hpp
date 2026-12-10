#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "halo2/native_synchronization.hpp"
#include "halo2/source_runtime_memory.hpp"

#include <bit>
#include <chrono>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>

namespace halo2 {

class NativeTu15ReplicationPlatform {
public:
    static constexpr std::uint32_t first_handle = 0xf6400001u;
    static constexpr std::uint64_t handle_limit = 0xf6410000ull;

    enum class SemaphoreKind : std::uint8_t { Class, Pool };
    struct Binding {
        std::uint32_t slot{};
        SemaphoreKind kind{};
        bool operator==(const Binding &) const = default;
    };
    struct Checkpoint {
        NativeSynchronization::Checkpoint synchronization;
        std::map<std::uint32_t, Binding> handles;
        bool operator==(const Checkpoint &) const = default;
    };

    class PreparedRestore {
    public:
        PreparedRestore(PreparedRestore &&) noexcept = default;
        PreparedRestore &operator=(PreparedRestore &&) noexcept = default;
        bool for_owner(const NativeTu15ReplicationPlatform &owner) const noexcept {
            return owner_ == &owner && lock_.owns_lock() && synchronization_.for_owner(owner.synchronization_);
        }
    private:
        friend class NativeTu15ReplicationPlatform;
        PreparedRestore(const NativeTu15ReplicationPlatform &owner, std::unique_lock<std::mutex> lock,
                        NativeSynchronization::PreparedRestore synchronization,
                        std::map<std::uint32_t, Binding> handles)
            :owner_(&owner),lock_(std::move(lock)),synchronization_(std::move(synchronization)),
             handles_(std::move(handles)) {}
        const NativeTu15ReplicationPlatform *owner_;
        std::unique_lock<std::mutex> lock_;
        NativeSynchronization::PreparedRestore synchronization_;
        std::map<std::uint32_t, Binding> handles_;
    };

    static bool owns(const SourcePhysicsContactRuntimeCall &call) {
        return !call.tail && ((call.instruction==0x2e0294u && call.target==0x800000c1u) ||
            (call.instruction==0x2e02d0u && call.target==0x800000deu) ||
            (call.instruction==0x2e037fu && call.target==0x800000eau) ||
            (call.instruction==0x2e0451u && call.target==0x80000063u) ||
            (call.instruction==0x2dbe2eu && call.target==0x800000bbu));
    }

    static bool owns_world_call(const SourceRuntimeMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                                const SourcePhysicsContactRuntimeAbi &abi) {
        if (!owns(call))
            return false;
        if (call.instruction == 0x2e0294u) {
            const auto constructor = read(memory, abi.gp[5] + 4u);
            return constructor == 0x334ffbu || constructor == 0x33a08au;
        }
        if (call.instruction == 0x2e0451u) {
            const auto caller = read(memory, abi.gp[5] + 0x10u);
            return caller == 0x334fe1u || caller == 0x33a06fu;
        }
        const auto handle = read(memory, abi.gp[4] + 4u);
        return handle >= first_handle && handle < handle_limit;
    }

    void run(SourceRuntimeMemory &memory, const SourcePhysicsContactRuntimeCall &call,
             SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observer) {
        if (!owns(call))
            throw std::invalid_argument("Native replication semaphore call differs from its source owner");
        const auto sp = abi.gp[4];
        const auto arg = [&](unsigned index) { return read(memory, sp + 4u * (index + 1u)); };
        switch (call.instruction) {
        case 0x2e0294u: {
            require_frame(memory, sp, 0x41b728u, call.target, 0x2e029au, 4u);
            const auto output = arg(0);
            const auto frame = abi.gp[5];
            const auto receiver = abi.gp[6];
            const auto constructor = read(memory, frame + 4u);
            const Binding binding = constructor == 0x334ffbu ? Binding{receiver + 8u, SemaphoreKind::Class}
                                                           : Binding{receiver, SemaphoreKind::Pool};
            const auto maximum = arg(3);
            if (frame > 0xffffffebu || receiver > 0xfffffff7u ||
                (constructor != 0x334ffbu && constructor != 0x33a08au) || output != frame + 0x14u ||
                arg(1) || arg(2) || !maximum || maximum > INT32_MAX ||
                maximum != binding_limit(memory, binding) || read(memory, binding.slot))
                throw std::invalid_argument("Native replication semaphore constructor operands differ");
            memory.validate_mutable_view(output, 4u);
            memory.validate_mutable_view(binding.slot, 4u);
            std::lock_guard registry(registry_);
            for (const auto &[handle, current] : handles_)
                if (current.slot == binding.slot)
                    throw std::invalid_argument("Native replication semaphore slot is already owned");
            const auto created = services_.create_semaphore(0, std::int32_t(maximum));
            if (created.error)
                throw std::system_error(created.error);
            try {
                handles_.emplace(created.handle, binding);
                write(memory, output, created.handle, call.instruction, observer);
            } catch (...) {
                handles_.erase(created.handle);
                (void)synchronization_.close_semaphore(created.handle);
                throw;
            }
            finish(abi, 4u, 0);
            return;
        }
        case 0x2e02d0u: {
            require_frame(memory, sp, 0x41b72cu, call.target, 0x2e02d6u, 3u);
            const auto handle = arg(0);
            require_published(memory, handle);
            const auto output = arg(2);
            if (output)
                memory.validate_mutable_view(output, 4u);
            const auto released = services_.release_semaphore(handle, std::bit_cast<std::int32_t>(arg(1)));
            if (released.error)
                throw std::system_error(released.error);
            if (output)
                write(memory, output, std::uint32_t(released.previous_count.value()), call.instruction, observer);
            finish(abi, 3u, 0);
            return;
        }
        case 0x2e037fu: {
            require_frame(memory, sp, 0x41b738u, call.target, 0x2e0385u, 4u);
            const auto handle = arg(0);
            if (arg(1) != 1u || arg(2))
                throw std::invalid_argument("Native replication semaphore wait requires original nonalertable mode");
            require_published(memory, handle);
            const auto timeout = arg(3);
            const auto milliseconds = timeout ? relative_milliseconds(memory, timeout) : 0xffffffffu;
            const auto result = services_.wait(handle, milliseconds);
            if (result.state == NativeSynchronizationWaitState::Failed)
                throw std::system_error(result.error);
            // NT wait returns STATUS_SUCCESS or STATUS_TIMEOUT. The host
            // operation above acquired a real permit or reached its deadline.
            finish(abi, 4u, result.state == NativeSynchronizationWaitState::TimedOut ? 0x102u : 0);
            return;
        }
        case 0x2e0451u:
            require_frame(memory, sp, 0x41b740u, call.target, 0x2e0457u, 3u);
            if (arg(0) != 1u || arg(1) || !arg(2) || relative_milliseconds(memory, arg(2)) != 1u)
                throw std::invalid_argument("Native replication semaphore creation delay differs");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            finish(abi, 3u, 0);
            return;
        case 0x2dbe2eu: {
            require_frame(memory, sp, 0x41b624u, call.target, 0x2dbe34u, 1u);
            const auto continuation = read(memory, sp + 8u);
            const auto lock = abi.gp[6];
            Binding expected;
            if (continuation == 0x335182u)
                expected = {lock + 8u, SemaphoreKind::Class};
            else if (continuation == 0x33a1e2u || continuation == 0x33a202u)
                expected = {lock + (continuation == 0x33a1e2u ? 0x18u : 0x10u), SemaphoreKind::Pool};
            else
                throw std::invalid_argument("Native replication semaphore close caller differs");
            const auto handle = arg(0);
            std::lock_guard registry(registry_);
            const auto binding = handles_.find(handle);
            if (binding == handles_.end() || binding->second != expected || read(memory, expected.slot) != handle)
                throw std::invalid_argument("Native replication semaphore close lacks its published handle");
            if (const auto error = synchronization_.close_semaphore(handle))
                throw std::system_error(error);
            handles_.erase(binding);
            finish(abi, 1u, 0);
            return;
        }
        default:
            throw std::logic_error("Native replication semaphore owner changed");
        }
    }

    std::optional<Checkpoint> checkpoint(const SourceRuntimeMemory &memory) const {
        std::lock_guard registry(registry_);
        auto native = synchronization_.checkpoint();
        if (native.next == first_handle)
            return std::nullopt;
        Checkpoint saved{std::move(native), handles_};
        validate_bindings(memory, saved);
        return saved;
    }

    PreparedRestore prepare_restore(const SourceRuntimeMemory &replacement,
                                    const std::optional<Checkpoint> &saved) const {
        std::unique_lock registry(registry_);
        const Checkpoint empty{{1, first_handle, first_handle, handle_limit, {}}, {}};
        const auto &candidate = saved ? *saved : empty;
        validate_bindings(replacement, candidate);
        return PreparedRestore(*this, std::move(registry), synchronization_.prepare_restore(candidate.synchronization),
                               candidate.handles);
    }

    bool commit_restore(PreparedRestore &&prepared) noexcept {
        if (!prepared.for_owner(*this))
            return false;
        if (!synchronization_.commit_restore(std::move(prepared.synchronization_)))
            return false;
        handles_.swap(prepared.handles_);
        prepared.lock_.unlock();
        return true;
    }

private:
    NativeSynchronization synchronization_{{first_handle, handle_limit, true}};
    NativeSynchronizationServices services_ = synchronization_.services();
    mutable std::mutex registry_;
    std::map<std::uint32_t, Binding> handles_;

    static std::uint32_t read(const SourceRuntimeMemory &memory, std::uint32_t address) {
        std::array<std::byte, 4> bytes{};
        memory.read(address, bytes);
        return std::to_integer<std::uint32_t>(bytes[0]) | (std::to_integer<std::uint32_t>(bytes[1]) << 8u) |
            (std::to_integer<std::uint32_t>(bytes[2]) << 16u) | (std::to_integer<std::uint32_t>(bytes[3]) << 24u);
    }

    static void write(SourceRuntimeMemory &memory, std::uint32_t address, std::uint32_t value,
                      std::uint32_t instruction, const SourcePhysicsContactRecordObserver &observer) {
        std::array<std::byte, 4> bytes{};
        for (unsigned index = 0; index < bytes.size(); ++index)
            bytes[index] = std::byte(value >> (8u * index));
        if (!observer) {
            memory.write(address, bytes);
            return;
        }
        std::array<std::byte, 4> before{};
        memory.read(address, before);
        memory.write(address, bytes);
        observer({instruction, address, {before.begin(), before.end()}, {bytes.begin(), bytes.end()}});
    }

    static void require_frame(const SourceRuntimeMemory &memory, std::uint32_t stack, std::uint32_t import_slot,
                              std::uint32_t target, std::uint32_t resume, unsigned arguments) {
        if (stack > 0xffffffffu - 4u * (arguments + 1u) || read(memory, import_slot) != target || read(memory, stack) != resume)
            throw std::invalid_argument("Native replication semaphore import frame differs");
        (void)memory.view(stack, 4u * (arguments + 1u));
    }

    static void finish(SourcePhysicsContactRuntimeAbi &abi, unsigned arguments, std::uint32_t status) {
        abi.gp[0] = status;
        abi.gp[4] += 4u * (arguments + 1u);
    }

    static std::uint32_t relative_milliseconds(const SourceRuntimeMemory &memory, std::uint32_t interval) {
        if (interval > 0xfffffff8u)
            throw std::invalid_argument("Native replication semaphore delay escapes its source interval");
        const auto ticks = std::uint64_t(read(memory, interval)) | (std::uint64_t(read(memory, interval + 4u)) << 32u);
        const auto magnitude = std::uint64_t{0} - ticks;
        if ((ticks && (ticks >> 63u) == 0) || magnitude % 10000u || magnitude / 10000u >= 0xffffffffu)
            throw std::invalid_argument("Native replication semaphore relative delay differs");
        return std::uint32_t(magnitude / 10000u);
    }

    static std::uint32_t binding_limit(const SourceRuntimeMemory &memory, const Binding &binding) {
        if (!binding.slot || binding.slot % 4u || binding.slot < 4u)
            throw std::invalid_argument("Native replication semaphore slot alignment differs");
        if (binding.kind == SemaphoreKind::Class)
            return read(memory, binding.slot - 4u);
        if (binding.kind == SemaphoreKind::Pool)
            return 0x100u;
        throw std::invalid_argument("Unknown replication semaphore ownership kind");
    }

    void require_published(const SourceRuntimeMemory &memory, std::uint32_t handle) const {
        std::lock_guard registry(registry_);
        const auto owner = handles_.find(handle);
        if (owner == handles_.end() || read(memory, owner->second.slot) != handle)
            throw std::invalid_argument("Native replication semaphore operation lacks its published handle");
    }

    static void validate_bindings(const SourceRuntimeMemory &memory, const Checkpoint &saved) {
        if (saved.handles.size() != saved.synchronization.objects.size())
            throw std::invalid_argument("Native replication semaphore checkpoint has orphaned handles");
        std::set<std::uint32_t> slots;
        for (const auto &object : saved.synchronization.objects) {
            const auto handle = saved.handles.find(object.handle);
            if (handle == saved.handles.end() || object.kind != NativeSynchronization::ObjectKind::Semaphore ||
                object.limit <= 0 || !slots.insert(handle->second.slot).second ||
                binding_limit(memory, handle->second) != std::uint32_t(object.limit) ||
                read(memory, handle->second.slot) != object.handle)
                throw std::invalid_argument("Native replication semaphore checkpoint ownership differs");
            memory.validate_mutable_view(handle->second.slot, 4u);
        }
    }
};

} // namespace halo2
