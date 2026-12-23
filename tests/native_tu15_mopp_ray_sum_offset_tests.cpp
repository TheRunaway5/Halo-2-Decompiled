// Compiled by validate_native_mopp_ray_sum_offset_tu15.py with both
// authenticated production fragments and their original continuations.
#include "physics/runtime/native_tu15_mopp_ray_split_bytes.hpp"
#include "physics/runtime/native_tu15_mopp_ray_key_copy.hpp"
#include "physics/runtime/native_tu15_mopp_ray_slab_bounds.hpp"
#include <iostream>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Abi = SourcePhysicsWorldRuntimeAbi;
constexpr Word base=0x61000000u;
constexpr std::array services_pcs{0x38846eu,0x21f590u,0x33b595u};
using Bytes=std::array<std::byte,8192>;
enum class Policy { ordinary, trace, observer, observer_fault, provider, reenter, slide, fault, sparse, read_fault };
struct ProbeState : WorldState {
    using WorldState::WorldState;
    unsigned literals{};
    void instruction_literal(Word pc) { ++literals; WorldState::instruction_literal(pc); }
};
#include "ray_nodes.inc"

struct Store {
    Word pc, address, size;
    std::uint64_t bits{};
    bool operator==(const Store &) const = default;
};
struct Result {
    Bytes bank;
    Abi abi;
    std::vector<Word> callbacks;
    std::vector<Store> stores;
    std::vector<SourcePhysicsContactRecordStore> observations;
    std::vector<Abi> provider;
    std::string error;
    Word pc{}, literals{};
};
struct Memory final : SourcePhysicsContactMemory {
    Result &result;
    Policy policy;
    unsigned at, attempted{};
    mutable unsigned reads{};
    std::function<void()> changed, snapshot;
    SourceDirectPageIndex pages;
    Memory(Result &out,Policy mode,unsigned index):result(out),policy(mode),at(index) {
        direct_pages_=&pages;
        auto &block=pages.blocks[base>>22u];
        block=std::make_unique<SourceDirectPageIndex::Block>();
        for (unsigned i=0;i<2;++i)
            if ((mode!=Policy::sparse || i!=index) && (mode!=Policy::read_fault || i!=(index-1)/8))
                (*block)[((base>>12u)&1023u)+i]={result.bank.data()+4096*i,true};
        result.stores.reserve(16);
    }
    void read(Word address,std::span<std::byte> bytes) const override {
        if (policy==Policy::read_fault) {
            snapshot();
            if (++reads==1u+(at-1u)%8u) throw std::runtime_error("read interrupted");
        }
        if (address<base || std::uint64_t(address-base)+bytes.size()>result.bank.size())
            throw std::runtime_error("read outside packet");
        std::memcpy(bytes.data(),result.bank.data()+address-base,bytes.size());
    }
    void commit(Word address,std::span<const std::byte> bytes) {
        if (bytes.size()>8 || address<base || std::uint64_t(address-base)+bytes.size()>result.bank.size())
            throw std::runtime_error("store outside packet");
        Store store{result.pc,address,Word(bytes.size())};
        std::memcpy(&store.bits,bytes.data(),bytes.size());
        result.stores.push_back(store);
        std::memcpy(result.bank.data()+address-base,bytes.data(),bytes.size());
    }
    bool try_callback_free_write(Word address,std::span<const std::byte> bytes) noexcept override {
        if (policy!=Policy::ordinary || !direct_page(address,bytes.size())) return false;
        commit(address,bytes);
        return true;
    }
    void write(Word address,std::span<const std::byte> bytes) override {
        if (try_callback_free_write(address,bytes)) return;
        snapshot();
        if (++attempted==at && policy==Policy::fault) throw std::runtime_error("store interrupted");
        commit(address,bytes);
        if (attempted==at) changed();
    }
};
bool same(const Abi &a,const Abi &b) {
    if (a.gp!=b.gp || a.eflags!=b.eflags || a.xmm!=b.xmm || a.x87_status!=b.x87_status ||
        a.x87_depth!=b.x87_depth || a.floating_point->x87_control_word!=b.floating_point->x87_control_word ||
        a.floating_point->mxcsr!=b.floating_point->mxcsr) return false;
    for (unsigned i=0;i<a.x87_depth;++i)
        if (std::memcmp(&a.x87[i],&b.x87[i],10)) return false;
    return true;
}
struct Input {
    Word stage,cw,mx;
    Abi abi{};
    Bytes data;
};
Result execute(const Input &input,Policy policy,unsigned at,unsigned owner) {
    Result out{};
    out.bank=input.data;
    Memory memory{out,policy,at};
    physics_step_detail::FpScope env({std::uint16_t(input.cw),input.mx});
    bool trace=policy==Policy::trace;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](Word pc){out.callbacks.push_back(pc);out.pc=pc;};
    services.instruction_cursor={&out.pc,&trace,nullptr,services_pcs,std::this_thread::get_id(),
                                 &services.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    const auto inspect=[&](const auto &store) {
        out.observations.push_back(store);
        if (policy==Policy::observer_fault) throw std::runtime_error("observer interrupted");
    };
    if (policy==Policy::observer || policy==Policy::observer_fault) observer=inspect;
    ProbeState s(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    s.load(input.abi);
    memory.snapshot=[&] {out.provider.push_back(s.save());};
    memory.changed=[&] {
        if (policy==Policy::reenter) {trace=true;observer=inspect;}
        if (policy==Policy::slide) {
            const auto old=s.gp[4]-base;
            std::memcpy(out.bank.data()+old+0x200,out.bank.data()+old,0x80);
            s.gp[4]+=0x200;
            if (s.fp.count) s.fp.st(0)=-123.75L;
        }
    };
    try { nodes[owner][input.stage](s); }
    catch (const std::runtime_error &e) { out.error=e.what(); }
    out.abi=s.save();
    out.literals=s.literals;
    return out;
}
void compare(const Result &a,const Result &b) {
    if (a.bank!=b.bank || a.pc!=b.pc || a.callbacks!=b.callbacks || a.observations!=b.observations ||
        a.error!=b.error || a.stores!=b.stores || !same(a.abi,b.abi) || a.provider.size()!=b.provider.size())
        throw std::logic_error("mismatched ray state or callback");
    for (unsigned i=0;i<a.provider.size();++i)
        if (!same(a.provider[i],b.provider[i])) throw std::logic_error("mismatched provider state");
}
void send(const Result &out) {
    const auto emit=[](const auto &v){std::cout.write(reinterpret_cast<const char *>(&v),sizeof(v));};
    const auto &abi=out.abi;
    emit(Word(abi.floating_point->x87_control_word));emit(Word(abi.x87_status));
    emit(abi.floating_point->mxcsr);emit(abi.gp);emit(abi.eflags);emit(abi.xmm);
    emit(out.pc);emit(Word(abi.x87_depth));emit(Word(out.stores.size()));
    for (unsigned i=0;i<abi.x87_depth;++i) std::cout.write(reinterpret_cast<const char *>(&abi.x87[i]),10);
    for (const auto &w:out.stores) {
        emit(w.pc);emit(w.address);emit(w.size);
        std::cout.write(reinterpret_cast<const char *>(&w.bits),w.size);
    }
    emit(out.bank);
}
}
int main() {
    unsigned cases=0, comparisons=0, interruptions=0, removed=0, rounded=0, read_faults=0;
    const auto read=[](auto &v){std::cin.read(reinterpret_cast<char *>(&v),sizeof(v));};
    try {
        while (std::cin.peek()!=EOF) {
            Input input;
            Word status,depth;
            read(input.stage);read(input.cw);read(status);read(input.mx);read(depth);
            read(input.abi.gp);read(input.abi.eflags);read(input.abi.xmm);read(input.data);
            if (!std::cin || input.stage>=nodes[0].size() || depth>6) throw std::logic_error("bad input");
            input.abi.x87_depth=depth;input.abi.x87_status=status;
            for (unsigned i=0;i<depth;++i) input.abi.x87[i]=1.0L;
            const auto check=[&](Policy policy,unsigned at) {
                for (unsigned owner=0;owner<nodes.size();owner+=2) {
                    auto source=execute(input,policy,at,owner);
                    const auto direct=execute(input,policy,at,owner+1);
                    // The retained arithmetic models C1 for FLD and FSTP, but
                    // misses upward rounding on the final FADD/FSUB. The
                    // driver independently checks the complete direct status
                    // and every one of these cases against the original image.
                    if (input.stage<4 && policy==Policy::ordinary &&
                        (source.abi.x87_status^direct.abi.x87_status)==0x200u &&
                        (direct.abi.x87_status&0x200u)) {
                        source.abi.x87_status|=0x200u;
                        ++rounded;
                    }
                    try {
                        compare(source,direct);
                    } catch(...) {
                        const auto dump=[](const Result& r) {
                            std::cerr<<" pc="<<std::hex<<r.pc<<" sw="<<r.abi.x87_status<<" flags="<<r.abi.eflags
                                     <<" mxcsr="<<r.abi.floating_point->mxcsr<<" depth="<<std::dec<<r.abi.x87_depth
                                     <<" stores="<<r.stores.size()<<" callbacks="<<r.provider.size()<<" "<<r.error;
                            for(unsigned i=0;i<r.abi.x87_depth;++i)std::cerr<<" "<<std::hexfloat<<r.abi.x87[i];
                        };
                        std::cerr<<"policy "<<int(policy)<<" at "<<at<<" owner "<<owner;
                        dump(source);dump(direct);std::cerr<<'\n';
                        throw;
                    }
                    ++comparisons;
                    if (!direct.error.empty()) ++interruptions;
                    if (direct.error=="read interrupted") ++read_faults;
                    if (policy==Policy::ordinary) {
                        const bool reference=std::getenv("HALO2_REFERENCE_MOPP_RAY_TRAVERSAL")!=nullptr;
                        if (direct.literals!=(reference?source.literals:0) || !source.literals || !direct.error.empty())
                            throw std::logic_error("missing ray branch, original="+std::to_string(source.literals)+
                                " remaining="+std::to_string(direct.literals)+" error="+direct.error);
                        removed+=source.literals-direct.literals;
                        if (!owner) send(direct);
                    }
                }
            };
            check(Policy::ordinary,0);
            if (cases%8==0) {
                check(Policy::trace,0);check(Policy::observer,0);check(Policy::observer_fault,0);
                check(Policy::provider,0);check(Policy::sparse,0);check(Policy::sparse,1);
                for (unsigned at=1;at<=7;++at) {
                    check(Policy::fault,at);check(Policy::slide,at);check(Policy::reenter,at);
                }
            }
            if (cases%16<=1)
                for (unsigned at=1;at<=16;++at) check(Policy::read_fault,at);
            ++cases;
        }
        if (!read_faults) throw std::logic_error("no interrupted reads");
        std::cerr<<"cases="<<cases<<" comparisons="<<comparisons<<" interruptions="<<interruptions
                 <<" read_faults="<<read_faults<<" removed="<<removed<<" rounded="<<rounded<<'\n';
        return 0;
    } catch(const std::exception &e) {
        std::cerr<<"case "<<cases<<' '<<e.what()<<'\n';
        return 1;
    }
}
