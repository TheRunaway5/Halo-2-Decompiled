// Compiled by tools/validate_native_frame_loop_root_tu15.py.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_loop_root.hpp"

namespace {
using namespace motion_transfer_test;
namespace loop = native_frame_loop_root;
#include "loop_root_original.inc"

struct Fixture {
    SourceRuntimeMemory bank;
    Word pc = 0xf00du;
    Word sp;
    loop::Request request;
    bool anchor{};
    unsigned events{};
    Fixture(const Json &row) : sp(row.at("gp")[4]),
            request{row.at("gp")[0],row.at("header"),row.at("body")} {
        for (const auto &page : row.at("banks")) {
            const Word at = page.at("address");
            const auto bytes = decode(page.at("before"));
            bank.mount(at,bytes,Access::ReadWrite,"static emitter query");
        }
    }
    loop::Owner permit(const Serial &serial) {
        return {bank,serial,this,pc,stack,stack+8192,
                [](const void *owner, Word, std::size_t) noexcept {
                    return !static_cast<const Fixture*>(owner)->anchor;
                }};
    }
    bool original(const Json &row) {
        Abi input{};
        input.gp=row.at("gp");
        input.xmm=row.at("xmm");
        input.eflags=row.at("eflags");
        floating(input,row.at("before_fp"));
        physics_step_detail::FpScope controls(*input.floating_point);
        Services services;
        services.instruction=[&](Word p){pc=p;};
        std::vector<Store> writes;
        Observer observer=[&](const Store &s){writes.push_back(s);};
        WorldState s{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        s.load(input);
        run_bbd50(s);
        const auto result=s.save();
        auto expected=input;
        expected.gp=row.at("final_gp");
        expected.xmm=row.at("final_xmm");
        expected.eflags=row.at("final_eflags");
        floating(expected,row.at("final_fp"));
        if (!same(expected,result)) {
            differences(expected,result);
            throw std::runtime_error("Xbox vector state differs");
        }
        std::vector<Store> physical;
        for (const auto &write : row.at("writes"))
            physical.push_back({write.at("instruction"),write.at("address"),
                                decode(write.at("before")),decode(write.at("written"))});
        require(writes==physical,"Xbox vector ordered writes");
        return (result.gp[0] & 255u)!=0;
    }
    void verify(const Json &row) const {
        require(pc==0xbbd91u,"Wrong root flag return");
        for (const auto &page : row.at("banks")) {
            const auto expected=decode(page.at("after"));
            std::vector<std::byte> bytes(expected.size());
            bank.read(page.at("address").get<Word>(),bytes);
            require(expected==bytes,"Root flag memory differs");
        }
    }
};

void controls(const Json &row) {
    Fixture f(row);
    Serial count(f.bank,Serial::Visibility::CallBoundary);
    auto owner=f.permit(count);
    const auto start=count.load();
    const auto bytes=f.bank.checkpoint();
    auto reject=[&](bool permitted=true) {
        require(!loop::query(owner,f.sp,f.request,permitted).has_value(),"Unexpected root admission");
        require(f.pc==0xf00du && count.load()==start && f.bank.checkpoint()==bytes &&
                f.events==0,"Declined query had side effects");
    };
    reject(false);
    f.anchor=true;
    reject();
    f.anchor=false;
    owner.low=f.sp;
    reject();
    owner.low=stack;
    owner.high=f.sp;
    reject();
    owner.high=stack+8192;
    ++f.request.body;
    reject();
    --f.request.body;
    ++f.request.header;
    reject();
    --f.request.header;
    f.request.object=0xffffffffu;
    reject();
    f.request.object=row.at("gp")[0];
    {
        Serial every(f.bank);
        reject();
    }
    source_runtime_register_write_observer(f.bank,&f.events,[&](Word,std::size_t){++f.events;});
    reject();
    source_runtime_unregister_write_observer(f.bank,&f.events);
    source_runtime_register_write_guard(f.bank,&f.events,[&](Word p,std::size_t n){
        require(p==f.sp-4 && n==4,"Wrong interrupted slot");
        ++f.events;
        throw std::runtime_error("guarded ESI save");
    });
    reject();
    bool interrupted=false;
    try {f.original(row);}
    catch (const std::exception &e) {interrupted=std::string(e.what())=="guarded ESI save";}
    source_runtime_unregister_write_guard(f.bank,&f.events);
    require(interrupted && f.pc==0xbbd56u && f.events==1 && f.bank.checkpoint()==bytes,
            "Guard lost original fault");
}
} // namespace

int main(int argc, char **argv) try {
    using namespace motion_transfer_test;
    require(argc==2,"Expected a loop root fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    unsigned direct{}, comparisons{};
    for (const auto &row : rows) {
        Fixture baseline(row);
        const bool expected=baseline.original(row);
        baseline.verify(row);
        Fixture f(row);
        Serial serial(f.bank,Serial::Visibility::CallBoundary);
        const auto start=serial.load();
        const auto flag=loop::query(f.permit(serial),f.sp,f.request,true);
        require(flag.has_value()==(!loop::reference() && row.at("candidate").get<bool>()),
                "Unexpected loop flag selection");
        if (!flag) require(f.pc==0xf00du && start==serial.load(),"Fallback mutated state");
        require((flag ? *flag : f.original(row))==expected && serial.load()-start==1,
                "Incorrect flag or save count");
        f.verify(row);
        direct+=flag.has_value();
        ++comparisons;
    }
    controls(rows.at(0));
    std::cout<<Json{{"direct",direct},{"comparisons",comparisons},{"negative",10},{"interrupted",1}}<<'\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
