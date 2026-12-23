#pragma once
#include "halo2/source_model_resources.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdlib>

namespace halo2::native_model_sections {
// The live owner has checked the current linked headers and excluded
// aliased operands, receiver anchors, instruction traces and observers.
// No cached address, palette, clock or page survives this selection.
struct Binding {
    static bool store(SourceRuntimeMemory& bank,std::span<const SourceRuntimeNativeWriteRange> ranges,
        std::span<const SourceModelResidentRequest> requests,std::uint32_t clock,
        SourceModelResidentSelection& output,const SourceRuntimeWriteSerial& serial,
        std::span<const void* const> inert,std::uint64_t& calls,std::uint32_t& pc) noexcept {
        static const bool reference=[] {
            const auto* p=std::getenv("HALO2_REFERENCE_MODEL_SECTION_STORES");return p && *p && *p!='0';
        }();
        if(reference || output.world.direct_memory!=&bank || ranges.size()!=3 || ranges[0].bytes!=512u*24u ||
           output.choices.empty() || output.choices.size()>16 || output.choices.size()!=output.active.size() ||
           ranges[1].address!=output.selected || ranges[1].bytes!=output.choices.size() ||
           ranges[2].address!=output.cached || ranges[2].bytes!=output.active.size() ||
           requests.size()>output.choices.size())return false;
        for(const auto& request:requests) {
            const auto offset=request.age-ranges[0].address;
            if(offset>=ranges[0].bytes || offset%24u!=0x14u)return false;
        }
        using Window=SourceRuntimeNativeWriteWindow;
        Window window(bank,ranges,serial,inert,Window::ModelSections{});
        if(!window)return false;
        // Complete every linked 130980 before the first 4C2B0 selection
        // byte. Duplicate links each have their own call and logical write.
        for(const auto& request:requests) {
            ++calls;pc=0x1309a8u;
            window.marked_store<0>(request.age,clock);
        }
        output.publish([&](auto p,auto value){window.marked_store<1>(p,value);},
                       [&](auto p,auto value){window.marked_store<2>(p,value);});
        output.window_stores=std::uint32_t(window.writes());
        return true;
    }
};
} // namespace halo2::native_model_sections
