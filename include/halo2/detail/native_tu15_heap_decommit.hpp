#pragma once

#include "halo2/detail/native_tu15_heap_growth.hpp"

namespace halo2::native_tu15_heap_growth {

template<class State, class Dispatch, SourcePhysicsContactImage Image>
struct DecommitFreePages {
    HeapFrame<State, Image> frame;
    Dispatch dispatch;

    static constexpr auto units_per_page = page_bytes / native_process_heap_segment::block_unit_bytes;
    static constexpr auto free_lists = native_process_heap_segment::heap_free_lists;
    static constexpr auto large_bucket_units = 0x80u;

    // The original frame reuses its three argument cells after loading them.
    auto owner_cell() const { return frame.base + 8; }
    auto block_cell() const { return frame.base + 12; }
    auto units_cell() const { return frame.base + 16; }
    auto start_cell() const { return frame.base - 4; }
    auto prefix_units() const { return frame.base - 8; }
    auto suffix_units() const { return frame.base - 12; }
    auto previous_block() const { return frame.base - 16; }
    auto suffix_bucket_units() const { return frame.base - 20; }
    auto next_block() const { return frame.base - 24; }
    auto descriptor_cell() const { return frame.base - 28; }
    auto temporary() const { return frame.base - 32; }
    auto suffix_bytes() const { return frame.base - 36; }
    auto &flags() const { return frame.flags(); }

    void call(std::uint32_t site,std::uint32_t target,std::uint32_t resume) {
        frame.call_code(site,target,resume, dispatch);
    }

    void retain_previous_header() {
        replace_low(frame.scratch,std::uint16_t(frame.read(0x2de0a9u,frame.record+block_previous_units,2)));
        frame.at(0x2de0adu);
        flags().logic(std::uint16_t(frame.scratch),2);
        frame.at(0x2de0b0u);
        if(flags().zf)return;
        frame.at(0x2de0b2u);
        flags().minus(frame.result,frame.record,4);
        frame.at(0x2de0b4u);
        if(!flags().zf)return;
        frame.at(0x2de0b6u);
        frame.scratch=std::uint16_t(frame.scratch);
        frame.at(0x2de0b9u);
        frame.scratch=flags().shift(frame.scratch,4,4);
        frame.at(0x2de0bcu);
        frame.parameter=frame.scratch;
        frame.at(0x2de0beu);
        frame.scratch=frame.record;
        frame.at(0x2de0c0u);
        frame.scratch=flags().minus(frame.scratch,frame.parameter,4);
        frame.store(0x2de0c2u,previous_block(),frame.scratch);
    }

    void select_start() {
        frame.clear_word(0x2de064u,previous_block());
        frame.push(0x2de068u,frame.record);
        frame.record=frame.read(0x2de069u,block_cell());
        frame.result=frame.read(0x2de06cu,frame.record+block_segment_index,1);
        frame.result=frame.read(0x2de070u,frame.enabled+heap_segments+frame.result*4);
        frame.store(0x2de074u,owner_cell(),frame.result);
        frame.at(0x2de077u);
        frame.result=frame.record+page_bytes-1;
        frame.at(0x2de07du);
        frame.link=~(page_bytes-1);
        frame.at(0x2de082u);
        frame.result=flags().logic(frame.result&frame.link,4);
        frame.at(0x2de084u);
        frame.scratch=frame.result;
        frame.at(0x2de086u);
        frame.scratch=flags().minus(frame.scratch,frame.record,4);
        frame.at(0x2de088u);
        frame.scratch=flags().right(frame.scratch,4,4,true);
        frame.at(0x2de08bu);
        flags().minus(std::uint16_t(frame.scratch),1,2);
        frame.push(0x2de08fu,frame.parameter);
        frame.store(0x2de090u,start_cell(),frame.result);
        frame.store(0x2de093u,prefix_units(),frame.scratch);
        frame.at(0x2de096u);
        if(flags().zf) {
            // A single unit cannot hold free-list links and a block header.
            frame.at(0x2de098u);
            frame.result=flags().plus(frame.result,page_bytes,4);
            frame.store(0x2de09du,start_cell(),frame.result);
            frame.store(0x2de0a0u,prefix_units(),units_per_page+1);
            frame.at(0x2de0a7u);
        } else retain_previous_header();
    }

    void retain_next_header() {
        frame.at(0x2de0fcu);
        flags().logic(std::uint16_t(frame.scratch),2);
        frame.at(0x2de0ffu);
        if(!flags().zf)return;
        flags().logic(frame.read(0x2de101u,frame.record+block_flags,1)&last_block_in_range,1);
        frame.at(0x2de105u);
        if(flags().zf)frame.store(0x2de107u,next_block(),frame.parameter);
    }

    bool select_extent() {
        frame.parameter=frame.read(0x2de0c5u,units_cell());
        frame.clear_word(0x2de0c8u,next_block());
        frame.at(0x2de0ccu);
        frame.parameter=flags().shift(frame.parameter,4,4);
        frame.at(0x2de0cfu);
        frame.parameter=flags().plus(frame.parameter,frame.record,4);
        frame.at(0x2de0d1u);
        frame.scratch=frame.parameter;
        frame.at(0x2de0d3u);
        frame.scratch=flags().logic(frame.scratch&frame.link,4);
        frame.store(0x2de0d5u,block_cell(),frame.scratch);
        frame.at(0x2de0d8u);
        frame.scratch=frame.parameter;
        const auto end=frame.read(0x2de0dau,block_cell());
        frame.scratch=flags().minus(frame.scratch,end,4);
        frame.at(0x2de0ddu);
        frame.scratch=flags().right(frame.scratch,4,4,true);
        frame.at(0x2de0e0u);
        flags().minus(std::uint16_t(frame.scratch),1,2);
        frame.store(0x2de0e4u,suffix_units(),frame.scratch);
        frame.at(0x2de0e7u);
        if(flags().zf) {
            const auto limit=frame.read(0x2de0e9u,block_cell());
            frame.write_at(0x2de0e9u,block_cell(),4,
                flags().minus(limit,page_bytes,4));
            frame.store(0x2de0f0u,suffix_units(),units_per_page+1);
            frame.scratch=frame.read(0x2de0f7u,suffix_units());
            frame.at(0x2de0fau);
        } else retain_next_header();
        frame.at(0x2de10au);
        frame.scratch=std::uint16_t(frame.scratch);
        frame.store(0x2de10du,suffix_bucket_units(),frame.scratch);
        frame.at(0x2de110u);
        frame.scratch=flags().shift(frame.scratch,4,4);
        frame.at(0x2de113u);
        frame.parameter=flags().minus(frame.parameter,frame.scratch,4);
        flags().minus(frame.read(0x2de115u,block_cell()),frame.result,4);
        frame.store(0x2de118u,suffix_bytes(),frame.scratch);
        frame.at(0x2de11bu);
        if(!flags().cf && !flags().zf) {
            const auto limit=frame.read(0x2de11du,block_cell());
            frame.write_at(0x2de11du,block_cell(),4,
                flags().minus(limit,frame.result,4));
            frame.at(0x2de120u);
        } else frame.clear_word(0x2de122u,block_cell());
        flags().minus(frame.read(0x2de126u,block_cell()),0,4);
        frame.at(0x2de12au);
        return !flags().zf;
    }

    bool discard_pages() {
        frame.forward(0x2de130u,owner_cell());
        call(0x2de133u,0x2dd193u,0x2de138u);
        frame.at(0x2de138u);
        flags().logic(frame.result,4);
        frame.store(0x2de13au,descriptor_cell(),frame.result);
        frame.at(0x2de13du);
        if(flags().zf)return false;

        frame.push(0x2de143u,0x4000u);
        frame.at(0x2de148u);
        frame.result=block_cell();
        frame.push(0x2de14bu,frame.result);
        frame.at(0x2de14cu);
        frame.result=start_cell();
        frame.push(0x2de14fu,frame.result);
        frame.call_pointer(0x2de150u, frame.address(release_import),0x2de156u, dispatch);

        frame.forward(0x2de156u,descriptor_cell());
        frame.store(0x2de159u,temporary(),frame.result);
        frame.forward(0x2de15cu,owner_cell());
        call(0x2de15fu,0x2dd2b3u,0x2de164u);
        flags().minus(frame.read(0x2de164u,temporary()),0,4);
        frame.at(0x2de168u);
        if(flags().sf!=flags().of)return false;

        frame.forward(0x2de16eu,block_cell());
        frame.forward(0x2de171u,start_cell());
        frame.forward(0x2de174u,owner_cell());
        call(0x2de177u,0x2dd2d4u,0x2de17cu);
        frame.result=frame.read(0x2de17cu,block_cell());
        frame.link=frame.read(0x2de17fu,owner_cell());
        frame.scratch=frame.read(0x2de182u,prefix_units());
        frame.at(0x2de185u);
        frame.result=flags().right(frame.result,12,4,false);
        const auto pages=frame.read(0x2de188u,frame.link+segment_uncommitted_pages);
        frame.write_at(0x2de188u,frame.link+segment_uncommitted_pages,4,
            flags().plus(pages,frame.result,4));
        return true;
    }

    void insert_prefix() {
        frame.at(0x2de194u);
        frame.result=std::uint16_t(frame.scratch);
        frame.store(0x2de197u,frame.record+block_flags,last_block_in_range,1);
        frame.store(0x2de19bu,frame.record,std::uint16_t(frame.scratch),2);
        const auto free=frame.read(0x2de19eu,frame.enabled+heap_free_units);
        frame.write_at(0x2de19eu,frame.enabled+heap_free_units,4,
            flags().plus(free,frame.result,4));
        frame.store(0x2de1a1u,frame.link+segment_last_block,frame.record);
        const auto flags_byte=frame.read(0x2de1a4u,frame.record+block_flags,1);
        frame.write_at(0x2de1a4u,frame.record+block_flags,1,
            flags().logic(flags_byte&0xf8u,1));
        frame.at(0x2de1a8u);
        flags().minus(std::uint16_t(frame.scratch),large_bucket_units,2);
        frame.at(0x2de1adu);
        if(flags().cf)select_prefix_bucket();
        else find_prefix_position();
        frame.scratch=frame.read(0x2de205u,frame.result+4);
        frame.store(0x2de208u,units_cell(),frame.scratch);
        frame.at(0x2de20bu);
        frame.scratch=frame.record+block_links;
        frame.store(0x2de20eu,frame.scratch,frame.result);
        frame.store(0x2de210u,owner_cell(),frame.scratch);
        frame.scratch=frame.read(0x2de213u,units_cell());
        frame.store(0x2de216u,frame.record+block_links+4,frame.scratch);
        frame.record=frame.read(0x2de219u,owner_cell());
        frame.store(0x2de21cu,frame.scratch,frame.record);
        frame.store(0x2de21eu,frame.result+4,frame.record);
        frame.at(0x2de221u);
    }

    void select_prefix_bucket() {
        frame.at(0x2de1afu);
        frame.result=frame.enabled+free_lists+frame.result*8;
        flags().minus(frame.read(0x2de1b6u,frame.result),frame.result,4);
        frame.store(0x2de1b8u,owner_cell(),frame.result);
        frame.at(0x2de1bbu);
        if(!flags().zf)return;
        frame.scratch=frame.read(0x2de1bdu,frame.record,2);
        frame.at(0x2de1c0u);
        frame.result=frame.scratch;
        frame.at(0x2de1c2u);
        frame.result=flags().right(frame.result,3,4,false);
        frame.at(0x2de1c5u);
        frame.result+=frame.enabled+heap_bucket_bitmap;
        frame.store(0x2de1ccu,temporary(),frame.result);
        frame.at(0x2de1cfu);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2de1d2u);
        replace_low(frame.result,std::uint8_t(1));
        frame.at(0x2de1d4u);
        replace_low(frame.result,std::uint8_t(flags().shift(std::uint8_t(frame.result),std::uint8_t(frame.scratch),1)));
        frame.at(0x2de1d6u);
        replace_low(frame.scratch,std::uint8_t(frame.result));
        frame.result=frame.read(0x2de1d8u,temporary());
        const auto bitmap=frame.read(0x2de1dbu,frame.result,1);
        frame.write_at(0x2de1dbu,frame.result,1,
            flags().logic(bitmap|std::uint8_t(frame.scratch),1));
        frame.at(0x2de1ddu);
        frame.result=frame.read(0x2de202u,owner_cell());
    }

    void find_prefix_position() {
        frame.at(0x2de1dfu);
        frame.scratch=frame.enabled+free_lists;
        frame.result=frame.read(0x2de1e5u,frame.scratch);
        frame.at(0x2de1e7u);
        for(;;) {
            frame.at(0x2de1fbu);
            flags().minus(frame.scratch,frame.result,4);
            frame.at(0x2de1fdu);
            if(flags().zf)break;
            replace_low(frame.scratch,std::uint16_t(frame.read(0x2de1e9u,prefix_units(),2)));
            flags().minus(std::uint16_t(frame.scratch),frame.read(0x2de1edu,frame.result-block_links,2),2);
            frame.at(0x2de1f1u);
            if(flags().cf || flags().zf)break;
            frame.result=frame.read(0x2de1f3u,frame.result);
            frame.at(0x2de1f5u);
            frame.scratch=frame.enabled+free_lists;
        }
        frame.store(0x2de1ffu,owner_cell(),frame.result);
        frame.result=frame.read(0x2de202u,owner_cell());
    }

    void mark_previous_boundary() {
        frame.result=frame.read(0x2de223u,previous_block());
        frame.at(0x2de226u);
        flags().logic(frame.result,4);
        frame.at(0x2de228u);
        if(!flags().zf) {
            const auto previous=frame.read(0x2de22au,frame.result+block_flags,1);
            frame.write_at(0x2de22au,frame.result+block_flags,1,
                flags().logic(previous|last_block_in_range,1));
            frame.at(0x2de22eu);
        } else {
            frame.result=frame.read(0x2de230u,frame.link+segment_last_block);
            frame.scratch=frame.read(0x2de233u,start_cell());
            frame.at(0x2de236u);
            flags().minus(frame.result,frame.scratch,4);
            frame.at(0x2de238u);
            if(flags().cf)return;
            frame.record=frame.read(0x2de23au,block_cell());
            frame.at(0x2de23du);
            frame.record=flags().plus(frame.record,frame.scratch,4);
            frame.at(0x2de23fu);
            flags().minus(frame.result,frame.record,4);
            frame.at(0x2de241u);
            if(!flags().cf)return;
            frame.result=frame.read(0x2de243u,frame.link+segment_first_block);
        }
        frame.store(0x2de246u,frame.link+segment_last_block,frame.result);
    }

    void insert_suffix() {
        (void)frame.read(0x2de251u,frame.parameter+block_previous_units,2);
        frame.write_at(0x2de251u,frame.parameter+block_previous_units,2,
            flags().logic(0,2));
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2de256u,frame.link+block_segment_index,1)));
        frame.store(0x2de259u,frame.parameter+block_segment_index,std::uint8_t(frame.scratch),1);
        frame.scratch=frame.read(0x2de25cu,suffix_bytes());
        frame.store(0x2de25fu,frame.parameter+block_flags,0,1);
        frame.store(0x2de263u,frame.parameter,std::uint16_t(frame.result),2);
        frame.store(0x2de266u,frame.parameter+frame.scratch+block_previous_units,std::uint16_t(frame.result),2);
        const auto suffix_flags=frame.read(0x2de26bu,frame.parameter+block_flags,1);
        frame.write_at(0x2de26bu,frame.parameter+block_flags,1,
            flags().logic(suffix_flags&0xf8u,1));
        frame.at(0x2de26fu);
        flags().minus(std::uint16_t(frame.result),large_bucket_units,2);
        frame.at(0x2de273u);
        if(flags().cf)select_suffix_bucket();
        else find_suffix_position();
        frame.scratch=frame.read(0x2de2b3u,frame.record+4);
        frame.at(0x2de2b6u);
        frame.result=frame.parameter+block_links;
        frame.store(0x2de2b9u,frame.result,frame.record);
        frame.store(0x2de2bbu,frame.parameter+block_links+4,frame.scratch);
        frame.store(0x2de2beu,frame.scratch,frame.result);
        frame.store(0x2de2c0u,frame.record+4,frame.result);
        frame.result=frame.read(0x2de2c3u,suffix_bucket_units());
        const auto free=frame.read(0x2de2c6u,frame.enabled+heap_free_units);
        frame.write_at(0x2de2c6u,frame.enabled+heap_free_units,4,
            flags().plus(free,frame.result,4));
        frame.at(0x2de2c9u);
    }

    void select_suffix_bucket() {
        frame.result=frame.read(0x2de275u,suffix_bucket_units());
        frame.at(0x2de278u);
        frame.record=frame.enabled+free_lists+frame.result*8;
        flags().minus(frame.read(0x2de27fu,frame.record),frame.record,4);
        frame.at(0x2de281u);
        if(!flags().zf)return;
        frame.scratch=frame.read(0x2de283u,frame.parameter,2);
        frame.at(0x2de286u);
        frame.result=frame.scratch;
        frame.at(0x2de288u);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2de28bu);
        replace_low(frame.link,std::uint8_t(1));
        frame.at(0x2de28du);
        frame.result=flags().right(frame.result,3,4,false);
        frame.at(0x2de290u);
        replace_low(frame.link,std::uint8_t(flags().shift(std::uint8_t(frame.link),std::uint8_t(frame.scratch),1)));
        frame.at(0x2de292u);
        frame.result+=frame.enabled+heap_bucket_bitmap;
        const auto bitmap=frame.read(0x2de299u,frame.result,1);
        frame.write_at(0x2de299u,frame.result,1,
            flags().logic(bitmap|std::uint8_t(frame.link),1));
        frame.at(0x2de29bu);
    }

    void find_suffix_position() {
        frame.at(0x2de29du);
        frame.scratch=frame.enabled+free_lists;
        frame.record=frame.read(0x2de2a3u,frame.scratch);
        frame.at(0x2de2a5u);
        for(;;) {
            frame.at(0x2de2afu);
            flags().minus(frame.scratch,frame.record,4);
            frame.at(0x2de2b1u);
            if(flags().zf)break;
            flags().minus(std::uint16_t(frame.result),frame.read(0x2de2a7u,frame.record-block_links,2),2);
            frame.at(0x2de2abu);
            if(flags().cf || flags().zf)break;
            frame.record=frame.read(0x2de2adu,frame.record);
        }
    }

    void publish_fragments() {
        frame.at(0x2de18bu);
        flags().logic(std::uint16_t(frame.scratch),2);
        frame.at(0x2de18eu);
        if(flags().zf)mark_previous_boundary();
        else insert_prefix();
        frame.result=frame.read(0x2de249u,suffix_units());
        frame.at(0x2de24cu);
        flags().logic(std::uint16_t(frame.result),2);
        frame.at(0x2de24fu);
        if(!flags().zf) {
            insert_suffix();
            return;
        }
        frame.result=frame.read(0x2de2cbu,next_block());
        frame.at(0x2de2ceu);
        flags().logic(frame.result,4);
        frame.at(0x2de2d0u);
        if(flags().zf)return;
        (void)frame.read(0x2de2d2u,frame.result+block_previous_units,2);
        frame.write_at(0x2de2d2u,frame.result+block_previous_units,2,
            flags().logic(0,2));
        frame.at(0x2de2d7u);
    }

    void run() {
        frame.reserve(0x2de040u,0x2de041u,0x2de043u,0x24);
        frame.push(0x2de046u,frame.enabled);
        frame.enabled=frame.read(0x2de047u,owner_cell());
        flags().minus(frame.read(0x2de04au,frame.enabled+heap_commit_callback),0,4);
        frame.at(0x2de051u);
        if(!flags().zf) {
            frame.forward(0x2de053u,units_cell());
            frame.forward(0x2de056u,block_cell());
            frame.push(0x2de059u,frame.enabled);
            call(0x2de05au,0x2dd7c9u,0x2de05fu);
            frame.at(0x2de05fu);
        } else {
            select_start();
            if(select_extent() && discard_pages())publish_fragments();
            else {
                frame.forward(0x2de2d9u,units_cell());
                frame.push(0x2de2dcu,frame.record);
                frame.push(0x2de2ddu,frame.enabled);
                call(0x2de2deu,0x2dd7c9u,0x2de2e3u);
            }
            frame.parameter=frame.pop(0x2de2e3u);
            frame.record=frame.pop(0x2de2e4u);
        }
        frame.enabled=frame.pop(0x2de2e5u);
        frame.leave(0x2de2e6u);
        (void)frame.pop(0x2de2e7u);
        frame.stack+=12;
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void decommit_free_pages(State &state,Dispatch dispatch) {
    DecommitFreePages<State, Dispatch, Image>{HeapFrame<State, Image>{state}, dispatch}.run();
}

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void leave_free_heap_lock(State &state,Dispatch dispatch) {
    HeapFrame<State, Image> frame{state};
    frame.flags().minus(frame.read(0x2df06au,frame.base-25,1),0,1);
    frame.at(0x2df06eu);
    if(!frame.flags().zf) {
        constexpr auto heap_lock=0x580u;
        constexpr auto leave_lock_import=0x41b67cu;
        frame.forward(0x2df070u,frame.enabled+heap_lock);
        frame.call_pointer(0x2df076u, frame.address(leave_lock_import),0x2df07cu, dispatch);
    }
    (void)frame.pop(0x2df07cu);
}

} // namespace halo2::native_tu15_heap_growth
