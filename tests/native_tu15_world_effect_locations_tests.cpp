// Built with validate_native_world_effect_locations_tu15.py. The comparison
// starts at the mode-0 17BA50 entry with the caller's actual scratch range.
#include "rendering/effects/native_tu15_world_effect_locations.hpp"
#include "native_tu15_motion_transfer_common.hpp"
namespace {
using namespace motion_transfer_test;
namespace world = native_world_effect_locations;
using Result = world::Result;

struct Fixture {
    SourceRuntimeMemory bank;
    Word effect, location, graph, handle;
    std::uint16_t node;
    Transform frame;
    explicit Fixture(const Json &row) : effect(row.at("effect")), location(row.at("location")),
            graph(row.at("graph")), handle(row.at("handle")), node(row.at("node")) {
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            if (base < world::scratch_base || base >= world::scratch_base + world::scratch_bytes)
                bank.mount(base,decode(region.at("before")),Access::ReadWrite,"read-only effect input");
        }
    }
    void put(Word address, Word value, unsigned bytes = 4) {
        bank.write(address,std::as_bytes(std::span(&value,1)).first(bytes));
    }
    Result check() {
        const auto snapshot = bank.checkpoint();
        const auto start = _mm_getcsr();
        unsigned short control, after;
        asm volatile("fnstcw %0" : "=m"(control));
        const auto result = world::resolve(bank,effect,location,node,frame);
        asm volatile("fnstcw %0" : "=m"(after));
        require(control == after && _mm_getcsr() == start,"effect modified caller FP state");
        require(snapshot == bank.checkpoint(),"effect modified source state");
        return result;
    }
};
}

int main(int argc, char **argv) try {
    require(argc == 2,"expected physical cases");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    unsigned copied{}, composed{}, withheld{};
    for (const auto &row : rows) {
        Fixture f(row);
        const unsigned id = row.at("id");
        physics_step_detail::FpScope different({std::uint16_t(0x37fu | ((id%4u)<<10)),
                                                 0x1f80u | (((id/4u)%4u)<<13) | (id & 63u)});
        const auto actual = f.check();
        const auto expected = decode(row.at("expected"));
        if (actual != (row.at("copy").get<bool>() ? Result::copied : Result::composed) ||
            !std::ranges::equal(std::as_bytes(std::span(&f.frame,1)),expected)) {
            std::cerr << "location case " << id << " result " << int(actual) << '\n';
            throw std::runtime_error("17BA50 WORLD transform differs from original");
        }
        if (actual == Result::copied) { ++copied; continue; }
        ++composed;
        if (id >= 24) continue;
        f.put(f.effect+0x20u,0xfff1u,2);
        f.put(0x4c6709u,1u,1);
        f.put(0x4c670cu,3u);
        f.put(0x474c24u,0u,2);
        f.put(0x4ecc18u,0x61001000u);
        f.put(0x610010acu,1u);
        f.put(0x610010b0u,0x61001200u);
        f.put(0x61001206u,0xfff1u,2);
        require(f.check()==Result::adjusted,"3EBC0 adjustment lost");
        f.put(0x610010b0u,world::scratch_base);
        require(f.check()==Result::unavailable,"scratch alias admitted for gate row");
        f.put(f.effect+0x20u,0xffffu,2);
        f.put(0x4ecbd0u,world::scratch_base+0x5000u);
        require(f.check()==Result::unavailable,"scratch alias admitted for object");
        f.put(0x4ecbd0u,0x7eff0000u);
        require(f.check()==Result::unavailable,"missing object table admitted");
        f.node=0x8001u;
        require(f.check()==Result::unavailable,"first person node admitted as WORLD");
        f.node=0xffffu;
        f.location=world::scratch_base-16u;
        require(f.check()==Result::unavailable,"partial scratch alias admitted");
        withheld+=6;
    }
    std::cout << Json{{"physical",rows.size()},{"copies",copied},{"products",composed},
                       {"withheld",withheld}}.dump() << '\n';
} catch(const std::exception &error) {std::cerr << error.what() << '\n';return 1;}
