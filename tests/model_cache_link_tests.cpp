#include "rendering/models/model_cache_link.hpp"
#include <array>
#include <iostream>
#include <string_view>

namespace {
using namespace halo2;

using Word = std::uint32_t;
constexpr Word owner=0x84110003u, token=0x9a000011u, frame=0x830105a9u;

void require(bool ok, const char* msg) {
    if (!ok) throw FormatError(msg);
}

struct Bank final : SourcePhysicsContactMemory {
    SourceDirectPageIndex index;
    std::array<std::byte, 0x10000> bytes{};
    Word reads{}, writes{};
    mutable Word validations{};
    bool stale{};
    Bank() {
        direct_pages_=&index;
        index.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
        for (unsigned i=0;i<16;++i) page(i,true);
    }
    void page(unsigned i,bool present) {
        (*index.blocks[0])[i]={present ? bytes.data()+4096*i : nullptr,false};
    }
    void read(Word p,std::span<std::byte> out) const override {
        require(std::uint64_t(p)+out.size()<=bytes.size(),"invalid read");
        std::memcpy(out.data(),bytes.data()+p,out.size());
    }
    void write(Word p,std::span<const std::byte> in) override {
        require(std::uint64_t(p)+in.size()<=bytes.size(),"invalid write");
        std::memcpy(bytes.data()+p,in.data(),in.size());
    }
    void set(Word p,Word value) { write(p,std::as_bytes(std::span(&value,1))); }
    SourceModelResourceWorld world() {
        SourceModelResourceWorld w;
        w.direct_memory=this;
        w.banks.objects=0x1000;
        w.render_cache_pool=0x4000;
        w.render_frame=frame;
        w.banks.read=[this](Word p,std::size_t n) {
            ++reads;
            require(std::uint64_t(p)+n<=bytes.size(),"invalid reader");
            return std::span<const std::byte>(bytes).subspan(p,n);
        };
        w.write=[this](Word p,std::size_t n) {
            ++writes;
            require(std::uint64_t(p)+n<=bytes.size(),"invalid writer");
            return std::span(bytes).subspan(p,n);
        };
        w.cache_acquired=model_cache::FrameCheck{*this,frame};
        set(0x1044,0x2000);
        set(0x2000+3*12+8,0x3000);
        set(0x30cc,token);
        set(0x4044,0x5000);
        set(0x6104,owner);
        set(0x61bc,0x7ff901ffu);
        return w;
    }
};

void test() {
    Bank bank;
    auto w=bank.world();
    const auto prior=[&] {
        return model_cache::prior(w,owner,token,0x61bc+std::uint32_t(w.view));
    };
    const bool off=model_cache::reference();
    for (Word i=0;i<4;++i) {
        w.view=int(i);
        const auto expected=std::array<int,4>{-1,1,-7,127}[i];
        const auto n=bank.validations;
        require(prior()==expected,"prior view or signed LOD");
        require(bank.validations==n+(off?3:1),"same-frame checks");
        require(source_model_prior_lod(owner,w)==expected,"prior LOD");
        require(source_model_cached_regions(owner,w)==0x61c0+i*16,"regions");
        source_model_cache_lod(owner,10+i,w);
        require(std::to_integer<unsigned>(bank.bytes[0x61bc+i])==10+i,"LOD publication");
        require(bank.validations==n+(off?6:4),"observer count");
    }
    require(bank.reads==0 && bank.writes==4,"direct-page reads or observed writes");

    bank.stale=true;
    auto n=bank.validations;
    bool rejected=false;
    try { (void)prior(); }
    catch(const FormatError& e) { rejected=std::string_view(e.what())=="stale frame"; }
    require(rejected && bank.validations==n+1 && bank.writes==4,"stale frame accepted");
    bank.stale=false;

    // A checked LOD load can change the view. Consult the observer again.
    bank.page(6,false);
    n=bank.validations;
    require(prior()==13 && bank.reads==1 && bank.validations==n+3,"partial LOD page");
    const auto read=w.banks.read;
    w.banks.read=[&](Word p,std::size_t size) {
        bank.stale=true;
        return read(p,size);
    };
    rejected=false;
    try { (void)prior(); }
    catch(const FormatError& e) { rejected=std::string_view(e.what())=="stale frame"; }
    require(rejected && bank.validations==n+5,"check after indirect read");
    bank.stale=false;
    bank.page(6,true);
    w.banks.read=read;

    Bank other;
    w.cache_acquired=model_cache::FrameCheck{other,frame};
    require(prior()==13 && other.validations==3,"different bank binding");
    w.cache_acquired=model_cache::FrameCheck{bank,frame};
    ++w.render_frame;
    n=bank.validations;
    require(prior()==13 && bank.validations==n+3,"different frame binding");
    --w.render_frame;
    unsigned calls{};
    w.cache_acquired=[&](Word object,Word t) {
        require(object==owner && t==token,"custom observer input");
        if(++calls==1)bank.set(0x61bc,0x25090909u);
        if(calls==2)bank.set(0x61bc,0x10000000u);
    };
    require(prior()==0x25 && calls==3,"custom observer sequencing");
    w.cache_acquired={};
    require(prior()==0x10,"missing observer");

    // A table callback can rebind the record between reads. No cached
    // address is valid across it, or on the next acquisition.
    bank.page(4,false);
    bank.set(0x7104,owner);
    bank.set(0x71bc,0x21000000u);
    bank.set(0x6104,owner+0x10000u);
    unsigned table_reads{};
    std::array<std::byte,4> old{};
    bank.read(0x4044,old);
    w.banks.read=[&](Word p,std::size_t size) {
        if(p==0x4044 && ++table_reads==1) {
            bank.set(p,0x6000);
            return std::span<const std::byte>(old);
        }
        return read(p,size);
    };
    require(source_model_prior_lod(owner,w)==0x21 && table_reads==3,"table callback rebind");
    bank.page(4,true);
    bank.set(0x6104,owner);
    bank.set(0x4044,0x5000);
    require(source_model_prior_lod(owner,w)==0x10 && table_reads==3,"next acquisition");
    for(auto bad : {0x80000100u,0x0000ffffu}) {
        bank.set(0x30cc,bad);
        rejected=false;
        try { (void)source_model_prior_lod(owner,w); }
        catch(const FormatError& e) {
            rejected=std::string_view(e.what())=="source model resource cache token escapes256 records";
        }
        require(rejected,"invalid token");
    }
    bank.set(0x30cc,token);
    bank.set(0x6104,owner+0x10000u);
    rejected=false;
    try { (void)source_model_prior_lod(owner,w); }
    catch(const FormatError& e) {
        rejected=std::string_view(e.what())=="source model cache requires its original256-record pool and stride";
    }
    require(rejected,"mismatched full-salt owner");
}
} // namespace

// Isolated cache test. This records invocations of the live validation hook.
// Integration covers the real binding in source_presented_model_input_tu15.cpp.
namespace halo2 {
void source_validate_presented_model_frame_tu15(const SourcePhysicsContactMemory& m,Word object,Word stamp) {
    const auto& bank=static_cast<const Bank&>(m);
    ++bank.validations;
    require(object==owner && stamp==frame,"incorrect owner or frame");
    if(bank.stale)throw FormatError("stale frame");
}
}
int main() try {
    test();
    std::cout<<"PASS model cache fields, frame validation and observer ordering\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
