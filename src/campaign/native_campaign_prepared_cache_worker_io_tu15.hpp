#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include "halo2/source_runtime_prepared_cache_tag_file.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2 {

// Synchronous file services for the selected prepared cache's queued 1AAA80
// callback. The owner keeps the file, registry binding, and worker serialized
// until the current job leaves the queue.
class NativeCampaignPreparedCacheWorkerIoTu15 {
public:
    NativeCampaignPreparedCacheWorkerIoTu15(SourceRuntimeMemory &bank, SourceRuntimePreparedCacheTagFile &file,
        std::uint32_t handle, std::uint32_t registry_slot, std::uint32_t active_slot=UINT32_MAX)
        : bank_(bank), file_(file), handle_(handle), slot_(registry_slot),
          active_slot_(active_slot==UINT32_MAX?registry_slot:active_slot) {
        if (!handle_ || handle_ == UINT32_MAX || slot_ >= 6u || active_slot_ >= 6u ||
            (slot_!=active_slot_ && (slot_>=3u || active_slot_<3u)))
            throw FormatError("Invalid prepared cache worker file identity");
    }

    std::uint32_t handle() const { return handle_; }

    bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                 SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
        const bool seek = call.instruction == 0x1aaab8u && call.target == 0x2dc378u;
        const bool read = call.instruction == 0x1aaad6u && call.target == 0x2dc131u;
        if (!seek && !read) return false;
        if (&memory != &bank_ || call.tail)
            throw FormatError("Prepared cache worker file call escaped its bank or call frame");
        require_selected_file();
        const auto sp = abi.gp[esp];
        if (sp > 0xffffffd4u || word(sp + 4u) != handle_)
            throw FormatError("Prepared cache worker file call lost its handle or stack frame");

        const auto request = abi.gp[esi];
        require_current_request(request);
        const auto requested = word(request + 8u);
        const auto progress = word(request + 0x14u);
        if (progress > requested || word(0x47b148u) != chunk_limit ||
            abi.gp[edi] != std::min(requested - progress, chunk_limit))
            throw FormatError("Prepared cache worker chunk differs from the pending read");
        if (seek) seek_file(abi, sp, request, observe);
        else read_file(abi, sp, request, progress, observe);
        return true;
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word cache_registry = 0x566ad8u;
    static constexpr Word active_cache = 0x569af0u;
    static constexpr Word cache_record_size = 0x804u;
    static constexpr Word queue_records = 0x4ecc38u;
    static constexpr Word queue_record_size = 0x40u;
    static constexpr Word current_node = 0x51db10u;
    static constexpr Word chunk_limit = 0x40000u;
    static constexpr Word no_access = 998u; // Authenticated kernel301 mapping for STATUS_ACCESS_VIOLATION.
    SourceRuntimeMemory &bank_;
    SourceRuntimePreparedCacheTagFile &file_;
    Word handle_, slot_, active_slot_;

    Word word(Word address) const { return physics_step_detail::r(bank_, address, 4); }

    void store(Word site, Word address, Word value, const SourcePhysicsContactRecordObserver &observe) {
        physics_step_detail::w(bank_, observe, site, address, 4, value);
    }

    void require_selected_file() const {
        const auto record = cache_registry + slot_ * cache_record_size;
        const auto active = cache_registry + active_slot_ * cache_record_size;
        if (word(active_cache) != active_slot_ || !word(active) || word(active)==UINT32_MAX ||
            word(record) != handle_ || word(record + 4u) != 0x68656164u ||
            word(record + 8u) != 8u || word(record + 12u) != file_.file_size())
            throw FormatError("Prepared cache worker file is absent from the selected registry record");
    }

    void require_current_request(Word request) const {
        constexpr Word first_payload = queue_records + 8u;
        if (request < first_payload || request >= first_payload + 150u * queue_record_size ||
            (request - first_payload) % queue_record_size != 0)
            throw FormatError("Prepared cache worker payload is outside its queue records");
        const auto node = request - 8u;
        const auto job = word(node + 4u);
        if (word(current_node) != node || word(node + 0x34u) != 0x1aaa80u || word(request) != handle_ ||
            job == 0xffffffffu || (job & 0xffu) != (node - queue_records) / queue_record_size)
            throw FormatError("Prepared cache worker file call lost its live queued request");
    }

    Word last_error_word(const SourcePhysicsContactRuntimeAbi &abi) const {
        if (!abi.fs_base || abi.fs_base > 0xfffffff8u)
            throw FormatError("Prepared cache worker has no thread error storage");
        const auto table = word(abi.fs_base + 4u);
        const auto tls = std::uint64_t(table) + std::uint64_t(word(0x48c920u)) * 4u;
        if (!table || tls > 0xfffffffcu)
            throw FormatError("Prepared cache worker thread error table escapes its owner");
        const auto value = word(Word(tls));
        if (!value || value > 0xfffffff4u)
            throw FormatError("Prepared cache worker thread error cell escapes its owner");
        bank_.validate_mutable_view(value + 8u, 4u);
        return value + 8u;
    }

    void seek_file(SourcePhysicsContactRuntimeAbi &abi, Word sp, Word request,
                   const SourcePhysicsContactRecordObserver &observe) {
        const auto position = word(request + 0xcu);
        const auto high_word = sp + 28u;
        if (word(sp) != 0x1aaabdu || word(sp + 8u) != position || word(sp + 12u) != high_word || word(sp + 16u) ||
            word(high_word) || word(sp + 32u) != 0x12363cu || word(sp + 36u) ||
            abi.gp[eax] != position || abi.gp[edx] != high_word || abi.gp[ecx] != handle_)
            throw FormatError("Prepared cache worker seek differs from the absolute source frame");
        bank_.validate_mutable_view(high_word, 4u);
        const auto error = position == 0xffffffffu ? last_error_word(abi) : 0u;
        file_.seek(std::int64_t(position)); // 1AAA80 supplies a zero high DWORD.
        store(0x2dc448u, high_word, 0, observe);
        if (error) store(0x2dbc7bu, error, 0, observe);
        abi.gp[eax] = position;
        abi.gp[esp] += 20u;
    }

    bool buffer_available(Word destination, Word bytes) const {
        if (!bytes) return true;
        try { return !bank_.is_read_only(destination, bytes); }
        catch (const std::out_of_range &) { return false; }
    }

    void read_file(SourcePhysicsContactRuntimeAbi &abi, Word sp, Word request, Word progress,
                   const SourcePhysicsContactRecordObserver &observe) {
        const auto buffer = std::uint64_t(word(request + 4u)) + progress;
        const auto count_out = sp + 40u;
        const auto chunk = abi.gp[edi];
        if (word(sp) != 0x1aaadbu || buffer > 0xffffffffu || word(sp + 8u) != buffer || word(sp + 12u) != chunk ||
            word(sp + 16u) != count_out || word(sp + 20u) || word(sp + 36u) != 0x12363cu || word(count_out) ||
            abi.gp[edx] != handle_ || abi.gp[ecx] != buffer || abi.gp[eax] != progress ||
            file_.position() != word(request + 0xcu))
            throw FormatError("Prepared cache worker read differs from the synchronous source frame");
        bank_.validate_mutable_view(count_out, 4u);
        const auto position = file_.position();
        const auto expected = position < file_.file_size() ? Word(std::min<std::uint64_t>(chunk, file_.file_size() - position)) : 0u;
        const auto available = buffer_available(Word(buffer), expected);
        const auto error = available ? 0u : last_error_word(abi);
        store(0x2dc143u, count_out, 0, observe);
        if (available) {
            const auto transferred = file_.read(bank_, Word(buffer), chunk);
            if (transferred != expected) throw FormatError("Prepared cache file transferred an unexpected count");
            if (transferred || !chunk) store(0x2dc1ebu, count_out, transferred, observe);
            else store(0x2dc1f6u, count_out, 0, observe);
        } else {
            store(0x2dbc7bu, error, no_access, observe);
        }
        abi.gp[eax] = available ? 1u : 0u;
        abi.gp[esp] += 24u;
    }
};

} // namespace halo2
