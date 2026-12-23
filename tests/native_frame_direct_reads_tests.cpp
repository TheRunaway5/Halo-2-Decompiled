// Built by test_native_execution_accounting.py with and without the
// accounting-only direct scalar probes. No live game data is required.
#include "halo2/native_execution_accounting.hpp"
#include "halo2/detail/native_frame_accounting.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/native_tu15_mopp_ray_caller_frame.hpp"
#include <cassert>

namespace {
using namespace halo2;
using namespace execution_accounting;
using Word = std::uint32_t;
constexpr UnitIdentity unit{"direct.cpp","a","b","tu15"};
Counter root(&unit,"caller",0), child(&unit,"required_entry_original",1);
constexpr Word sp = 0x1fe0;

struct Bank : SourcePhysicsContactMemory {
    std::array<std::byte,8192> bytes;
    SourceDirectPageIndex index;
    mutable unsigned provider{}, grants{};
    Bank() {
        bytes.fill(std::byte{0x56});
        index.blocks[0] = std::make_unique<SourceDirectPageIndex::Block>();
        (*index.blocks[0])[1] = {bytes.data(),false};
        direct_pages_ = &index;
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if(a < 0x2000 || a + n > 0x3000)return {};
        ++grants;
        RequiredCall::access(this,a,n,true);
        return std::span(bytes).subspan(a-0x1000,n);
    }
    void read(Word a, std::span<std::byte> output) const override {
        RequiredCall::access(this,a,output.size(),false);
        ++provider;
        std::memcpy(output.data(),bytes.data()+a-0x1000,output.size());
    }
    void write(Word, std::span<const std::byte>) override {std::terminate();}
};

struct State {
    Bank& memory;
    std::array<Word,8> gp{};
    Word flags{}, fp{};
};
struct Before {};
struct Ray : native_mopp_ray_caller_detail::Frame<State,Before> {
    using Frame::Frame;
    using Frame::word;
};

void typed_trial() {
    SourceRuntimeMemory bank;
    std::array<std::byte,4096> bytes;
    bytes.fill(std::byte{0x56});
    bank.mount(0x1000,bytes,SourceRuntimeMemory::Access::ReadWrite,"input");
    Word pc=0x8010;
    Scope outer(root,1);
    Scope inner(child,1);
    RequiredCall call(0x30b952,0x30aa70,false,&bank,sp,&pc);
    native_frame_effect_reset::Inputs inputs(bank);
    std::array<Word,3> packet{};
    assert(inputs.load(sp,packet) && packet[2]==0x56565656u);
    // The overlap check grants a view but does not copy the requested word.
    ++pc;
    Word value{};
    assert(!inputs.load(sp+4,value) && value==0);
    ++pc;
    assert(inputs.load(sp+12,value) && value==0x56565656u);
    ++pc;
    assert(!inputs.load(sp+30,value));
}

void trial() {
    Scope outer(root,1);
    Scope inner(child,1);
    Bank bank, other;
    Word pc=0x8000;
    RequiredCall call(0x30b952,0x30aa70,false,&bank,sp,&pc);
    State state{bank};
    Before hook;
    Ray ray(state,hook);
    assert(ray.word(sp) == 0x56565656);
    pc=0x30aa7e;
    assert(ray.word(sp+8) == 0x56565656);
    pc=0x8001;
    assert(ray.word(sp+1,1) == 0x56);
    pc=0x8002;
    assert(ray.word(sp+16,2) == 0x5656);
    pc=0x8003;
    assert(ray.word(sp+19,3) == 0x565656);
    // Crossing the end of the full page uses exactly one provider read.
    pc=0x8004;
    assert(ray.word(sp+30) == 0x56565656);
    pc=0x8005;
    assert(ray.word(sp+32) == 0x56565656);
    pc=0x8006;
    assert(native_frame_world_queries::ordinary<Word>(bank,sp+4) == 0x56565656);
    assert(!native_frame_world_queries::ordinary<Word>(bank,sp+30));
    pc=0x8007;
    assert(native_frame_world_queries::ordinary<std::uint64_t>(bank,sp+36) == 0x5656565656565656ULL);
    pc=0x8008;
    native_move_queries::Frame<State> move(state,&pc,nullptr);
    native_move_queries::Fields fields(bank,sp,24);
    assert(move.field(0x8009,fields,12) == 0x56565656);
    assert(move.field<2>(0x800a,fields,29) == 0x5656);
    assert(move.field(0x800b,fields,30) == 0x56565656);
    pc=0x800c;
    assert(ray.word(sp+67,1) == 0x56);
    assert(ray.word(sp+68,1) == 0x56);
    assert(ray.word(sp-1,1) == 0x56);
    assert(native_frame_world_queries::ordinary<Word>(other,sp+4) == 0x56565656);
    assert(pc==0x800c && bank.provider==2 && bank.grants==4);
}
}
int main(int argc,char **argv) {
    if(argc!=3 || !halo2::execution_accounting::write_report(argv[1]))return 2;
    trial();
    typed_trial();
    return halo2::execution_accounting::write_report(argv[2]) ? 0 : 3;
}
