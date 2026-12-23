#include "gameplay/weapons/native_tu15_effect_transform_product.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <map>
#include <tuple>
using namespace halo2;
using J=nlohmann::json;
namespace {
struct Prefix {};
void check(bool value,const std::string&why){if(!value)throw std::runtime_error(why);}
std::vector<std::byte>bytes(const std::string&s){std::vector<std::byte>out;for(std::size_t n=0;n<s.size();n+=2)out.push_back(std::byte(std::stoul(s.substr(n,2),nullptr,16)));return out;}
std::string hex(std::span<const std::byte>data){constexpr char digits[]="0123456789abcdef";std::string out;for(auto b:data){const auto n=std::to_integer<unsigned>(b);out+=digits[n>>4];out+=digits[n&15];}return out;}
SourcePhysicsWorldRuntimeAbi abi_for(const J&row){
    SourcePhysicsWorldRuntimeAbi a{};a.gp=row.at("gp");a.eflags=row.at("eflags");a.xmm=row.at("xmm");
    const auto fp=row.at("before_fp");a.floating_point=SourcePhysicsFactoryFloatingPoint{fp[0].get<std::uint16_t>(),fp[2].get<std::uint32_t>()};
    a.x87_status=fp[1];a.x87_depth=row.at("live_x87").size();
    for(unsigned n=0;n<a.x87_depth;++n){const auto value=bytes(row.at("live_x87")[n]);std::memcpy(&a.x87[n],value.data(),10);}return a;
}
void same_abi(const SourcePhysicsWorldRuntimeAbi&a,const J&state,const J&row){
    check(a.gp==state.at("gp").get<std::array<std::uint32_t,8>>()&&a.eflags==state.at("eflags").get<std::uint32_t>(),"Effect product GP/full flags differ");
    const auto expected=state.at("xmm").get<std::array<std::array<std::uint32_t,4>,8>>();
    for(unsigned n=0;n<8;++n)for(unsigned lane=0;lane<4;++lane)
        check(a.xmm[n][lane]==expected[n][lane],"Effect product XMM differs "+row.at("name").get<std::string>()+" xmm"+std::to_string(n)+" lane"+std::to_string(lane)+" actual="+std::to_string(a.xmm[n][lane])+" expected="+std::to_string(expected[n][lane]));
    const auto fp=state.at("fp");check(a.floating_point->x87_control_word==fp[0].get<unsigned>()&&a.x87_status==fp[1].get<unsigned>()&&a.floating_point->mxcsr==fp[2].get<unsigned>(),"Effect product FP controls/status differ");
    check(a.x87_depth==row.at("live_x87").size(),"Effect product live x87 depth changed");
    for(unsigned n=0;n<a.x87_depth;++n){const auto value=bytes(row.at("live_x87")[n]);check(!std::memcmp(&a.x87[n],value.data(),10),"Effect product live80 changed");}
}
struct Memory:SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::vector<std::byte>>banks;
    std::uint32_t*pc{};SourcePhysicsWorldRuntimeAbi*abi{};const J*row{};
    unsigned writes{},observed{};mutable unsigned reads{},packets{};std::string phase;unsigned ordinal{};
    mutable J read_events=J::array();J write_events=J::array();
    auto bank(std::uint32_t at,std::size_t count)const{auto i=banks.upper_bound(at);check(i!=banks.begin(),"Unmapped product bank");--i;check(std::uint64_t(at-i->first)+count<=i->second.size(),"Product access escaped bank");return i;}
    bool is_read()const{return *pc==0x145560u||*pc==0x14566eu||row->at("read_sites").contains(std::to_string(*pc));}
    void packet()const{
        if(!abi||!row->contains("io_states"))return;
        const auto key=std::to_string(*pc);const auto i=row->at("io_states").find(key);
        if(i!=row->at("io_states").end()){same_abi(*abi,*i,*row);++packets;}
    }
    void read(std::uint32_t at,std::span<std::byte>out)const override{
        packet();if(is_read()){
            if(phase=="before_read"&&reads==ordinal)throw Prefix{};
            ++reads;read_events.push_back(J{{"instruction",*pc},{"address",at},{"bytes",out.size()}});
        }
        const auto i=bank(at,out.size());std::copy_n(i->second.begin()+(at-i->first),out.size(),out.begin());
    }
    void write(std::uint32_t at,std::span<const std::byte>data)override{
        packet();if(phase=="before_write"&&writes==ordinal)throw Prefix{};
        const auto i=bank(at,data.size());auto&storage=banks.at(i->first);
        write_events.push_back(J{{"instruction",*pc},{"address",at},{"before",hex(std::span(storage).subspan(at-i->first,data.size()))},{"written",hex(data)}});
        std::copy(data.begin(),data.end(),storage.begin()+(at-i->first));++writes;
    }
};
Memory memory_for(const J&row,std::uint32_t&pc){
    Memory memory;memory.pc=&pc;memory.row=&row;
    for(const auto&bank:row.at("banks"))memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
    const auto fault=row.value("fault",J::object());memory.phase=fault.value("phase",std::string{});memory.ordinal=fault.value("ordinal",0u);return memory;
}
namespace effect = native_effect_transform_product_detail;
using Word = std::uint32_t;
using Observer = SourcePhysicsContactRecordObserver;
enum class Route { basis, watched, other, custom, remapped, late_watch };

struct Pages final : Memory {
    SourceDirectPageIndex index;
    decltype(banks) retired;
    Observer *late{};
    bool remap{};

    Pages(Memory source, std::optional<Word> omitted = {}) : Memory(std::move(source)) {
        for (auto &[base, block] : banks) {
            check(!(base & 4095u) && !(block.size() & 4095u), "Partial original product page");
            for (unsigned at = 0; at < block.size(); at += 4096) {
                const auto page = (base + at) >> 12;
                if (omitted == page) continue;
                auto &slot = index.blocks[page >> 10];
                if (!slot) slot = std::make_unique<SourceDirectPageIndex::Block>();
                (*slot)[page & 1023u].bytes = block.data() + at;
            }
        }
        direct_pages_ = &index;
    }
    void write(Word at, std::span<const std::byte> data) override {
        Memory::write(at, data);
        if (writes != 1) return;
        if (remap) {
            // A real MOVSS/MOVHPS write can rebind either input before
            // the remaining row coefficients or the return are read.
            direct_pages_ = nullptr;
            retired = std::move(banks);
            banks = retired;
            for (auto &[base, block] : retired) std::fill(block.begin(), block.end(), std::byte{0xa7});
        }
        if (late) *late = [this](const auto &event) {
            const auto &prior = write_events.at(observed);
            check(event.address == prior.at("address") && event.instruction == prior.at("instruction") &&
                  hex(event.written) == prior.at("written").get<std::string>(), "Late basis observer lost a store");
            check(observed ? hex(event.before) == prior.at("before").get<std::string>() : event.before.empty(),
                  "Late basis observer preimage changed");
            ++observed;
        };
    }
};

struct BasisChecks {
    unsigned cases{}, direct{}, crossed{}, read_faults{}, write_faults{}, observer_faults{};
    void replay(const J &rows, const J &row, Route route) {
        const auto phase = row.value("fault", J::object()).value("phase", std::string{});
        std::optional<Word> denied;
        if (phase == "before_read") {
            // Keep every other page eligible; stop at exactly this real read.
            const auto &full = rows.at(row.at("seed_id").get<unsigned>());
            const auto ordinal = row.at("fault").at("ordinal").get<unsigned>();
            denied = full.at("reads").at(ordinal).at("address").get<Word>() >> 12;
            ++read_faults;
        } else if (phase == "before_write") ++write_faults;
        else if (phase == "after_write") ++observer_faults;
        Word pc = 0x17ba85u;
        auto a = abi_for(row);
        Pages memory(memory_for(row, pc), denied);
        memory.abi = &a;
        memory.remap = route == Route::remapped;
        Observer observer;
        if (route == Route::late_watch) memory.late = &observer;
        if (route == Route::watched) observer = [&](const auto &) {
            memory.packet();
            if (phase == "after_write" && memory.observed == memory.ordinal) throw Prefix{};
            ++memory.observed;
        };
        const bool admitted = route != Route::custom && route != Route::other &&
            !observer && !effect::basis_reference() && std::endian::native == std::endian::little;
        J reads = J::array();
        for (const auto &ev : row.at("reads")) {
            const auto at = ev.at("address").get<Word>();
            const bool split = ev.at("bytes").get<unsigned>() > 4096u - (at & 4095u);
            const bool revoked = (memory.remap || memory.late) && ev.at("instruction").get<Word>() > 0x1455cdu;
            if (admitted && !revoked && !split && denied != (at >> 12)) ++direct;
            else reads.push_back(ev);
            if (admitted && split) ++crossed;
        }
        if (denied) memory.ordinal = unsigned(reads.size());
        const auto host = _mm_getcsr();
        bool stopped{};
        try {
            if (route == Route::custom) {
                // An unsealed matching cursor is still only an output.
                SourcePhysicsWorldRuntimeServices services;
                services.instruction = [](Word) { throw std::runtime_error("Unexpected literal callback"); };
                constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
                services.instruction_cursor = {&pc, nullptr, nullptr, sites, std::this_thread::get_id(),
                                               &services.instruction.target_type(), true, true};
                check(effect::try_native(memory, a, services, observer), "Custom product rejected");
            } else {
                effect::product(memory, a, observer, &pc, route == Route::other ? 0x1e12ebu : pc);
            }
        } catch (const Prefix &) { stopped = true; }
        check(host == _mm_getcsr() && pc == row.at("last_pc") && stopped != row.at("completed").get<bool>(),
              "Effect basis completion, host controls or cursor differ");
        same_abi(a, row.at("final"), row);
        check(memory.read_events == reads, "Effect basis changed the retained read/fault sequence");
        check(memory.write_events == row.at("writes"), "Effect basis changed a write or preimage");
        if (route == Route::late_watch) check(memory.observed == 9, "Missed late basis observation");
        for (const auto &b : row.at("banks"))
            check(hex(memory.banks.at(b.at("address").get<Word>())) == b.at("after").get<std::string>(), "Different basis bank");
        ++cases;
    }
};

void crossing_slots(const J &row) {
    // Force each stack operand to cross a page and overwrite the return word
    // with the product. Compare against the existing ordered 145560 adapter.
    for (Word offset : {4090u, 4094u}) {
        const auto replay = [&](Word caller) {
            Word pc = 0x17ba85u;
            auto a = abi_for(row);
            Pages memory(memory_for(row, pc));
            auto *stack = memory.banks.at(0x62000000u).data() + offset;
            a.gp[4] = 0x62000000u + offset;
            const Word ret = 0x17ba8au;
            std::memcpy(stack, &ret, 4);
            std::memcpy(stack + 4, &a.gp[4], 4);
            if (offset == 4090u) {
                // This cursor and the last B coefficient name the same
                // bytes. The load must see the cursor for its own site.
                auto *cell = memory.banks.at(0x61000000u).data() + (a.gp[2] - 0x61000000u) + 4u;
                check(!(reinterpret_cast<std::uintptr_t>(cell) % alignof(Word)), "Misaligned cursor fixture");
                memory.pc = std::construct_at(reinterpret_cast<Word *>(cell), pc);
            }
            effect::product(memory, a, {}, memory.pc, caller);
            check(*memory.pc == 0x14566eu, "Lost crossing RET cursor");
            if (caller && !effect::basis_reference())
                check(memory.read_events.size() == 1 &&
                      memory.read_events.at(0).at("instruction") == (offset == 4090u ? 0x145560u : 0x14566eu),
                      "Missing crossing word read");
            return std::tuple{a.gp, a.xmm, a.eflags, a.floating_point->mxcsr, memory.write_events, memory.banks};
        };
        check(replay(0x17ba85u) == replay(0u), "Crossing stack or RET alias changed basis output");
    }
}

J refusal(const J&row,bool forced){
    std::uint32_t pc{};auto a=abi_for(row);auto memory=memory_for(row,pc);unsigned callbacks{};bool trace{};
    SourcePhysicsWorldRuntimeServices services;services.instruction=[&](auto p){pc=p;++callbacks;};
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    services.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    const auto refused=[&](bool execute=true,const SourcePhysicsContactRecordObserver&observe={}){
        const auto original=abi_for(row);a=original;memory=memory_for(row,pc);callbacks=0;
        check(!native_effect_transform_product_detail::try_native(memory,a,services,observe),"Unsupported product protocol admitted");
        check(a.gp==original.gp&&a.xmm==original.xmm&&a.eflags==original.eflags&&memory.banks==memory_for(row,pc).banks,"Product refusal mutated input");
        if(execute){native_weapon_effect_dispatch_tu15_run(memory,0x145560u,a,services,observe);check(callbacks==69&&pc==0x14566eu,"Product fallback lost measured callbacks");same_abi(a,row.at("final"),row);}
    };
    if(forced){refused();return J{{"native_refused",true},{"callbacks",callbacks},{"last_pc",pc},{"returned_eax",a.gp[0]}};}
    const auto cursor=services.instruction_cursor;services.instruction_cursor={};refused();services.instruction_cursor=cursor;
    trace=true;refused();trace=false;
    const auto instruction=services.instruction;services.instruction=[instruction](auto p){instruction(p);};refused();services.instruction=instruction;
    services.instruction_cursor.executor={};refused();services.instruction_cursor.executor=std::this_thread::get_id();
    services.instruction_cursor.literal_service_sites=false;refused();services.instruction_cursor.literal_service_sites=true;
    services.instruction_cursor.observation_only_stores=false;unsigned stores{};refused(true,[&](const auto&){++stores;});check(stores==9,"Product fallback observer lost stores");
    services.instruction_cursor=cursor;
    a=abi_for(row);a.floating_point.reset();check(!native_effect_transform_product_detail::try_native(memory,a,services,{}),"Product admitted missing FP");
    a=abi_for(row);a.floating_point->mxcsr&=~0x80u;check(!native_effect_transform_product_detail::try_native(memory,a,services,{}),"Product admitted unmasked SSE");
    a=abi_for(row);a.active_mmx.emplace();check(!native_effect_transform_product_detail::try_native(memory,a,services,{}),"Product admitted active MMX");
    return {};
}
}
int main(int argc,char**argv)try{
    check(argc==2,"Supply original product fixture");std::ifstream input(argv[1]);const auto fixture=J::parse(input);
    const auto&first=fixture.at("cases")[0];if(std::getenv("HALO2_EFFECT_PRODUCT_REFUSAL_TEST")){std::cout<<refusal(first,true).dump()<<'\n';return 0;}
    refusal(first,false);unsigned packets{};unsigned comparisons{};
    for(const auto&row:fixture.at("cases"))for(unsigned route=0;route<5;++route){
        if(!row.at("completed").get<bool>()&&route>=2)continue;
        std::uint32_t pc{};auto memory=memory_for(row,pc);auto a=abi_for(row);memory.abi=&a;
        SourcePhysicsWorldRuntimeServices services;unsigned callbacks{};services.instruction=[&](auto p){++callbacks;pc=p;};
        constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
        services.instruction_cursor={&pc,nullptr,nullptr,sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        SourcePhysicsContactRecordObserver observe=[&](const auto&){memory.packet();if(memory.phase=="after_write"&&memory.observed==memory.ordinal)throw Prefix{};++memory.observed;};
        const auto host=_mm_getcsr();std::uint16_t cw{},sw{};asm volatile("fnstcw %0;fnstsw %1":"=m"(cw),"=m"(sw));bool stopped{};
        try{
            if(route==0)check(native_effect_transform_product_detail::try_native(memory,a,services,observe),"Direct product native refused");
            else if(route==1)native_weapon_effect_dispatch_tu15_run(memory,0x145560u,a,services,observe);
            else if(route==2)native_weapon_effect_dispatch_tu15_run(memory,0x145560u,a,services,{});
            else if(route==3){
                SourceWeaponEffectPresentation presentation;SourcePhysicsContactRecordObserver empty;NativeWeaponEffectBirthColorCollector collector(presentation,empty);auto borrow=collector.borrow();
                services.instruction_cursor.observation_only_stores=false;
                check(NativeWeaponEffectBirthColorCollector::qualified(collector.observer()),"Actual product birth collector unqualified");
                native_weapon_effect_dispatch_tu15_run(memory,0x145560u,a,services,collector.observer());
            }
            else{services.instruction_cursor={};native_weapon_effect_dispatch_tu15_run(memory,0x145560u,a,services,observe);}
        }catch(const Prefix&){stopped=true;}
        std::uint16_t after_cw{},after_sw{};asm volatile("fnstcw %0;fnstsw %1":"=m"(after_cw),"=m"(after_sw));
        check(host==_mm_getcsr()&&cw==after_cw&&sw==after_sw,"Product changed host FP");
        check(stopped==!row.at("completed").get<bool>(),"Product completion differs");
        check(callbacks==(route==4?69u:0u),"Product native/retained callback count differs");
        same_abi(a,row.at("final"),row);check(pc==row.at("last_pc").get<std::uint32_t>(),"Product cursor differs");
        check(memory.read_events==row.at("reads"),"Product physical read sequence differs");
        check(memory.write_events==row.at("writes"),"Product physical write sequence differs "+row.at("name").get<std::string>()+" route="+std::to_string(route)+" actual="+memory.write_events.dump()+" expected="+row.at("writes").dump());
        for(const auto&bank:row.at("banks"))check(hex(memory.banks.at(bank.at("address").get<std::uint32_t>()))==bank.at("after").get<std::string>(),"Product final bank differs");
        packets+=memory.packets;++comparisons;
    }
    BasisChecks basis;
    const auto &rows = fixture.at("cases");
    for (const auto &row : rows) {
        if (row.at("completed").get<bool>()) {
            for (auto route : {Route::basis, Route::watched, Route::custom, Route::other, Route::remapped, Route::late_watch})
                basis.replay(rows, row, route);
        } else {
            const auto watched = row.at("fault").at("phase") == "after_write";
            basis.replay(rows, row, watched ? Route::watched : Route::basis);
        }
    }
    crossing_slots(first);
    check(basis.read_faults && basis.write_faults && basis.observer_faults, "Missing effect basis faults");
    if (effect::basis_reference()) check(!basis.direct, "Reference basis performed direct reads");
    else check(basis.direct && basis.crossed, "Missing direct or split effect basis reads");
    std::cout << J{{"passed", true}, {"comparisons", comparisons}, {"live_io_full_abi_packets", packets},
        {"native_literal_callbacks", 0}, {"basis_comparisons", basis.cases}, {"basis_direct_reads", basis.direct},
        {"basis_page_crossings", basis.crossed}, {"basis_read_faults", basis.read_faults},
        {"basis_write_faults", basis.write_faults}, {"basis_observer_faults", basis.observer_faults}}.dump() << '\n';
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
