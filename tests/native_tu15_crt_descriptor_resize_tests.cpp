#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_resize.hpp"

#include <iostream>

namespace {
using namespace frame_misc_harness;
using namespace halo2::native_tu15_crt_descriptor;

#ifdef HALO2_CRT_RESIZE_LEGACY
constexpr auto image = SourcePhysicsContactImage::MapPack11;
#else
constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
#endif
#ifdef HALO2_CRT_RESIZE_LITERAL
constexpr bool literal = true;
#else
constexpr bool literal = false;
#endif
using Address = native_crt_image::Addresses<image>;
constexpr auto crt = Address::crt;
constexpr auto xapi = Address::xapi;
constexpr std::uint32_t caller = 0x63000000u;
constexpr std::uint32_t stack = 0x6120b000u;
constexpr std::uint32_t errors = 0x61211000u;
constexpr std::uint32_t descriptors = Address::data(0x573740u, 0x56b820u);
constexpr std::uint32_t records = 0x61212000u;
constexpr std::uint32_t file_handle = 0x1234567u;
constexpr std::uint32_t query_import = 0x800000d3u;
constexpr std::uint32_t set_import = 0x800000e2u;
constexpr std::uint32_t negative_status = 0x80070005u;
constexpr std::uint64_t position = 0x1234567889abcdefull;

void check(bool success, const char *detail) {
    if (!success) throw std::runtime_error(detail);
}

void emit(const auto &value) {
    std::cout.write(reinterpret_cast<const char *>(&value), sizeof value);
}

void emit_abi(const SourcePhysicsWorldRuntimeAbi &abi) {
    emit(abi.gp);
    emit(abi.eflags);
    emit(abi.xmm);
    emit(abi.floating_point->x87_control_word);
    emit(abi.x87_status);
    emit(abi.floating_point->mxcsr);
}

struct Fixture {
    unsigned number;
    unsigned scenario;
    bool direct;
    frame_misc_harness::Memory memory;
    SourcePhysicsContactRecordObserver observer;
    SourcePhysicsWorldRuntimeServices services;
    WorldState state{memory, observer, services, image};
    frame_misc_harness::Memory before;
    SourcePhysicsWorldRuntimeAbi before_abi;
    std::vector<std::uint32_t> sites;
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::uint32_t entry{};
    unsigned seek_count{}, mode_count{}, write_count{}, file_count{};
    std::uint32_t fd{}, original_position{}, end{}, requested{}, write_remaining{}, saved_mode{}, old_dos_error{};

    Fixture(unsigned id, std::mt19937 &rng) : number(id), scenario(id % 12), direct(id >= 72) {
        for (std::uint32_t page = stack - 0x3000; page <= stack; page += 0x1000)
            memory.page(page, true).fill(std::byte{0x5a});
        memory.page(errors, true).fill(std::byte{0x53});
        const auto query = Address::data(0x41b65cu, 0x417bbcu);
        const auto set = Address::data(0x41b664u, 0x417bc4u);
        memory.page(query, true);
        memory.put(query, query_import);
        memory.put(set, set_import);
        fd = id % 32u;
        original_position = 17 + id;
        end = 5000 + id;
        requested = scenario == 2 || scenario == 11 ? end : scenario == 3 ? end + 1
                   : scenario == 4 ? end + 4096 : scenario < 8 ? end + 8195 : end - 499;
        write_remaining = requested > end ? requested - end : 0;
        saved_mode = id & 1 ? 0x4000u : 0x8000u;
        memory.put(descriptors, records);
        memory.page(records, true);
        memory.put(mode_flags(), saved_mode==0x4000u?0x81u:1u, 1);
        old_dos_error = scenario == 6 ? 5u : 112u;
        memory.put(errors+4u, old_dos_error);
        SourcePhysicsWorldRuntimeAbi abi{};
        for (auto &value : abi.gp) value = rng();
        for (auto &reg : abi.xmm)
            for (auto &lane : reg) lane = rng();
        abi.gp[esp] = stack + (id & 15u)*4u;
        abi.eflags = 0x202u | (rng() & 0x8d5u);
        abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
        abi.fs_base = errors;
        memory.put(abi.gp[esp], caller);
        memory.put(abi.gp[esp]+4u, direct ? file_handle : fd);
        memory.put(abi.gp[esp]+8u, requested);
        state.load(abi);
        observer = [&](const SourcePhysicsContactRecordStore &event){ stores.push_back(event); };
        services.instruction = [&](std::uint32_t site){ sites.push_back(site); };
    }

    std::uint32_t argument(unsigned index) {
        return memory.get(state.gp[esp]+4u+index*4u);
    }

    std::uint32_t mode_flags() const {
        return records+fd*40u+4u;
    }

    void begin(std::uint32_t address) {
        entry = address;
        before = memory.clone();
        before_abi = state.save();
        sites.clear();
        stores.clear();
    }

    void stop(std::uint32_t address) {
        emit(number);emit(entry);emit(address);
        emit_abi(before_abi);
        emit_abi(state.save());
        emit(std::uint32_t(sites.size()));
        for (auto site : sites) emit(site);
        emit(std::uint32_t(stores.size()));
        for (const auto &store : stores) {
            emit(store.instruction);emit(store.address);
            emit(std::uint32_t(store.written.size()));
            for (auto b : store.before) emit(b);
            for (auto b : store.written) emit(b);
        }
        emit(std::uint32_t(before.pages.size()));
        for (const auto &[page, data] : before.pages) {
            emit(page << 12);emit(*data);emit(*memory.pages.at(page));
        }
    }

    // Child replies are fixture inputs. The compared ranges end on entry to
    // each child and begin again at its actual call return PC.
    void external(std::uint32_t target, std::uint32_t site) {
        stop(target);
        auto &g = state.gp;
        unsigned cleanup = 0;
        if (target == crt(0x33188eu)) {
            check(argument(0)==fd,"Wrong CRT seek descriptor");
            ++seek_count;
            if (seek_count == 1) {
                check(argument(1)==0 && argument(2)==1,"Wrong current-position frame");
                g[eax] = scenario == 0 ? 0xffffffffu : original_position;
            } else if (seek_count == 2) {
                check(argument(1)==0 && argument(2)==2,"Wrong EOF seek frame");
                g[eax] = scenario == 1 ? 0xffffffffu : end;
            } else if (site == crt(0x333699u)) {
                check(argument(1)==requested && argument(2)==0,"Wrong truncation seek frame");
                g[eax] = requested;
            } else {
                check(argument(1)==original_position && argument(2)==0,"Wrong saved position");
                g[eax] = scenario == 11 ? 0xffffffffu : original_position;
            }
        } else if (target == crt(0x330936u)) {
            check(argument(0)==fd,"Wrong write descriptor");
            check(memory.get(mode_flags(),1)==1u,"Extension did not enter binary mode");
            const auto address = argument(1), size = argument(2);
            check(size==std::min(4096u,write_remaining),"Wrong extension chunk");
            std::vector<std::byte> zeroes(size);
            memory.read(address,zeroes);
            check(std::ranges::all_of(zeroes,[](auto byte){return byte==std::byte{};}),"Extension source is not zeroed");
            const auto partial = scenario==5 && write_count==0;
            ++write_count;
            if (scenario==6 || scenario==7) g[eax] = 0xffffffffu;
            else {
                g[eax] = partial ? 13u : size;
                write_remaining -= g[eax];
            }
        } else if (target == crt(0x3306b7u)) {
            check(argument(0)==fd,"Wrong descriptor handle");
            g[eax] = file_handle;
        } else if (target == crt(0x32f1e5u)) {
            g[eax] = errors;
        } else if (target == crt(0x32f1eeu)) {
            g[eax] = errors+4u;
        } else if (target == xapi(0x2dbc2eu)) {
            g[eax] = 5u;
        } else if (target == xapi(0x2dbc84u)) {
            check(argument(0)==negative_status,"Wrong native status to Win32 error");
            g[eax] = 5u;
            cleanup = 4;
        } else if (target == query_import || target == set_import) {
            const auto info_class = argument(4), info = argument(2);
            const auto bp = g[ebp];
            check(argument(0)==file_handle && argument(1)==bp-0x20u &&
                  argument(3)==8u,"Wrong file information frame");
            ++file_count;
            if (target==query_import) {
                check(site==xapi(0x2dc309u) && info_class==14u && info==bp-8u,"Wrong query arguments");
                const auto offset = direct ? position : requested;
                const bool fail = direct ? scenario%4==1u : scenario==9u;
                g[eax] = fail ? negative_status : 0;
                if (!fail) {
                    memory.put(info,std::uint32_t(offset));
                    memory.put(info+4u,std::uint32_t(offset>>32u));
                }
            } else {
                const bool eof = site==xapi(0x2dc33fu);
                const auto offset = direct ? position : requested;
                check(info_class==(eof?20u:19u) && info==bp-(eof?0x10u:0x18u) &&
                    memory.get(info)==std::uint32_t(offset) &&
                    memory.get(info+4u)==std::uint32_t(offset>>32u),"Wrong new extent arguments");
                g[eax] = ((direct ? scenario%4 : (scenario==10?3u:0u)) == (eof?2u:3u))
                      ? negative_status : 0;
            }
            cleanup=20;
        } else {
            throw std::runtime_error("Unknown original child boundary");
        }
        const auto resume = state.pop();
        g[esp] += cleanup;
        begin(resume);
    }

    void run_probe(bool observed) {
        constexpr std::array sizes{0u, 1u, 7u, 4095u, 4096u, 4097u, 0x1008u, 8192u};
        state.gp[eax] = sizes[number % sizes.size()];
        memory.put(state.gp[esp], crt(0x3335dau));
        begin(crt(0x32a660u));
        if (!observed) services.instruction = {};
        descriptor_resize_detail::probe_resize_stack<literal, image>(state);
        stop(crt(0x3335dau));
    }

    void run() {
        const auto start = direct ? xapi(0x2dc2f4u) : crt(0x3335cdu);
        begin(start);
        const auto route = [&](WorldState &, std::uint32_t target, std::uint32_t site) {
            if (!direct && target==crt(0x333da7u)) {
                check(argument(0)==fd,"Wrong mode descriptor");
                check(argument(1)==(mode_count==0?0x8000u:saved_mode),"Wrong saved mode");
                ++mode_count;
                // The native mode body is compared as part of the resize
                // segment, through its genuine return to this same parent.
                set_descriptor_mode<literal,image>(state,[&](WorldState &, auto child, auto child_site) {
                    external(child,child_site);
                });
            } else if (!direct && target==xapi(0x2dc2f4u)) {
                stop(target);
                begin(target);
                set_end_of_file<literal,image>(state,[&](WorldState &, auto child, auto child_site) {
                    external(child,child_site);
                });
                stop(crt(0x3336afu));
                begin(crt(0x3336afu));
            } else {
                external(target,site);
            }
        };
        if (direct) set_end_of_file<literal,image>(state,route);
        else resize_descriptor<literal,image>(state,route);
        stop(caller);
        if (direct) {
            check(state.gp[eax]==(scenario%4==0),"Wrong file handle resize return");
            check(file_count==(scenario%4==1?1u:scenario%4==2?2u:3u),"Wrong file information call count");
        } else {
            const bool failed = scenario<2 || scenario==6 || scenario==7 || scenario==9 || scenario==10;
            check(state.gp[eax]==(failed?0xffffffffu:0u),"Wrong descriptor resize return");
            check(mode_count==(scenario>=3 && scenario<=7 ? 2u : 0u),"Wrong text/binary mode restoration");
            check(memory.get(mode_flags(),1)==(saved_mode==0x4000u?0x81u:1u),"Descriptor kept changed mode");
            if (scenario==6 || scenario==9 || scenario==10)
                check(memory.get(errors)==13u,"Wrong CRT resize errno");
            if (scenario==7) check(memory.get(errors)==0x53535353u,"Unexpected CRT resize errno change");
        }
    }
};
} // namespace

int main() try {
    std::mt19937 rng(0x3335cdu);
    for (unsigned id=0; id<96; ++id) Fixture{id,rng}.run();
    for (unsigned id=96; id<128; ++id) Fixture{id,rng}.run_probe(id >= 112);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
