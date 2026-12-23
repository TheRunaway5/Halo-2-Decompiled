#include "physics/runtime/native_tu15_frame_search_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <algorithm>
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_search;
using Snapshot = native_object_tick_detail::Registers<State>;
namespace reference {
using namespace physics_world_runtime_detail;
#include "search_reference.inc"
}

enum class Test {
    regular, backing, overflow, count_alias, records_alias, saved_alias, write_overlap,
    saved_range, wraps, width, guard, observe, trace, receipt, small_stack, replaced,
    watch, other_image, record_observer, foreign, service, definition_alias, unaligned
};
constexpr Word top = 0x600ee000u, pool = 0x12000000u;
struct Result {
    Snapshot regs;
    SourceRuntimeMemory::Checkpoint storage;
    std::uint64_t writes;
    Word cursor;
};

Result run(Word seed, bool direct, Test test = Test::regular) {
    std::mt19937 random(seed);
    SourceRuntimeMemory bank;
    auto mount = [&](Word at, Word size) {
        bank.mount(at, std::vector<std::byte>(size, std::byte{0xa5}), SourceRuntimeMemory::Access::ReadWrite, "search");
    };
    auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    mount(top - 64, 192);
    mount(pool, 4096);
    const Word table = test == Test::count_alias ? top - 28 : pool + seed % 4;
    const Word records = test == Test::backing ? pool + 0x1000 : test == Test::wraps ? 0xfffffffe :
        test == Test::records_alias ? top - 20 : test == Test::saved_alias ? top + 16 : pool + 80 + seed % 4;
    const Word stride = test == Test::width ? 3 : std::array{8u, 20u, 52u}[seed % 3];
    const Word count = test == Test::regular ? (seed % 71 == 0 ? 0xffffffffu : seed % 64) :
        test == Test::overflow ? 0x80000000u : 4;
    put(table, count);
    put(table + 4, records);
    Word key = random();
    if (test == Test::regular && count && count <= 64) {
        std::vector<std::int32_t> keys(count);
        for (auto &v : keys) v = seed % 5 ? std::bit_cast<std::int32_t>(Word(random())) : int(random() % 5) - 2;
        std::sort(keys.begin(), keys.end());
        for (Word n = 0; n < count; ++n) put(records + stride * n, Word(keys[n]));
        if (seed % 2) key = Word(keys[(seed / 2) % count]);
    }
    Saved save{test == Test::write_overlap ? top - 4 : test == Test::saved_range ? top + 120 : top + 16,
               test == Test::regular ? std::array{0u, 1u, 3u}[(seed / 3) % 3] : 3,
               {Word(random()), Word(random()), Word(random())}};
    if (test == Test::regular && seed % 5 == 2) {
        save.width = 2;
        save.count = 2;
    }
    const bool names = (test == Test::regular && seed % 4 == 2) || test == Test::definition_alias;
    const Word link = test == Test::definition_alias ? top - 8 : pool + 20;
    if (names) put(link, table - 0x54);
    const Query query{names ? link : table, key, stride, 0x1d48a5, names ? 0x54u : 0u};
    Word cursor{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](Word pc){cursor=pc;};
    const std::array sites{test == Test::service ? 0x1e583au : 0x38846eu,0x21f590u,0x33b595u};
    bool trace=test==Test::trace;
    services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
        &services.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    if (test==Test::record_observer) observer=[](const auto&){throw std::runtime_error("unexpected observation");};
    State state(bank,observer,services,test==Test::other_image ? SourcePhysicsContactImage::MapPack11 :
                SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto& value:abi.gp) value=random();
    abi.eflags=(random()&0x8d5u)|2u;
    abi.gp[4]=top+(test==Test::unaligned);
    state.load(abi);
    for (auto& value:state.xmm) value=_mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test==Test::replaced) services.instruction=[&](Word pc){cursor=pc;};
    auto fail=[](Word,std::size_t){throw std::runtime_error("unexpected mutable access");};
    if (test==Test::observe) source_runtime_register_write_observer(bank,&fail,fail);
    if (test==Test::guard) source_runtime_register_write_guard(bank,&fail,fail);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> observed;
    if (test==Test::watch) observed.emplace(bank);
    const Owner owner{bank,serial,&test,cursor,top-(test==Test::small_stack?2u:64u),top+128u,
        [](const void* test,Word at,std::size_t) noexcept {
            return *static_cast<const Test*>(test)!=Test::receipt || at==top-4;
        }};
    if (direct) {
        const auto before = Snapshot::capture(state);
        const auto snapshot = bank.checkpoint();
        bool accepted = false;
        {
            Scope scope(owner);
            const auto call = [&] { accepted = invoke(state, state.gp, state.flags, state.gp, query, save); };
            if (test == Test::foreign) std::thread(call).join();
            else call();
        }
        if (Provider::current || accepted != (test == Test::regular))
            throw std::runtime_error("Wrong lookup admission " + std::to_string(int(test)));
        if (!accepted && (serial.load() || cursor || !before.same(Snapshot::capture(state)) ||
                          snapshot != bank.checkpoint()))
            throw std::runtime_error("Rejected lookup changed state");
    } else {
        state.push(0x1d4887, query.stride);
        state.push(0x1d4889, query.key);
        if (names) state.gp[2] = physics_step_detail::r(bank, link, 4) + 0x54;
        state.push(0x1d4893, names ? state.gp[2] : query.table);
        for (Word n = 0; n < save.count; ++n)
            bank.write(save.address + save.width*n, std::as_bytes(std::span(&save.words[n], 1)).first(save.width));
        state.push(query.resume - 5, query.resume);
        reference::run_1e5810(state);
    }
    if (test==Test::guard) source_runtime_unregister_write_guard(bank,&fail);
    if (test==Test::observe) source_runtime_unregister_write_observer(bank,&fail);
    return {Snapshot::capture(state),bank.checkpoint(),serial.load(),cursor};
}
}

int main() {
    unsigned refusals=0;
    for (Word seed=0;seed<16384;++seed) {
        const auto reference=run(seed,false);
        const auto native=run(seed,true);
        if (!reference.regs.same(native.regs) || reference.writes!=native.writes ||
            reference.storage!=native.storage || reference.cursor!=native.cursor) {
            std::cerr<<"lookup mismatch at "<<seed<<'\n';
            return 1;
        }
    }
    for (unsigned test=1;test<=unsigned(Test::unaligned);++test)
        for (Word seed=0;seed<20;++seed) {
            run(seed,true,Test(test));
            ++refusals;
        }
    std::cout<<"16384 direct lookup calls, "<<refusals<<" unchanged refusals\n";
}
