#pragma once
#include "halo2/native_tu15_resource_busy_kernel.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace halo2::native_display_cache {
// Preflight the known 12FCB0 callback and 4057F0 query, using their shared
// native decisions. Unknown children and non-ordinary memory still go to
// the ordered source caller. No frame state is changed during this pass.
struct PageDecision {
    std::uint32_t slot,ecx,edx,clear;
    bool counted,resource,counter;
};

template<class Input>
class PageProbe {
    using Word=std::uint32_t;
    using Page=NativeTu15PageBusyPhase;
    using Resource=NativeTu15ResourceBusyPhase;
    Input& input;
    Word datum;
    PageDecision& answer;
    std::span<const PageDecision> previous;
    void require_original(Word at,Word width) {
        for (const auto& row:previous)
            if (row.clear && at<std::uint64_t(row.clear)+4u && row.clear<std::uint64_t(at)+width)
                input.valid=false;
    }
public:
    PageProbe(Input& in,Word handle,PageDecision& result,std::span<const PageDecision> prior)
        :input(in),datum(handle),answer(result),previous(prior) {}
    Word argument(Page,const NativeTu15PageBusy&) const {return datum;}
    Word read(Page phase,const NativeTu15PageBusy&,Word at,unsigned width) {
        require_original(at,width);
        const auto value=width==1 ? Word(input.template load<std::uint8_t>(at)) : input.load(at);
        if (phase==Page::array) answer.ecx=value;
        if (phase==Page::rows) answer.edx=value;
        if (phase==Page::flags || phase==Page::global_policy || phase==Page::ready)
            answer.ecx=(answer.ecx&0xffffff00u)|value;
        return value;
    }
    void prepare(Page,const NativeTu15PageBusy& page) {
        answer.resource=true;
        answer.ecx=page.record+0x14u;
    }
    void complete(Page,const NativeTu15PageBusy&) {}
    Word read(Resource phase,const NativeTu15ResourceBusy& resource,Word at) {
        require_original(at,4);
        const auto value=input.load(at);
        if (phase==Resource::initial_header) answer.edx=value&0x70000u;
        if (phase==Resource::initial_parent || phase==Resource::fence) answer.edx=value;
        if (phase==Resource::selected_header) answer.ecx=resource.resource;
        return value;
    }
    void prepare(Resource phase,const NativeTu15ResourceBusy&) {
        if (phase==Resource::save_counter) answer.counter=true;
    }
    void write(Resource,const NativeTu15ResourceBusy& resource,Word address,Word) {
        // A parent fence can be shared by two slots. It needs an ordered
        // read of the first clear. Only combine independent row fences.
        if (resource.resource!=initial_resource || !address) input.valid=false;
        answer.clear=address;
    }
    void complete(Resource,const NativeTu15ResourceBusy&) {}
    void evaluate() {
        NativeTu15PageBusy page;
        auto query=[&](Word resource,const NativeTu15PageBusy&) {
            initial_resource=resource;
            NativeTu15ResourceBusy value;
            value.resource=resource;
            return native_tu15_resource_is_busy(*this,value);
        };
        answer.counted=native_tu15_page_is_busy(*this,page,query);
    }
private:
    Word initial_resource{};
};

struct PageChecks {
    using Word=std::uint32_t;
    std::array<PageDecision,32> results;
    std::size_t count{};
    Word low=~Word{},high{};
    template<class Input> bool check(Input& input,Word slot,Word handle) {
        if (count==results.size()) return false;
        auto& decision=results[count++];
        decision={};decision.slot=slot;
        PageProbe<Input>{input,handle,decision,std::span(results).first(count-1)}.evaluate();
        if (!input.valid) return false;
        if (decision.clear) {
            if (decision.clear>0xfffffffbu) return false;
            if (decision.clear<low) low=decision.clear;
            if (decision.clear+4>high) high=decision.clear+4;
            if (high-low>4096u) return false;
        }
        return true;
    }
};
}
