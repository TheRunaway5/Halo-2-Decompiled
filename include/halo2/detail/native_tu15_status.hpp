#pragma once

#include "halo2/detail/native_process_startup.hpp"

namespace halo2::native_tu15_status {

template<class State>
struct Conversion {
    native_process_startup::Frame<State> frame;

    static constexpr std::uint32_t customer_code = 0x20000000u;
    static constexpr std::uint32_t facility_mask = 0xffff0000u;
    static constexpr std::uint32_t win32_facility = 0x80070000u;
    static constexpr std::uint32_t ntwin32_facility = 0xc0010000u;
    static constexpr std::uint32_t range_starts = 0x80011f88u;
    static constexpr std::uint32_t range_lengths = range_starts + 4;
    static constexpr std::uint32_t range_widths = range_starts + 6;
    static constexpr std::uint32_t result_table = 0x80011988u;
    static constexpr unsigned range_count = 103;
    static constexpr unsigned range_bytes = 8;

    auto &flags() const { return frame.flags(); }

    void keep_low_status_word() {
        frame.at(0x80023676u);
        frame.result=flags().logic(frame.result&0xffffu,4);
        frame.at(0x8002367bu);
    }

    bool find_range() {
        // ESI counts the result words occupied by all earlier ranges.
        for (;;) {
            const auto next=frame.read(0x80023699u,range_starts+(frame.scratch+1u)*range_bytes);
            flags().minus(frame.result,next,4);
            frame.at(0x800236a0u);
            if(flags().cf)return true;
            frame.link=frame.read(0x800236a2u,range_widths+frame.scratch*range_bytes,2);
            frame.enabled=frame.read(0x800236aau,range_lengths+frame.scratch*range_bytes,2);
            frame.at(0x800236b2u);
            frame.link=flags().product(frame.link,frame.enabled);
            frame.at(0x800236b5u);
            frame.record=flags().plus(frame.record,frame.link,4);
            frame.at(0x800236b7u);
            frame.scratch=flags().increment(frame.scratch,4,false);
            frame.at(0x800236b8u);
            flags().minus(frame.scratch,range_count,4);
            frame.at(0x800236bbu);
            if(!flags().cf)break;
        }
        frame.at(0x800236bdu);
        return false;
    }

    bool locate_status_in_range() {
        frame.at(0x800236bfu);
        frame.scratch=flags().shift(frame.scratch,3,4);
        frame.enabled=frame.read(0x800236c2u,range_lengths+frame.scratch,2);
        frame.at(0x800236c9u);
        frame.link=frame.result;
        const auto start=frame.read(0x800236cbu,range_starts+frame.scratch);
        frame.link=flags().minus(frame.link,start,4);
        frame.at(0x800236d1u);
        flags().minus(frame.link,frame.enabled,4);
        frame.at(0x800236d3u);
        return flags().cf;
    }

    void read_mapped_status() {
        const auto width=frame.read(0x800236e8u,range_widths+frame.scratch,2);
        frame.scratch=(frame.scratch&0xffff0000u)|width;
        frame.at(0x800236efu);
        frame.result=std::uint16_t(frame.scratch);
        frame.at(0x800236f2u);
        frame.result=flags().product(frame.result,frame.link);
        frame.at(0x800236f5u);
        frame.record=flags().plus(frame.record,frame.result,4);
        frame.at(0x800236f7u);
        flags().minus(std::uint16_t(frame.scratch),1u,2);
        frame.at(0x800236fbu);
        if(flags().zf) {
            frame.result=frame.read(0x800236fdu,result_table+frame.record*2u,2);
            frame.at(0x80023705u);
            return;
        }
        frame.at(0x80023707u);
        frame.scratch=frame.record*2u;
        frame.result=frame.read(0x8002370au,result_table+frame.scratch+2u,2);
        frame.scratch=frame.read(0x80023711u,result_table+frame.scratch,2);
        frame.at(0x80023718u);
        frame.result=flags().shift(frame.result,16,4);
        frame.at(0x8002371bu);
        frame.result=flags().logic(frame.result|frame.scratch,4);
    }

    void return_unmapped_status() {
        frame.at(0x800236d5u);
        frame.scratch=frame.result;
        frame.at(0x800236d7u);
        frame.scratch=flags().logic(frame.scratch&frame.parameter,4);
        frame.at(0x800236d9u);
        flags().minus(frame.scratch,ntwin32_facility,4);
        frame.at(0x800236dfu);
        if(flags().zf)keep_low_status_word();
        else {
            frame.at(0x800236e1u);
            frame.result=317; // ERROR_MR_MID_NOT_FOUND
            frame.at(0x800236e6u);
        }
    }

    void convert() {
        frame.at(0x80023665u);
        frame.scratch=frame.result;
        frame.at(0x80023667u);
        frame.parameter=facility_mask;
        frame.at(0x8002366cu);
        frame.scratch=flags().logic(frame.scratch&frame.parameter,4);
        frame.at(0x8002366eu);
        flags().minus(frame.scratch,win32_facility,4);
        frame.at(0x80023674u);
        if(flags().zf) {
            keep_low_status_word();
            return;
        }

        frame.at(0x80023680u);
        frame.scratch=frame.result;
        frame.at(0x80023682u);
        frame.scratch=flags().logic(frame.scratch&0xf0000000u,4);
        frame.at(0x80023688u);
        flags().minus(frame.scratch,0xd0000000u,4);
        frame.at(0x8002368eu);
        if(flags().zf) {
            frame.at(0x80023690u);
            frame.result=flags().logic(frame.result&0xcfffffffu,4);
        }
        frame.at(0x80023695u);
        frame.scratch=flags().logic(0,4);
        frame.at(0x80023697u);
        frame.record=flags().logic(0,4);
        if(find_range() && locate_status_in_range())read_mapped_status();
        else return_unmapped_status();
    }

    void run() {
        frame.result=frame.read(0x80023653u,frame.stack+4u);
        frame.at(0x80023657u);
        flags().logic(frame.result&customer_code,4);
        frame.at(0x8002365cu);
        if(flags().zf) {
            frame.push(0x80023662u,frame.enabled);
            frame.push(0x80023663u,frame.record);
            frame.push(0x80023664u,frame.parameter);
            convert();
            frame.parameter=frame.pop(0x8002371du);
            frame.record=frame.pop(0x8002371eu);
            frame.enabled=frame.pop(0x8002371fu);
        }
        (void)frame.pop(0x80023720u);
        frame.stack+=4u;
    }
};

template<class State>
void convert(State &state) {
    Conversion<State>{{state}}.run();
}

} // namespace halo2::native_tu15_status
