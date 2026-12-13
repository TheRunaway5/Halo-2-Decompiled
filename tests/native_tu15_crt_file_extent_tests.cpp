#include "platform/native_crt_file_extent.hpp"
#include "platform/native_crt_file_services.hpp"

#if defined(__linux__) || defined(__APPLE__)
#include "physics/runtime/native_tu15_crt_descriptor_resize.hpp"
#include "physics/runtime/native_tu15_crt_file_api.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#endif

#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
namespace {

using halo2::native_crt_file_extent::set_allocation_at_end;
using halo2::native_crt_file_extent::set_end;
using halo2::physics_step_detail::r;
using halo2::physics_step_detail::w;
using halo2::SourcePhysicsContactImage;
using halo2::SourcePhysicsContactRecordStore;
using halo2::SourcePhysicsContactRuntimeAbi;
using halo2::SourcePhysicsContactRuntimeCall;
using halo2::SourceRuntimeMemory;
using Word = std::uint32_t;

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

struct File {
    File() {
        const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
        require(scratch && *scratch, "Run this test with tools/run_test.py");
        path = std::string(scratch) + "/extent-XXXXXX";
        fd = ::mkstemp(path.data());
        require(fd >= 0, "Cannot create extent fixture");
    }

    File(const File &) = delete;
    File &operator=(const File &) = delete;

    ~File() {
        ::close(fd);
        ::unlink(path.c_str());
    }

    struct stat info() const {
        struct stat result{};
        require(::fstat(fd, &result) == 0, "Cannot read extent fixture metadata");
        return result;
    }

    int fd;
    std::string path;
};

void test_extent() {
    const File file;
    constexpr off_t offset = 32768;
    constexpr off_t larger = 131072;
    require(::write(file.fd, "abcdef", 6) == 6, "Cannot write fixture contents");
    require(::lseek(file.fd, offset, SEEK_SET) == offset, "Cannot set fixture offset");

    require(set_end(file.fd, 3) == 0, "Shrink failed");
    require(file.info().st_size == 3, "Shrink did not set logical EOF");
    require(set_allocation_at_end(file.fd, 3) == 0, "Allocation at shrunk EOF failed");
    require(::lseek(file.fd, 0, SEEK_CUR) == offset, "Shrink or allocation changed the offset");
    std::array<char, 6> contents{};
    require(::pread(file.fd, contents.data(), contents.size(), 0) == 3, "Read crossed shrunk EOF");
    require(std::memcmp(contents.data(), "abc", 3) == 0, "Shrink changed the retained bytes");

    require(set_end(file.fd, larger) == 0, "Set sparse logical EOF failed");
    const auto before = file.info();
    require(before.st_size == larger, "Growth did not set logical EOF");
    require(set_allocation_at_end(file.fd, larger - 1) == 87, "Mismatched extent was accepted");
    require(set_allocation_at_end(file.fd, larger) == 0, "Reservation at current EOF failed");
    const auto after = file.info();
    require(after.st_size == larger, "Reservation changed logical EOF");
    require(after.st_blocks * 512 >= larger, "Reservation did not allocate the requested space");
    require(after.st_blocks >= before.st_blocks, "Reservation removed allocated blocks");
    require(::lseek(file.fd, 0, SEEK_CUR) == offset, "Growth or allocation changed the offset");
    require(::pread(file.fd, contents.data(), contents.size(), 0) == 6, "Cannot read grown file");
    require(std::memcmp(contents.data(), "abc\0\0\0", 6) == 0, "Growth or allocation changed the bytes");
    char edge_byte = -1;
    require(::pread(file.fd, &edge_byte, 1, larger - 1) == 1 && edge_byte == 0,
            "Unexpected contents at the last allocated byte");

    const int read_only = ::open(file.path.c_str(), O_RDONLY);
    require(read_only >= 0, "Cannot borrow a read-only descriptor");
    const auto end_result = set_end(read_only, 0);
    const auto alloc_result = set_allocation_at_end(read_only, larger);
    ::close(read_only);
    require(end_result == 5 && alloc_result == 5, "Read-only extent change was accepted");
    require(file.info().st_size == larger, "Read-only rejection changed the file size");
    require(set_end(read_only, 0) == 6 && set_allocation_at_end(read_only, 0) == 6,
            "Closed descriptor was accepted");
    require(set_end(-1, 0) == 6 && set_allocation_at_end(-1, 0) == 6, "Invalid descriptor was accepted");
    require(set_end(file.fd, -1) == 87 && set_allocation_at_end(file.fd, -1) == 87,
            "Negative extent was accepted");

    require(set_end(file.fd, 0) == 0 && set_allocation_at_end(file.fd, 0) == 0, "Resize to zero failed");
    const auto empty = file.info();
    require(empty.st_size == 0 && empty.st_blocks == 0, "Resize to zero retained file data");
    require(::lseek(file.fd, 0, SEEK_CUR) == offset, "Resize to zero changed the offset");
    std::cout << "Host CRT extent checks passed with " << before.st_blocks << " blocks before and "
              << after.st_blocks << " blocks after allocation\n";
}

struct ResizeFrame {
    struct Import { Word site, target, resume, offset, file_class; };
    static constexpr Word alias = 0x3001u, bp = 0x61c0u, iosb = bp - 0x20u;
    static constexpr Word marker = 0xa5a55b5bu;

    ResizeFrame(SourcePhysicsContactImage image_, bool writable_status = true) : image(image_) {
        bank.mount(0x6100u, std::array<std::byte, 0xa0>{}, SourceRuntimeMemory::Access::ReadWrite,"resize call frame");
        bank.mount(iosb, std::array<std::byte, 8>{}, writable_status ? SourceRuntimeMemory::Access::ReadWrite
                                                                   : SourceRuntimeMemory::Access::ReadOnly,"resize I/O status");
        bank.mount(iosb + 8u, std::array<std::byte, 0x38>{}, SourceRuntimeMemory::Access::ReadWrite,"resize information");
        status_writable = writable_status;
    }

    void prepare(Import next, std::uint64_t value, Word handle = alias) {
        abi = {};
        stores.clear();
        abi.gp = {marker, 2u, 3u, 4u, bp - (next.file_class == 14u ? 0x38u : 0x3cu), bp, 7u, 8u};
        const auto legacy_shift = image == SourcePhysicsContactImage::MapPack11 ? 0x3ab0u : 0u;
        call = {next.site - legacy_shift, next.target, false};
        info = bp - next.offset;
        initial_sp = abi.gp[4];
        const std::array frame{next.resume - legacy_shift, handle, iosb, info, 8u, next.file_class};
        for (unsigned i = 0; i < frame.size(); ++i) put(initial_sp + i * 4u, frame[i]);
        if (status_writable) {
            put(iosb, marker);
            put(iosb + 4u, marker);
        }
        put(info, Word(value));
        put(info + 4u, Word(value >> 32u));
    }

    void put(Word address, Word value) { w(bank, {}, 0, address, 4u, value); }

    bool run(std::optional<int> fd) {
        return halo2::native_crt_file_services::try_call(bank,bank,image,call,abi,
            [&](const auto &store) { stores.push_back(store); },
            [&](Word handle) { return handle == alias ? fd : std::nullopt; },
            [&](Word) -> bool { throw std::runtime_error("Resize retired the borrowed handle"); });
    }

    void check(Word status, Word transferred, std::optional<std::uint64_t> query = std::nullopt) const {
        require(abi.gp == std::array{status, 2u, 3u, 4u, initial_sp + 24u, bp, 7u, 8u},
                "Resize import changed the wrong ABI fields");
        std::vector<std::pair<Word, Word>> writes;
        if (query) {
            writes.emplace_back(info, Word(*query));
            writes.emplace_back(info + 4u, Word(*query >> 32u));
        }
        writes.emplace_back(iosb, status);
        writes.emplace_back(iosb + 4u, transferred);
        require(stores.size() == writes.size(), "Resize import emitted the wrong number of stores");
        for (size_t i = 0; i < writes.size(); ++i) {
            const auto [address, value] = writes[i];
            const auto &store = stores[i];
            require(store.instruction == call.instruction && store.address == address &&
                    store.before.size() == 4 && store.written.size() == 4 && r(bank,address) == value,
                    "Resize import emitted the wrong ordered store");
            for (unsigned byte = 0; byte < 4; ++byte)
                require(store.before[byte] == std::byte(marker >> (byte * 8u)) &&
                        store.written[byte] == std::byte(value >> (byte * 8u)), "Resize store bytes differ");
        }
    }

    SourceRuntimeMemory bank;
    SourcePhysicsContactImage image;
    SourcePhysicsContactRuntimeAbi abi{};
    SourcePhysicsContactRuntimeCall call{};
    std::vector<SourcePhysicsContactRecordStore> stores;
    Word info{}, initial_sp{};
    bool status_writable{};
};

void test_resize_imports(SourcePhysicsContactImage image) {
    const File file;
    ResizeFrame frame(image);
    constexpr ResizeFrame::Import query{0x2dc309u,0x800000d3u,0x2dc30fu,8u,14u};
    constexpr ResizeFrame::Import eof{0x2dc33fu,0x800000e2u,0x2dc341u,0x10u,20u};
    constexpr ResizeFrame::Import allocation{0x2dc360u,0x800000e2u,0x2dc362u,0x18u,19u};
    constexpr std::uint64_t info_marker = std::uint64_t(ResizeFrame::marker) * 0x100000001ull;
    constexpr Word invalid_handle = 0x80070006u, invalid_parameter = 0x80070057u;
    constexpr off_t offset = 0x100000003ll;
    require(::write(file.fd, "abcdef", 6) == 6, "Cannot initialize resize import fixture");
    require(::lseek(file.fd, offset, SEEK_SET) == offset, "Cannot set the high-word position");

    frame.prepare(query, info_marker);
    require(frame.run(file.fd), "Resize query import was not claimed");
    frame.check(0, 8, offset);
    require(::lseek(file.fd, 3, SEEK_SET) == 3, "Cannot set the new EOF offset");
    frame.prepare(eof, 3);
    require(frame.run(file.fd), "Resize logical EOF import was not claimed");
    frame.check(0, 0);
    require(file.info().st_size == 3 && ::lseek(file.fd, 0, SEEK_CUR) == 3, "Logical EOF or position differs");
    frame.prepare(allocation, 3);
    require(frame.run(file.fd), "Resize allocation import was not claimed");
    frame.check(0, 0);
    frame.prepare(allocation, 2);
    require(frame.run(file.fd), "Out-of-scope allocation was not handled");
    frame.check(invalid_parameter, 0);
    require(file.info().st_size == 3, "A rejected allocation changed logical EOF");

    frame.prepare(query, info_marker);
    require(frame.run(-1), "Retired alias was not handled");
    frame.check(invalid_handle, 0);
    require(r(frame.bank, frame.info) == ResizeFrame::marker &&
            r(frame.bank, frame.info + 4u) == ResizeFrame::marker, "A failed query published position data");

    frame.prepare(eof, 0, ResizeFrame::alias + 1u);
    require(!frame.run(file.fd) && frame.abi.gp[4] == frame.initial_sp && frame.stores.empty(),
            "Resize consumed a foreign file handle");
    frame.prepare(eof, 0);
    ++frame.call.instruction;
    require(!frame.run(file.fd) && frame.stores.empty(), "Resize consumed a foreign kernel call site");

    const auto rejects = [&](ResizeFrame &target) {
        bool rejected = false;
        try { target.run(file.fd); } catch (const std::exception &) { rejected = true; }
        require(rejected && target.stores.empty() && target.abi.gp[4] == target.initial_sp && file.info().st_size == 3,
                "Resize mutated state before rejecting the caller frame");
    };
    frame.prepare(eof, 0);
    frame.call.tail = true;
    rejects(frame);
    frame.prepare(eof, 0);
    frame.put(frame.initial_sp, 0);
    rejects(frame);
    frame.prepare(eof, 0);
    frame.put(frame.initial_sp + 20u, 19u);
    rejects(frame);
    ResizeFrame readonly(image, false);
    readonly.prepare(eof, 0);
    rejects(readonly);
}

template<SourcePhysicsContactImage Image>
void test_set_end_of_file() {
    using namespace halo2;
    using namespace halo2::native_tu15_crt_descriptor;
    using physics_world_runtime_detail::WorldState;
    namespace host = native_crt_file_services;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    constexpr auto query_cell = Address::data(0x41b65cu, 0x417bbcu);
    constexpr auto set_cell = Address::data(0x41b664u, 0x417bc4u);
    constexpr auto status_cell = Address::data(0x41b610u, 0x417b70u);
    constexpr auto tls_index_cell = Address::data(0x48c920u, 0x487620u);
    constexpr Word stack = 0x8600u, fs = 0x8800u, tls = 0x8900u, thread = 0x8a00u;
    constexpr Word return_address = 0x70000000u, query = 0x800000d3u, set = 0x800000e2u, convert = 0x8000012du;
    constexpr Word alias = ResizeFrame::alias;
    constexpr Word marker = ResizeFrame::marker;

    const File file;
    require(::write(file.fd, "abcdef", 6) == 6, "Cannot initialize XAPI resize test file");
    SourceRuntimeMemory memory;
    constexpr auto access = SourceRuntimeMemory::Access::ReadWrite;
    memory.mount(0x8000u, std::array<std::byte, 4096>{}, access, "XAPI resize call and TLS frame");
    memory.mount(status_cell, std::array<std::byte, 0x60>{}, access, "XAPI resize imports");
    memory.mount(tls_index_cell, std::array<std::byte, 4>{}, access, "XAPI TLS index");
    const auto put = [&](Word cell, Word value) { w(memory, {}, 0, cell, 4u, value); };
    put(query_cell, query);
    put(set_cell, set);
    put(status_cell, convert);
    put(fs + 4u, tls);
    put(fs + 0x24u, 2u);
    put(tls, thread);

    std::vector<Word> imports;
    const SourcePhysicsContactRecordObserver observer{};
    const SourcePhysicsWorldRuntimeServices services{};
    const SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
    const physics_step_detail::FpScope fp_scope{fp};
    WorldState state{memory, observer, services, Image};
    int fd = file.fd;
    std::optional<int> allocation_descriptor;
    std::function<void(WorldState &, Word, Word)> route;
    route = [&](WorldState &caller, Word target, Word site) {
        if (target == pc(0x2dbc84u)) {
            set_thread_last_status<false, Image>(caller, route);
            return;
        }
        if (target == pc(0x2dbc56u)) {
            set_thread_last_error<false, Image>(caller);
            return;
        }
        imports.push_back(site);
        auto abi = caller.save();
        const auto borrow = [&](Word handle) -> std::optional<int> {
            if (handle != alias) return std::nullopt;
            return site == pc(0x2dc360u) ? allocation_descriptor.value_or(fd) : fd;
        };
        require(host::try_call(memory,memory,Image,{site,target,false},abi,observer,borrow,
                    [](Word) { return false; }), "XAPI resize import declined");
        caller.load(abi);
    };

    const auto call = [&](bool success) {
        put(stack, return_address);
        put(stack+4u, alias);
        put(thread+8u, marker);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp = {1u,2u,3u,4u,stack,5u,6u,7u};
        abi.eflags = 0x202u;
        abi.fs_base = fs;
        abi.floating_point = fp;
        imports.clear();
        state.load(abi);
        set_end_of_file<false, Image>(state, route);
        require(state.gp[0] == Word(success) && state.gp[4] == stack + 8u && state.gp[5] == 5u &&
                state.gp[6] == 6u, "XAPI resize returned the wrong BOOL or frame");
    };
    require(::lseek(file.fd, 3, SEEK_SET) == 3, "Cannot set XAPI resize cursor");
    call(true);
    require(imports == std::vector{pc(0x2dc309u), pc(0x2dc33fu), pc(0x2dc360u)},
            "XAPI resize changed the native query/EOF/allocation order");
    require(file.info().st_size == 3 && ::lseek(file.fd, 0, SEEK_CUR) == 3 && r(memory, thread+8u) == marker,
            "Successful XAPI resize changed the cursor or last error");

    const int read_only = ::open(file.path.c_str(), O_RDONLY);
    require(read_only >= 0, "Cannot open a read-only XAPI resize file");
    fd = read_only;
    call(false);
    require(imports == std::vector{pc(0x2dc309u), pc(0x2dc33fu), pc(0x2dbc88u)} &&
            file.info().st_size == 3 && r(memory, thread+8u) == 5u,
            "XAPI EOF failure did not preserve file state and publish access denied");

    // Force a host permission failure at only the allocation boundary.
    fd = file.fd;
    allocation_descriptor = read_only;
    require(::lseek(file.fd, 2, SEEK_SET) == 2, "Cannot set allocation-failure cursor");
    call(false);
    allocation_descriptor.reset();
    ::close(read_only);
    require(imports == std::vector{pc(0x2dc309u), pc(0x2dc33fu), pc(0x2dc360u), pc(0x2dbc88u)} &&
            file.info().st_size == 2 && ::lseek(file.fd, 0, SEEK_CUR) == 2 && r(memory, thread+8u) == 5u,
            "XAPI allocation failure did not preserve the preceding EOF change or publish access denied");

    fd = -1;
    call(false);
    require(imports == std::vector{pc(0x2dc309u), pc(0x2dbc88u)} && r(memory, thread+8u) == 6u,
            "XAPI position failure did not stop early and publish invalid handle");
}

} // namespace
#endif

int main() {
#if defined(__linux__) || defined(__APPLE__)
    try {
        test_extent();
        test_resize_imports(SourcePhysicsContactImage::TitleUpdate15);
        test_resize_imports(SourcePhysicsContactImage::MapPack11);
        test_set_end_of_file<SourcePhysicsContactImage::TitleUpdate15>();
        test_set_end_of_file<SourcePhysicsContactImage::MapPack11>();
        std::cout << "Both source images passed resize imports and native SetEndOfFile with host files\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
#else
    return 77;
#endif
}
