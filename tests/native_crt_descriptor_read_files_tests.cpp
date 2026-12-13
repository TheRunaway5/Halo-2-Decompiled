#include "physics/runtime/native_tu15_crt_descriptor_read.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_crt_file_open.hpp"
#include "halo2/source_network_session_startup_tu15.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using namespace halo2::native_tu15_crt_descriptor;
namespace host = halo2::native_crt_file_services;
using Word = std::uint32_t;
using host::r;
using host::w;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<SourcePhysicsContactImage Image>
void check_file(const std::filesystem::path& scratch) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr Word stack = 0x100800u, dest = 0x100a00u, records = 0x100c00u;
    constexpr Word xapi_read = Address::xapi(0x2dc131u);
    constexpr Word site = Address::xapi(0x2dc1c5u), resume = Address::xapi(0x2dc1cbu);
    constexpr Word read_cell = Address::data(0x41b6acu, 0x417c0cu);
    constexpr Word descriptor_table = Address::data(0x573740u, 0x56b820u);
    constexpr Word nt_read = 0x800000dbu;
    SourceRuntimeMemory memory;
    constexpr auto access = SourceRuntimeMemory::Access::ReadWrite;
    memory.mount(0x100000u, std::array<std::byte, 4096>{}, access, "read stack and records");
    memory.mount(read_cell, std::array<std::byte, 4>{}, access, "read import");
    memory.mount(descriptor_table, std::array<std::byte, 4>{}, access, "descriptor bank");
    const auto put = [&](Word address, Word value, unsigned width = 4u) {
        w(memory, {}, 0, address, width, value);
    };
    put(descriptor_table, records);
    put(read_cell, nt_read);
    put(records + 5, 0xau, 1);

    host::CrtFiles files;
    const auto file = files.open(scratch, '0', 3u, 3u, 1u, 0u);
    require(file.status == 0, "open scratch file");
    put(records, file.alias);
    const auto borrow = [&](Word alias) { return files.borrow(alias); };
    const auto retire = [&](Word alias) { return files.retire(alias); };
    const auto fd = *borrow(file.alias);
    std::vector<SourcePhysicsContactRecordStore> imported_stores;
    const SourcePhysicsContactRecordObserver observer = [&](const auto& store) {
        if (store.instruction == site) imported_stores.push_back(store);
    };
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = [&](auto& bank, const auto& call, auto& abi, const auto& observe) {
        require(call.target == nt_read && host::try_call(memory, bank, Image,
            call, abi, observe, borrow, retire), "read import declined");
    };
    const SourcePhysicsFactoryFloatingPoint fp{0x37fu, 0x1f80u};
    const physics_step_detail::FpScope scope{fp};
    WorldState state{memory, observer, services, Image};
    std::function<void(WorldState&, Word, Word)> route;
    route = [&](WorldState& current, Word target, Word instruction) {
        if (target == xapi_read) {
            read_file_handle<false, Image>(current, route);
            return;
        }
        auto abi = current.save();
        services.required_owner(memory, {instruction, target, false}, abi, observer);
        current.load(abi);
    };
    const auto from_descriptor = [&](Word mode, Word count) {
        put(records + 4, mode, 1);
        put(stack, 0x11111111u);
        put(stack + 4, 0u);
        put(stack + 8, dest);
        put(stack + 12, count);
        put(dest, 0x7f7f7f7fu);
        put(dest + 4, 0x7f7f7f7fu);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp[4] = stack;
        abi.eflags = 0x202u;
        abi.floating_point = fp;
        state.load(abi);
        imported_stores.clear();
        read_unlocked_descriptor<false, Image>(state, route);
        require(state.gp[4] == stack + 4, "descriptor return frame");
        return state.gp[0];
    };
    require(from_descriptor(1u, 0u) == 0 && imported_stores.empty(), "zero descriptor request");
    require(from_descriptor(1u, 8u) == 6 && r(memory, dest, 4) == 0x420a0d41u &&
        r(memory, dest + 4, 4) == 0x7f7f431au, "short binary read or tail bytes");
    require(imported_stores.size() == 4 && imported_stores[0].address == stack - 120u &&
        imported_stores[1].address == dest &&
        imported_stores[1].before.size() == 6 &&
        imported_stores[1].before[0] == std::byte{0x7f} &&
        imported_stores[1].written.back() == std::byte{0x43} &&
        imported_stores[2].address == stack - 64u && imported_stores[3].address == stack - 60u,
        "binary read publication order");
    require(from_descriptor(1u, 8u) == 0 && imported_stores.size() == 3 &&
        r(memory, dest, 4) == 0x7f7f7f7fu, "binary EOF");
    require(host::seek(fd, 0, SEEK_SET) == 0, "rewind scratch file");
    require(from_descriptor(0x81u, 8u) == 3 && r(memory, dest, 3) == 0x420a41u &&
        (r(memory, records + 4, 1) & 2u), "text CRLF or Ctrl-Z handling");
    require(host::seek(fd, 0, SEEK_SET) == 0, "rewind before invalid requests");

    if constexpr (Image == SourcePhysicsContactImage::TitleUpdate15) {
        const std::array<Word, 6> frame{0x11111111u, file.alias, dest, 8u, dest + 8, 0u};
        for (unsigned index = 0; index < frame.size(); ++index) put(stack + index * 4, frame[index]);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp[4] = stack;
        abi.eflags = 0x202u;
        require(source_network_session_startup_tu15_owns_entry(xapi_read), "network read ownership");
        source_run_network_session_startup_tu15(memory, xapi_read, abi, fp, services, observer);
        require(abi.gp[0] == 1 && abi.gp[4] == stack + 24 && r(memory, dest + 8, 4) == 6 &&
            r(memory, dest, 4) == 0x420a0d41u, "network public XAPI read");
        require(host::seek(fd, 0, SEEK_SET) == 0, "rewind after public read");
    }

    const auto import_read = [&](Word alias, Word destination, Word size, Word return_pc) {
        constexpr Word bp = stack + 0x100u;
        const std::array<Word, 9> frame{return_pc, alias, 0, 0, 0, bp - 8, destination, size, 0};
        for (unsigned index = 0; index < frame.size(); ++index) put(stack + index * 4, frame[index]);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp[4] = stack;
        abi.gp[5] = bp;
        const auto handled = host::try_call(memory, memory, Image,
            {site, nt_read, false}, abi, observer, borrow, retire);
        require(abi.gp[4] == stack + (handled ? 36u : 0u), "import return frame");
        return std::pair(handled, abi.gp[0]);
    };
    require(!import_read(0x1234u, dest, 1, resume).first, "foreign alias was accepted");
    try {
        import_read(file.alias, dest, 1, resume + 1);
        throw std::runtime_error("malformed frame was accepted");
    } catch (const std::invalid_argument&) {}
    try {
        import_read(file.alias, 0x110000u, 1, resume);
        throw std::runtime_error("unmapped destination was accepted");
    } catch (const std::out_of_range&) {}
    require(host::seek(fd, 0, SEEK_CUR) == 0, "invalid read advanced file position");
    require(import_read(file.alias, 0, 0, resume) == std::pair(true, 0u), "zero-length import");
    const auto write_only = files.open(scratch, '0', 2u, 3u, 1u, 0u);
    require(write_only.status == 0, "open write-only alias");
    require(import_read(write_only.alias, dest, 1, resume) == std::pair(true, 0x80070005u), "write-only import");
    require(files.retire(file.alias) && host::close(fd) == 0, "retire file alias");
    require(import_read(file.alias, dest, 1, resume) == std::pair(true, 0x80070006u), "retired alias import");
}
}

int main() try {
    const auto* owned = std::getenv("HALO2_TEST_SCRATCH");
    require(owned != nullptr, "Run through tools/run_test.py");
    const auto directory = std::filesystem::path(owned);
    std::ofstream file(directory / "savegame0.bin", std::ios::binary);
    file.write("A\r\nB\x1a" "C", 6);
    file.close();
    require(file.good(), "seed owned scratch file");
    check_file<SourcePhysicsContactImage::TitleUpdate15>(directory);
    check_file<SourcePhysicsContactImage::MapPack11>(directory);
    std::cout << "Both images passed native descriptor read through owned host file imports\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
