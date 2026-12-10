#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"
#include "campaign/native_campaign_cache_read_progress_tu15.hpp"
#include "campaign/native_campaign_cache_read_submission_tu15.hpp"
#include "campaign/native_campaign_cache_request_queue_tu15.hpp"
#include "campaign/native_campaign_prepared_cache_worker_io_tu15.hpp"
#include "halo2/native_synchronization.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_tu15_async_order.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
using namespace halo2;
using physics_world_runtime_detail::WorldState;

constexpr auto registry = 0x566ad8u, record_bytes = 0x804u, selected = 4u, active = 0x569af0u;
constexpr auto queue = 0x4ecc24u, first_node = 0x4ecc38u, free_head = 0x4ef1b8u, pending_head = 0x4ef1bcu;
constexpr auto handle = 0xf6800001u, slot = registry + selected * record_bytes;
constexpr auto stack = 0x100f000u, worker_stack = 0x100c000u, done = 0x1004300u, return_site = 0x3000000u;
constexpr auto tls = 0x1004000u, tls_table = 0x1004100u, tls_value = 0x1004200u, last_error = tls_value + 8u;
constexpr auto buffer = 0x4000000u, chunk_limit = 0x40000u;
constexpr auto unchanged = std::byte{0xa5};

void check(bool value, const char *why) {
    if (!value) throw std::runtime_error(why);
}

std::uint32_t word(const SourceRuntimeMemory &bank, std::uint32_t at, unsigned width = 4) {
    return physics_step_detail::r(bank, at, width);
}

void put(SourceRuntimeMemory &bank, std::uint32_t at, std::uint32_t value) {
    physics_step_detail::w(bank, {}, 0, at, 4, value);
}

SourcePhysicsContactRuntimeAbi frame(std::uint32_t sp) {
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp[4] = sp;
    abi.fs_base = tls;
    abi.eflags = 2u;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
    return abi;
}

struct Transfer {
    std::uint32_t offset, requested, destination = buffer;
    bool blocking = true, has_count = true, protected_buffer = false, wrong_selection = false;
};

// Real synchronization objects are held for both queue producers and worker
// passes. The fixture drives one pass per yield on a single executor.
class QueueFixture {
public:
    QueueFixture(SourceRuntimePreparedCacheTagFile &file, const SourceRuntimePreparedCacheTagFile::Header &header,
                 const Transfer &transfer)
        : file_(file), io_(bank_, file_, handle, selected), sync_({0xf6a00001u, 0xf6a10000ull}),
          sync_services_(sync_.services()), worker_(bank_, observer_, services_, SourcePhysicsContactImage::TitleUpdate15),
          worker_abi_(frame(worker_stack)) {
        bank_.mount(registry, std::vector<std::byte>(6u * record_bytes + 4u), SourceRuntimeMemory::Access::ReadWrite,
                    "selected native cache registry");
        put(bank_, slot, handle);
        bank_.write(slot + 4u, header);
        put(bank_, active, selected);
        bank_.mount(queue, std::vector<std::byte>(0x25a4u), SourceRuntimeMemory::Access::ReadWrite,
                    "owned native read queue");
        bank_.mount(0x1000000u, std::vector<std::byte>(0x10000u), SourceRuntimeMemory::Access::ReadWrite,
                    "native worker call and thread backing");
        bank_.mount(0x48c920u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite,
                    "native worker TLS index");
        bank_.mount(0x51db10u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite,
                    "native active queue request backing");
        bank_.mount(0x47b148u, std::array{std::byte{0}, std::byte{0}, std::byte{4}, std::byte{0}},
                    SourceRuntimeMemory::Access::ReadOnly, "authenticated read callback chunk limit");
        put(bank_, tls + 4u, tls_table);
        put(bank_, tls_table, tls_value);
        put(bank_, last_error, 0x1234u);
        put(bank_, done + 4u, 0xa5a5a5a5u);
        if (transfer.destination) {
            const auto available = std::min<std::uint64_t>(std::uint64_t(transfer.requested) + 1u,
                                                            0x100000000ull - transfer.destination);
            bank_.mount(transfer.destination, std::vector<std::byte>(available, unchanged),
                        transfer.protected_buffer ? SourceRuntimeMemory::Access::ReadOnly : SourceRuntimeMemory::Access::ReadWrite,
                        "owned read destination");
        }

        const auto free = sync_services_.create_mutex(false);
        const auto pending = sync_services_.create_mutex(false);
        const auto wake = sync_services_.create_semaphore(0, 150);
        check(!free.error && !pending.error && !wake.error, "Failed to establish native queue synchronization");
        put(bank_, 0x4ecc28u, free.handle);
        put(bank_, 0x4ecc2cu, pending.handle);
        put(bank_, 0x4ecc30u, wake.handle);
        for (std::uint32_t i = 0; i < 150u; ++i) {
            const auto node = first_node + i * 0x40u;
            put(bank_, node + 4u, 0xffffffffu);
            put(bank_, node + 0x3cu, i == 149u ? 0u : node + 0x40u);
        }
        put(bank_, free_head, first_node);
    }

    void run(const Transfer &transfer, std::span<const std::byte> serialized) {
        physics_step_detail::FpScope fp(*worker_abi_.floating_point);
        auto abi = frame(stack);
        WorldState caller{bank_, observer_, services_, SourcePhysicsContactImage::TitleUpdate15};
        auto dispatch = [this](auto &state, auto owner, auto site) { call(state, owner, site); };
        put(bank_, stack, return_site);
        abi.gp[2] = transfer.destination;
        bad_selection_ = transfer.wrong_selection;
        if (transfer.blocking) {
            put(bank_, stack + 4u, 0xffffffffu);
            put(bank_, stack + 8u, transfer.offset);
            abi.gp[6] = transfer.requested;
            caller.load(abi);
            try {
                native_campaign_cache_blocking_read_tu15::read_blocking(caller, dispatch);
            } catch (const FormatError &) {
                check(transfer.wrong_selection && seeks_ == 0 && reads_ == 0 && file_.position() == 0,
                      "Rejected owner reached a prepared file operation");
                check(word(bank_, stack + 8u, 1) == 0 && word(bank_, pending_head) == first_node,
                      "Rejected owner published completion or consumed the pending request");
                check(std::ranges::all_of(bank_.view(transfer.destination, transfer.requested),
                      [](auto byte) { return byte == unchanged; }), "Rejected owner mutated the read buffer");
                return;
            }
            check(!transfer.wrong_selection && caller.gp[4] == stack + 12u, "Blocking caller frame differs");
        } else {
            put(bank_, stack + 4u, handle);
            put(bank_, stack + 8u, transfer.requested);
            put(bank_, stack + 12u, transfer.offset);
            put(bank_, stack + 16u, 2u);
            put(bank_, stack + 20u, 6u);
            put(bank_, stack + 24u, transfer.has_count ? done + 4u : 0u);
            abi.gp[3] = done;
            caller.load(abi);
            native_campaign_cache_request_queue_tu15::ReadRequestQueue(caller, dispatch).submit();
            check(caller.gp[4] == stack + 28u && word(bank_, done, 1) == 0 && word(bank_, pending_head) == first_node,
                  "Queued async request was not published");
            for (unsigned i = 0; i < 17u && word(bank_, pending_head); ++i) pump();
        }

        const bool no_read = transfer.offset == 0xffffffffu;
        const auto expected = !transfer.protected_buffer && transfer.offset < serialized.size() ?
            std::uint32_t(std::min<std::size_t>(transfer.requested, serialized.size() - transfer.offset)) : 0u;
        const auto count_at = transfer.blocking ? stack - 4u : done + 4u;
        const auto done_at = transfer.blocking ? stack + 8u : done;
        if (transfer.blocking)
            check((caller.gp[0] & 0xffu) == std::uint32_t(expected == transfer.requested), "Blocking read result differs");
        check(word(bank_, done_at, 1) == 1u && word(bank_, count_at) ==
              (transfer.has_count && !no_read ? expected : 0xa5a5a5a5u), "Actual read outputs differ");
        check(word(bank_, first_node + 0x1cu) == expected && word(bank_, first_node + 4u) == 0xffffffffu &&
              word(bank_, pending_head) == 0 && word(bank_, free_head) == first_node,
              "Worker did not retire and recycle the actual request");
        check(seeks_ == reads_ + (no_read ? 1u : 0u) && seeks_ == passes_, "Native read/seek count differs from worker passes");
        check(file_.position() == std::uint64_t(transfer.offset) + expected, "Native file cursor differs after worker completion");
        check(word(bank_, last_error) == (no_read ? 0u : transfer.protected_buffer ? 998u : 0x1234u),
              "Worker error cell differs");
        if (transfer.destination) {
            const auto actual = bank_.view(transfer.destination, std::size_t(transfer.requested) + 1u);
            if (expected)
                check(std::ranges::equal(actual.first(expected), serialized.subspan(transfer.offset, expected)),
                      "Native worker transferred the wrong prepared bytes");
            check(std::ranges::all_of(actual.subspan(expected), [](auto byte) { return byte == unchanged; }),
                  "Native worker wrote past its actual transfer");
        }
    }

    unsigned reads() const { return reads_; }
    unsigned passes() const { return passes_; }

private:
    SourceRuntimeMemory bank_;
    SourceRuntimePreparedCacheTagFile &file_;
    NativeCampaignPreparedCacheWorkerIoTu15 io_;
    NativeSynchronization sync_;
    const NativeSynchronizationServices sync_services_;
    const SourcePhysicsContactRecordObserver observer_;
    const SourcePhysicsContactRuntimeServices services_;
    WorldState worker_;
    SourcePhysicsContactRuntimeAbi worker_abi_;
    unsigned seeks_{}, reads_{}, passes_{};
    bool bad_selection_{};

    void pump() {
        worker_.load(worker_abi_);
        auto dispatch = [this](auto &state, auto owner, auto site) { call(state, owner, site); };
        const auto next = native_campaign_cache_read_progress_tu15::ReadWorkerPass(worker_, dispatch).run(passes_++ == 0u);
        check(next == (word(bank_, pending_head) ? 0x123699u : 0x12367cu), "Native worker join differs");
        worker_abi_ = worker_.save();
    }

    void call(WorldState &state, std::uint32_t owner, std::uint32_t site) {
        auto dispatch = [this](auto &child, auto next_owner, auto next_site) { call(child, next_owner, next_site); };
        if (owner == 0x1a3b70u && site == 0x125888u)
            return native_campaign_cache_read_submission_tu15::submit_read(state, dispatch);
        if (owner == 0x1aab20u && site == 0x1a3bf1u)
            return native_campaign_cache_request_queue_tu15::ReadRequestQueue(state, dispatch).submit();
        if (owner == 0x1232c0u && site == 0x123392u) {
            check(native_async_order_detail::insert(state, owner, [](auto &child) {
                check(native_async_order_detail::compare(child, 0x1ab330u), "Native queue comparison was declined");
            }), "Native queue insertion was declined");
            return;
        }
        if (owner == 0x2dc378u || owner == 0x2dc131u) {
            auto abi = state.save();
            if (bad_selection_) put(bank_, active, selected - 1u);
            check(io_.try_run(bank_, {site, owner, false}, abi, observer_), "Native prepared file adapter was declined");
            seeks_ += owner == 0x2dc378u;
            reads_ += owner == 0x2dc131u;
            state.load(abi);
            return;
        }
        const auto sp = state.gp[4];
        const auto service_handle = word(bank_, sp + 4u);
        switch (owner) {
        case 0x2e0478u: {
            const auto timeout = word(bank_, sp + 8u);
            check(timeout == 0xffffffffu, "Worker wait operand differed");
            const auto waited = sync_services_.wait(service_handle, timeout);
            check(waited.state == NativeSynchronizationWaitState::Acquired && !waited.error, "Native worker wait failed");
            state.gp[0] = 0;
            state.gp[4] += 12u;
            return;
        }
        case 0x2e0342u:
            check(!sync_services_.release_mutex(service_handle), "Native queue mutex release failed");
            state.gp[0] = 1u;
            state.gp[4] += 8u;
            return;
        case 0x2e02c4u: {
            const auto released = sync_services_.release_semaphore(service_handle, std::bit_cast<std::int32_t>(word(bank_, sp + 8u)));
            check(!released.error && released.previous_count.has_value(), "Native worker signal failed");
            put(bank_, word(bank_, sp + 12u), std::uint32_t(*released.previous_count));
            state.gp[0] = 1u;
            state.gp[4] += 16u;
            return;
        }
        case 0x2dbf74u:
            check(site == 0x1258a0u && word(bank_, sp) == 0x1258a5u, "Native blocking wait frame differs");
            std::this_thread::yield();
            pump();
            state.gp[0] = 1u;
            state.gp[4] += 4u;
            return;
        default:
            throw std::runtime_error("Unexpected native queue or file provider");
        }
    }
};

SourceRuntimeCacheTagImage stock_image(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto file_size = file.tellg();
    SourceRuntimePreparedCacheTagFile::Header header{};
    file.seekg(0);
    file.read(reinterpret_cast<char *>(header.data()), header.size());
    const Bytes fields(header);
    check(file.good() && fields.u32(0) == 0x68656164u && fields.u32(4) == 8u && fields.u32(8) == file_size &&
          fields.u32(0x7fc) == 0x666f6f74u, "Stock cache header differs");
    const auto offset = fields.u32(0x10), index_bytes = fields.u32(0x14), metadata_bytes = fields.u32(0x18);
    const auto reservation = fields.u32(0x1c);
    check(std::uint64_t(offset) + index_bytes + metadata_bytes <= fields.u32(8) &&
          std::uint64_t(index_bytes) + metadata_bytes <= reservation, "Stock cache sections escape the owning file");
    SourceRuntimeCacheTagImage image;
    image.index = 0x90000000u;
    image.reservation_bytes = reservation;
    image.regions = {{image.index, std::vector<std::byte>(index_bytes)},
                     {image.index + reservation - metadata_bytes, std::vector<std::byte>(metadata_bytes)}};
    file.seekg(offset);
    for (auto &region : image.regions) {
        file.read(reinterpret_cast<char *>(region.bytes.data()), region.bytes.size());
        check(file.good(), "Cannot read original Xbox tag section");
    }
    return image;
}

SourceRuntimeCacheTagImage prepared_image() {
    SourceRuntimeCacheTagImage image;
    image.index = 0x90000000u;
    image.reservation_bytes = 0x44000u;
    image.regions = {{image.index, std::vector<std::byte>(509)},
                     {image.index + 0x2200u, std::vector<std::byte>(0x41003)}};
    for (auto &region : image.regions)
        for (std::size_t i = 0; i < region.bytes.size(); ++i)
            region.bytes[i] = std::byte(i * 19u + region.bytes.size());
    return image;
}

std::pair<unsigned, unsigned> verify(const SourceRuntimeCacheTagImage &image, bool stock) {
    const SourceRuntimePreparedCacheTagStream stream(image);
    const auto header = stream.registry_header("d:\\maps\\00a_introduction.map", "00a_introduction",
                                               "scenarios\\solo\\00a_introduction\\00a_introduction", 0);
    std::vector<std::byte> serialized(header.begin(), header.end());
    for (const auto &section : image.regions) serialized.insert(serialized.end(), section.bytes.begin(), section.bytes.end());
    serialized.resize(stream.file_size());
    const auto end = stream.file_size();
    const auto metadata = stream.sections()[1];
    const std::vector<Transfer> cases{
        {0u, 0x804u}, {stream.sections()[1].offset - 2u, 8u}, {metadata.offset, metadata.transfer_bytes},
        {end - 0x200u, 0x400u}, {end, 0x200u}, {end + 4u, 0x40u}, {0x800u, 0u, 0u},
        {0x800u, 0x400u, buffer, false, false}, {0xffffffffu, 0x200u, buffer, false},
        {0x800u, 0x200u, buffer, true, true, true}, {0x800u, 0x200u, buffer, true, true, false, true},
    };
    unsigned reads = 0, passes = 0;
    for (const auto &test : cases) {
        SourceRuntimePreparedCacheTagFile file(stream, header);
        QueueFixture fixture(file, header, test);
        fixture.run(test, serialized);
        reads += fixture.reads();
        passes += fixture.passes();
    }
    std::cout << (stock ? "stock-backed" : "unaligned prepared") << ": " << cases.size() << " jobs, " << reads
              << " read frames, " << passes << " worker passes\n";
    return {reads, passes};
}

} // namespace

int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    const auto stock = verify(stock_image(argv[1]), true);
    const auto prepared = verify(prepared_image(), false);
    std::cout << stock.first + prepared.first << " native read frames, " << stock.second + prepared.second
              << " worker passes\n";
} catch (const std::exception &failure) {
    std::cerr << failure.what() << '\n';
    return 1;
}
