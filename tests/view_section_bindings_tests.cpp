#include "gameplay/objects/view_section_bindings.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <tuple>

using namespace halo2;
namespace {
using Part=SceneryViewBindings::ShaderPart;
using Run=SceneryViewBindings::PartRun;
void check(bool valid,const char* message) {if(!valid)throw std::runtime_error(message);}

void scenery() {
    // Both sections contain part 7. In section 3 its second shader record
    // deliberately disagrees with the first. Both records must execute.
    std::array parts{Part{2,7,0},Part{3,7,1},Part{3,5,2},Part{2,8,3},Part{3,7,4}};
    std::array runs{Run{3,7,0,3,0},Run{2,7,3,6,0},Run{3,5,9,3,0},
                    Run{3,7,12,3,0},Run{2,8,15,3,0},Run{1,7,18,3,0}};
    SceneryViewBindings::index(parts,runs);
    check(parts[4].first_binding==1 && runs[0].binding==1 && runs[3].binding==1 &&
          runs[1].binding==0 && runs[5].binding==std::dynamic_extent,"SCEN part correspondence");
    std::vector<unsigned> scratch;
    using Output=std::vector<std::tuple<std::size_t,std::size_t,unsigned>>;
    unsigned decisions=0;
    for(unsigned frame=0;frame<256;++frame) {
        const auto section=frame%3?3u:2u;
        const std::array slots{10u+frame,frame%2?~0u:20u+frame,30u+frame,40u+frame,50u+frame};
        auto draw=[&](bool reference) {
            std::vector<unsigned> evaluated;
            const SceneryViewBindings bindings(scratch,parts,section,[&](const Part& part) {
                ++decisions;evaluated.push_back(part.material);return slots.at(part.material);
            },reference);
            Output result;
            for(const auto& run:runs)if(run.section==section) {
                const auto material=bindings.material(run);
                if(material!=~0u)result.emplace_back(run.first,run.count,material);
            }
            return std::pair{evaluated,result};
        };
        const auto current=draw(reference_view_section_bindings());
        check(current==draw(!reference_view_section_bindings()),"changed SCEN selections or evaluation order");
        if(section==3) {
            check(current.first==std::vector<unsigned>{1,2,4},"skipped duplicate or selected another section");
            const Output expected=frame%2?Output{{9,3,slots[2]}}:
                Output{{0,3,slots[1]},{9,3,slots[2]},{12,3,slots[1]}};
            check(current.second==expected,"first binding, rejected slot or disjoint run order changed");
        } else check(current.second==Output{{3,6,slots[0]},{15,3,slots[3]}},"stale view material");
    }
    for(bool reference:{false,true}) {
        std::vector<unsigned> evaluated;
        try {
            const SceneryViewBindings missing(scratch,parts,3,[&](const Part& part) {
                evaluated.push_back(part.material);
                return std::array{20u,21u,22u}.at(part.material);
            },reference);
            throw std::runtime_error("duplicate with missing shader slot was silently accepted");
        } catch(const std::out_of_range&) {}
        check(evaluated==std::vector<unsigned>{1,2,4},"missing resource changed evaluation prefix");
        const SceneryViewBindings retry(scratch,parts,3,[](const Part& part){return 90u+part.material;},reference);
        check(retry.material(runs.front())==91u,"failed view left stale bindings on retry");
        try { (void)retry.material(runs[1]);throw std::runtime_error("read slot from unselected section"); }
        catch(const FormatError&) {}
        const SceneryViewBindings absent(scratch,parts,1,[](const Part&){return 10u;},reference);
        try { (void)absent.material(runs[5]);throw std::runtime_error("missing SCEN part was silently accepted"); }
        catch(const FormatError&) {}
    }
    // Replacing a bank must clear an old index even when the part disappears.
    SceneryViewBindings::index(std::span(parts).first(1),runs);
    check(runs[0].binding==std::dynamic_extent && runs[1].binding==0,"stale rebuilt part index");
    std::cout<<decisions<<" SCEN shader decisions matched\n";
}

void lighting() {
    struct Slot {unsigned material;bool prt;};
    struct Choice {unsigned material;bool ordinary;};
    unsigned checks=0;
    for(unsigned base:{0u,35u,1035u}) {
        const std::array slots{Slot{base,true},Slot{base+1,false},Slot{base+2,true},Slot{base+3,false}};
        const std::array choices{Choice{base+1,true},Choice{base,false},Choice{base+3,true},Choice{base+2,false}};
        for(unsigned mask=0;mask<16;++mask) {
            bool ordinary=false,prt=false,scanned=false;
            for(unsigned i=0;i<choices.size();++i)if(mask&(1u<<i)) {
                const auto c=choices[i];
                ordinary|=c.ordinary;
                prt|=view_section_uses_prt(c.ordinary,c.material,slots);
                scanned|=view_section_uses_prt(c.ordinary,c.material,slots,!reference_view_section_bindings());
                ++checks;
            }
            check(prt==scanned && ordinary==bool(mask&5) && prt==bool(mask&10),"current PRT shader LOD or rebase changed");
        }
    }
    std::cout<<checks<<" material classifications matched\n";
}
}
int main() {
    try { scenery();lighting(); }
    catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
