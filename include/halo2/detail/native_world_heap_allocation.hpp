#pragma once

#include "halo2/detail/native_process_heap_segment.hpp"

namespace halo2::native_world_heap_allocation {

using native_process_heap_segment::block_flags;
using native_process_heap_segment::block_links;
using native_process_heap_segment::block_previous_units;
using native_process_heap_segment::block_segment_index;
using native_process_heap_segment::heap_bucket_bitmap;
using native_process_heap_segment::heap_free_lists;
using native_process_heap_segment::heap_free_units;
using native_process_heap_segment::heap_segments;
using native_process_heap_segment::last_block_in_range;
using native_process_heap_segment::maximum_block_units;
using native_process_heap_segment::replace_low;
using native_process_startup::Frame;
using physics_step_detail::w;

inline constexpr std::uint32_t title_update_observation_offset = 0x3ab0u;

template<std::uint32_t ObservationOffset,class State,class Resolve,class Dispatch>
struct Allocation {
    Frame<State,ObservationOffset> frame;
    Resolve resolve;
    Dispatch dispatch;

    static constexpr auto heap_flags = 0x18u;
    static constexpr auto heap_lock = 0x580u;
    static constexpr auto enter_lock_import = 0x417be0u;
    static constexpr auto leave_lock_import = 0x417bdcu;
    static constexpr auto virtual_threshold = 0x1cu;
    static constexpr auto virtual_list = 0x58u;
    static constexpr auto virtual_allocate_import = 0x417c34u;
    static constexpr auto raise_import = 0x417bf8u;
    static constexpr auto too_large = 0xc0000023u;
    static constexpr auto no_memory = 0xc0000017u;

    auto &flags() const { return frame.flags(); }
    auto heap_argument() const { return frame.base+8; }
    auto flags_argument() const { return frame.base+12; }
    auto bytes_argument() const { return frame.base+16; }
    auto exception_level() const { return frame.base-4; }
    auto lock_entered() const { return frame.base-26; }
    auto original_block_flags() const { return frame.base-25; }
    auto extent() const { return frame.base-32; }
    auto units() const { return frame.base-40; }
    auto list_head() const { return frame.base-44; }
    auto selected_block() const { return frame.base-52; }
    auto virtual_base() const { return frame.base-36; }
    auto block() const { return frame.base-56; }
    auto remainder_units() const { return frame.base-104; }
    auto payload() const { return frame.base-60; }
    auto report() const { return frame.base-92; }
    auto exception_record() const { return frame.base-0x190; }

    void call(std::uint32_t site,std::uint32_t target,std::uint32_t resume) {
        frame.push(site,resolve(resume));
        dispatch(frame.state,resolve(target),site);
    }

    // Observation sites follow the chosen image. Required owners still
    // receive the canonical callsite and the chosen-image return operand.
    void call_cell(std::uint32_t site,std::uint32_t cell,std::uint32_t resume) {
        const auto target=frame.read(site,cell);
        frame.state.push(frame.observation_site(site),resolve(resume));
        dispatch(frame.state,target,site);
    }

    void store_arithmetic(std::uint32_t site,std::uint32_t address,std::uint32_t value,bool add) {
        const auto previous=frame.read(site,address);
        w(frame.state.memory,frame.state.observe,frame.observation_site(site),address,4,
            add?flags().plus(previous,value,4):flags().minus(previous,value,4));
    }

    void prepare() {
        frame.push(0x2dac5eu,0x180u);
        frame.push(0x2dac63u,resolve(0x4181a0u));
        call(0x2dac68u,0x326b74u,0x2dac6du);
        frame.record=frame.read(0x2dac6du,heap_argument());
        frame.at(0x2dac70u);
        frame.enabled=frame.record;
        frame.store(0x2dac72u,frame.base-136,frame.enabled);
        frame.store(0x2dac78u,lock_entered(),0,1);
        frame.scratch=frame.read(0x2dac7cu,flags_argument());
        const auto configured=frame.read(0x2dac7fu,frame.record+heap_flags);
        frame.scratch=flags().logic(frame.scratch|configured,4);
        frame.store(0x2dac82u,flags_argument(),frame.scratch);
        frame.result=frame.read(0x2dac85u,bytes_argument());
        frame.at(0x2dac88u);
        flags().logic(frame.result,4);
        frame.at(0x2dac8au);
        if(flags().zf) {
            frame.at(0x2dac8cu);
            frame.result=flags().increment(frame.result,4,false);
        }
        frame.at(0x2dac8du);
        frame.result=flags().plus(frame.result,0x1fu,4);
        frame.at(0x2dac90u);
        frame.result=flags().logic(frame.result&0xfffffff0u,4);
        frame.store(0x2dac93u,extent(),frame.result);
        frame.at(0x2dac96u);
        frame.parameter=frame.result;
        frame.at(0x2dac98u);
        frame.parameter=flags().right(frame.parameter,4,4,false);
        frame.store(0x2dac9bu,units(),frame.parameter);
        frame.clear_word(0x2dac9eu,exception_level());
        frame.at(0x2daca2u);
        flags().logic(frame.scratch&1u,1);
        frame.at(0x2daca5u);
        if(!flags().zf)return;
        frame.forward(0x2daca7u,frame.record+heap_lock);
        call_cell(0x2dacadu,resolve(enter_lock_import),0x2dacb3u);
        frame.store(0x2dacb3u,lock_entered(),1,1);
    }

    void clear_empty_bucket_bit() {
        frame.scratch=frame.read(0x2dacffu,frame.result,2);
        frame.at(0x2dad02u);
        frame.parameter=frame.scratch;
        frame.at(0x2dad04u);
        frame.parameter=flags().right(frame.parameter,3,4,false);
        frame.store(0x2dad07u,frame.base-144,frame.parameter);
        frame.at(0x2dad0du);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2dad10u);
        frame.parameter=flags().logic(0,4);
        frame.at(0x2dad12u);
        frame.parameter=flags().increment(frame.parameter,4,false);
        frame.at(0x2dad13u);
        frame.parameter=flags().shift(frame.parameter,std::uint8_t(frame.scratch),4);
        frame.store(0x2dad15u,frame.base-240,frame.parameter);
        frame.scratch=frame.read(0x2dad1bu,frame.base-144);
        frame.at(0x2dad21u);
        frame.scratch+=frame.record+heap_bucket_bitmap;
        frame.store(0x2dad28u,frame.base-76,frame.scratch);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2dad2bu,frame.scratch,1)));
        frame.at(0x2dad2eu);
        frame.scratch=flags().logic(frame.scratch^frame.parameter,4);
        frame.parameter=frame.read(0x2dad30u,frame.base-76);
        frame.store(0x2dad33u,frame.parameter,std::uint8_t(frame.scratch),1);
    }

    bool take_exact_block() {
        frame.at(0x2dacc3u);
        frame.result=frame.record+heap_free_lists+frame.parameter*8;
        frame.store(0x2daccau,list_head(),frame.result);
        flags().minus(frame.read(0x2daccdu,frame.result),frame.result,4);
        frame.at(0x2daccfu);
        if(flags().zf)return false;

        frame.result=frame.read(0x2dacd5u,frame.result+4u);
        frame.at(0x2dacd8u);
        frame.result=flags().minus(frame.result,block_links,4);
        frame.store(0x2dacdbu,selected_block(),frame.result);
        replace_low(frame.link,std::uint8_t(frame.read(0x2dacdeu,frame.result+block_flags,1)));
        frame.store(0x2dace1u,original_block_flags(),std::uint8_t(frame.link),1);
        frame.scratch=frame.read(0x2dace4u,frame.result+block_links);
        frame.store(0x2dace7u,frame.base-288,frame.scratch);
        frame.parameter=frame.read(0x2dacedu,frame.result+block_links+4);
        frame.store(0x2dacf0u,frame.base-316,frame.parameter);
        frame.store(0x2dacf6u,frame.parameter,frame.scratch);
        frame.store(0x2dacf8u,frame.scratch+4,frame.parameter);
        frame.at(0x2dacfbu);
        flags().minus(frame.scratch,frame.parameter,4);
        frame.at(0x2dacfdu);
        if(flags().zf)clear_empty_bucket_bit();
        frame.scratch=frame.read(0x2dad35u,units());
        store_arithmetic(0x2dad38u,frame.record+heap_free_units,frame.scratch,false);
        frame.store(0x2dad3bu,block(),frame.result);
        frame.at(0x2dad3eu);
        frame.link=flags().logic(frame.link&last_block_in_range,4);
        frame.at(0x2dad41u);
        replace_low(frame.link,std::uint8_t(flags().logic(std::uint8_t(frame.link)|1u,1)));
        frame.store(0x2dad44u,frame.result+block_flags,std::uint8_t(frame.link),1);
        frame.scratch=frame.read(0x2dad47u,extent());
        const auto requested=frame.read(0x2dad4au,bytes_argument());
        frame.scratch=flags().minus(frame.scratch,requested,4);
        frame.store(0x2dad4du,frame.result+6u,std::uint8_t(frame.scratch),1);
        frame.store(0x2dad50u,frame.result+7u,0,1);
        frame.at(0x2dad54u);
        return true;
    }

    bool find_bitmap_group() {
        constexpr std::uint32_t match_sites[]{0x2dad9au,0x2dadb1u,0x2dadc8u,0x2daddfu};
        constexpr std::uint32_t move_sites[]{0x2dada6u,0x2dadbdu,0x2dadd4u};
        constexpr std::uint32_t group_checks[]{0x2dad87u,0x2dad8cu,0x2dad8fu,0x2dad92u};
        constexpr std::uint32_t group_branches[]{0x2dad8au,0x2dad8du,0x2dad90u,0x2dad93u};
        constexpr auto bitmap_word_stride = 4u;
        constexpr auto bins_per_word = 32u;
        constexpr auto bitmap_cursor = 48u;
        constexpr auto bitmap_word = 64u;

        frame.scratch=frame.read(0x2dad59u,units());
        frame.at(0x2dad5cu);
        frame.link=frame.scratch;
        frame.at(0x2dad5eu);
        frame.link=flags().right(frame.link,5,4,false);
        frame.store(0x2dad61u,frame.base-160,frame.link);
        frame.at(0x2dad67u);
        frame.parameter=frame.record+heap_bucket_bitmap+frame.link*bitmap_word_stride;
        frame.store(0x2dad6eu,frame.base-bitmap_cursor,frame.parameter);

        // The exact bucket is empty. Retain the requested bit in the original
        // mask, then scan higher buckets and successive 32-bucket groups.
        frame.at(0x2dad71u);
        frame.scratch=flags().logic(frame.scratch&(bins_per_word-1),4);
        frame.at(0x2dad74u);
        frame.result=flags().logic(0,4);
        frame.at(0x2dad76u);
        frame.result=flags().increment(frame.result,4,false);
        frame.at(0x2dad77u);
        frame.result=flags().shift(frame.result,std::uint8_t(frame.scratch),4);
        frame.at(0x2dad79u);
        frame.result=flags().increment(frame.result,4,true);
        frame.at(0x2dad7au);
        frame.result=~frame.result;
        const auto active=frame.read(0x2dad7cu,frame.parameter);
        frame.result=flags().logic(frame.result&active,4);
        frame.store(0x2dad7eu,frame.base-bitmap_word,frame.result);
        frame.at(0x2dad81u);
        frame.parameter=flags().plus(frame.parameter,bitmap_word_stride,4);
        frame.store(0x2dad84u,frame.base-bitmap_cursor,frame.parameter);

        unsigned group=0;
        for(;group<4;++group) {
            frame.at(group_checks[group]);
            frame.link=group==0?flags().minus(frame.link,0,4):flags().increment(frame.link,4,true);
            frame.at(group_branches[group]);
            if(flags().zf)break;
        }
        if(group==4) {
            frame.at(0x2dad95u);
            return false;
        }

        for(;group<4;++group) {
            const auto match=match_sites[group];
            frame.at(match);
            flags().logic(frame.result,4);
            frame.at(match+2u);
            if(!flags().zf) {
                frame.at(match+4u);
                frame.parameter=frame.record+heap_free_lists+group*bins_per_word*8u;
                if(group<3)frame.at(match+10u);
                return true;
            }
            if(group==3)return false;
            const auto move=move_sites[group];
            frame.result=frame.read(move,frame.parameter);
            frame.store(move+2u,frame.base-bitmap_word,frame.result);
            frame.at(move+5u);
            frame.parameter=flags().plus(frame.parameter,bitmap_word_stride,4);
            frame.store(move+8u,frame.base-bitmap_cursor,frame.parameter);
        }
        return false;
    }

    void clear_selected_bitmap_bit() {
        frame.scratch=frame.read(0x2dae24u,frame.result,2);
        frame.at(0x2dae27u);
        frame.link=frame.scratch;
        frame.at(0x2dae29u);
        frame.link=flags().right(frame.link,3,4,false);
        frame.store(0x2dae2cu,frame.base-248,frame.link);
        frame.at(0x2dae32u);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2dae35u);
        frame.parameter=flags().logic(0,4);
        frame.at(0x2dae37u);
        frame.parameter=flags().increment(frame.parameter,4,false);
        frame.at(0x2dae38u);
        frame.parameter=flags().shift(frame.parameter,std::uint8_t(frame.scratch),4);
        frame.store(0x2dae3au,frame.base-176,frame.parameter);
        frame.at(0x2dae40u);
        frame.record+=frame.link+heap_bucket_bitmap;
        frame.at(0x2dae47u);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2dae49u,frame.record,1)));
        frame.at(0x2dae4bu);
        frame.scratch=flags().logic(frame.scratch^frame.parameter,4);
        frame.store(0x2dae4du,frame.record,std::uint8_t(frame.scratch),1);
        frame.at(0x2dae4fu);
    }

    void take_bitmap_block() {
        frame.store(0x2dade9u,list_head(),frame.parameter);
        frame.at(0x2dadecu);
        frame.scratch=frame.result;
        call(0x2dadeeu,0x2dd1d0u,0x2dadf3u);
        frame.at(0x2dadf3u);
        frame.result=std::uint32_t(std::int8_t(frame.result));
        frame.at(0x2dadf6u);
        frame.result=frame.parameter+frame.result*8u;
        frame.store(0x2dadf9u,list_head(),frame.result);
        frame.result=frame.read(0x2dadfcu,frame.result+4u);
        frame.at(0x2dadffu);
        frame.result=flags().minus(frame.result,block_links,4);
        frame.store(0x2dae02u,selected_block(),frame.result);
        frame.scratch=frame.read(0x2dae05u,frame.result+block_links);
        frame.store(0x2dae08u,frame.base-304,frame.scratch);
        frame.link=frame.read(0x2dae0eu,frame.result+block_links+4u);
        frame.store(0x2dae11u,frame.base-168,frame.link);
        frame.store(0x2dae17u,frame.link,frame.scratch);
        frame.store(0x2dae19u,frame.scratch+4u,frame.link);
        frame.at(0x2dae1cu);
        flags().minus(frame.scratch,frame.link,4);
        frame.at(0x2dae1eu);
        if(flags().zf)clear_selected_bitmap_bit();
    }

    bool find_sorted_block() {
        const auto node_cursor=frame.base-68;
        frame.at(0x2dae5du);
        frame.link=frame.record+heap_free_lists;
        frame.store(0x2dae63u,list_head(),frame.link);
        frame.result=frame.read(0x2dae66u,frame.link+4u);
        frame.store(0x2dae69u,node_cursor,frame.result);
        frame.at(0x2dae6cu);
        flags().minus(frame.link,frame.result,4);
        frame.at(0x2dae6eu);
        if(flags().zf)return false;

        // The list is sorted by size. A short tail rules out every block.
        frame.at(0x2dae70u);
        frame.result=flags().plus(frame.result,0u-block_links,4);
        frame.store(0x2dae73u,selected_block(),frame.result);
        frame.result=frame.read(0x2dae76u,frame.result,2);
        flags().minus(frame.result,frame.read(0x2dae79u,units()),4);
        frame.at(0x2dae7cu);
        if(flags().cf)return false;

        frame.scratch=frame.read(0x2dae7eu,frame.link);
        for(;;) {
            frame.store(0x2dae80u,node_cursor,frame.scratch);
            frame.at(0x2dae83u);
            flags().minus(frame.link,frame.scratch,4);
            frame.at(0x2dae85u);
            if(flags().zf)return false;
            frame.at(0x2dae87u);
            frame.result=frame.scratch-block_links;
            frame.store(0x2dae8au,selected_block(),frame.result);
            frame.record=frame.read(0x2dae8du,frame.result,2);
            flags().minus(frame.record,frame.read(0x2dae90u,units()),4);
            frame.at(0x2dae93u);
            if(!flags().cf)break;
            frame.scratch=frame.read(0x2daea9u,frame.scratch);
            frame.at(0x2daeabu);
        }
        frame.scratch=frame.read(0x2dae95u,frame.result+block_links);
        frame.store(0x2dae98u,frame.base-148,frame.scratch);
        frame.link=frame.read(0x2dae9eu,frame.result+block_links+4u);
        frame.store(0x2daea1u,frame.base-184,frame.link);
        frame.at(0x2daea7u);
        return true;
    }

    bool extend_segment() {
        frame.forward(0x2daeadu,extent());
        frame.push(0x2daeb0u,frame.enabled);
        call(0x2daeb1u,0x2da409u,0x2daeb6u);
        frame.store(0x2daeb6u,selected_block(),frame.result);
        frame.at(0x2daeb9u);
        flags().logic(frame.result,4);
        frame.at(0x2daebbu);
        if(flags().zf)return false;
        frame.scratch=frame.read(0x2daec1u,frame.result+block_links);
        frame.store(0x2daec4u,frame.base-256,frame.scratch);
        frame.link=frame.read(0x2daecau,frame.result+block_links+4u);
        frame.store(0x2daecdu,frame.base-192,frame.link);
        return true;
    }

    bool take_sorted_block() {
        if(!find_sorted_block() && !extend_segment())return false;
        frame.store(0x2daed3u,frame.link,frame.scratch);
        frame.store(0x2daed5u,frame.scratch+4u,frame.link);
        return true;
    }

    void claim_segment_block() {
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2daed8u,frame.result+block_flags,1)));
        frame.store(0x2daedbu,original_block_flags(),std::uint8_t(frame.scratch),1);
        frame.scratch=frame.read(0x2daedeu,frame.result,2);
        store_arithmetic(0x2daee1u,frame.enabled+heap_free_units,frame.scratch,false);
        frame.store(0x2daee4u,block(),frame.result);
        frame.store(0x2daee7u,frame.result+block_flags,1,1);
        frame.link=frame.read(0x2daeebu,frame.result,2);
        frame.scratch=frame.read(0x2daeeeu,units());
        frame.at(0x2daef1u);
        frame.link=flags().minus(frame.link,frame.scratch,4);
        frame.store(0x2daef3u,remainder_units(),frame.link);
        frame.store(0x2daef6u,frame.result,std::uint16_t(frame.scratch),2);
        frame.scratch=frame.read(0x2daef9u,extent());
        const auto requested=frame.read(0x2daefcu,bytes_argument());
        frame.scratch=flags().minus(frame.scratch,requested,4);
        frame.store(0x2daeffu,frame.result+6u,std::uint8_t(frame.scratch),1);
        frame.store(0x2daf02u,frame.result+7u,0,1);
        frame.at(0x2daf06u);
        flags().logic(frame.link,4);
    }

    void absorb_one_unit() {
        frame.at(0x2daf13u);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint16_t(frame.read(0x2daf15u,frame.result,2)));
        frame.at(0x2daf18u);
        frame.scratch=flags().increment(frame.scratch,4,false);
        frame.store(0x2daf19u,frame.result,std::uint16_t(frame.scratch),2);
        frame.at(0x2daf1cu);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2daf1eu,frame.result+6u,1)));
        frame.at(0x2daf21u);
        frame.scratch=flags().plus(frame.scratch,16,4);
        frame.store(0x2daf24u,frame.result+6u,std::uint8_t(frame.scratch),1);
        frame.at(0x2daf27u);
    }

    bool start_remainder() {
        frame.record=frame.read(0x2daf2cu,units());
        frame.at(0x2daf2fu);
        frame.record=flags().shift(frame.record,4,4);
        frame.at(0x2daf32u);
        frame.record=flags().plus(frame.record,frame.result,4);
        frame.store(0x2daf34u,frame.base-320,frame.record);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2daf3au,original_block_flags(),1)));
        frame.store(0x2daf3du,frame.record+block_flags,std::uint8_t(frame.scratch),1);
        replace_low(frame.parameter,std::uint16_t(frame.read(0x2daf40u,units(),2)));
        frame.store(0x2daf44u,frame.record+block_previous_units,std::uint16_t(frame.parameter),2);
        replace_low(frame.result,std::uint8_t(frame.read(0x2daf48u,frame.result+block_segment_index,1)));
        frame.store(0x2daf4bu,frame.record+block_segment_index,std::uint8_t(frame.result),1);
        frame.store(0x2daf4eu,frame.record,std::uint16_t(frame.link),2);
        frame.at(0x2daf51u);
        flags().logic(std::uint8_t(frame.scratch)&last_block_in_range,1);
        frame.at(0x2daf54u);
        return !flags().zf;
    }

    bool following_block_busy() {
        frame.at(0x2db015u);
        frame.result=frame.link;
        frame.at(0x2db017u);
        frame.result=flags().shift(frame.result,4,4);
        frame.at(0x2db01au);
        frame.result=flags().plus(frame.result,frame.record,4);
        frame.store(0x2db01cu,frame.base-232,frame.result);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2db022u,frame.result+block_flags,1)));
        frame.at(0x2db025u);
        flags().logic(std::uint8_t(frame.scratch)&1u,1);
        frame.at(0x2db028u);
        if(flags().zf)return false;
        frame.store(0x2db02eu,frame.result+block_previous_units,std::uint16_t(frame.link),2);
        return true;
    }

    struct BitmapSetSites {
        std::uint32_t size, mask, address, save_address, read_byte, write_byte;
        unsigned index_slot, mask_slot, address_slot;
    };

    struct SmallInsertSites {
        std::uint32_t bucket, previous, join;
        unsigned bucket_slot, insertion_slot, previous_slot;
        BitmapSetSites bitmap;
    };

    struct SortedInsertSites {
        std::uint32_t head, join;
        unsigned head_slot, cursor_slot, header_slot, insertion_slot, previous_slot;
    };

    struct RemainderInsertSites {
        std::uint32_t flags;
        SmallInsertSites small;
        SortedInsertSites sorted;
    };

    // The allocator repeats the same insertion for a terminal remainder,
    // a remainder next to a busy block, and a coalesced remainder. Each
    // route publishes its own spill slots and observation addresses.
    static constexpr RemainderInsertSites at_range_end{
        0x2daf5au, {0x2daf6cu,0x2dafb6u,0x2dafc5u,200,208,296,
            {0x2daf80u,0x2daf8eu,0x2dafa2u,0x2dafa9u,0x2dafacu,0x2dafb4u,132,264,100}},
        {0x2dafcau,0,216,124,272,224,312}
    };
    static constexpr RemainderInsertSites next_to_busy{
        0x2db032u, {0x2db044u,0x2db08eu,0x2db09du,280,156,164,
            {0x2db058u,0x2db063u,0x2db074u,0x2db07bu,0x2db081u,0x2db08cu,108,152,140}},
        {0x2db0a2u,0x2db0d8u,172,116,180,188,196}
    };
    static constexpr RemainderInsertSites coalesced{
        0x2db162u, {0x2db174u,0x2db1b8u,0,228,244,252,
            {0x2db188u,0x2db193u,0x2db1a4u,0x2db1abu,0x2db1aeu,0x2db1b6u,112,236,120}},
        {0x2db1d9u,0x2db20fu,260,128,268,276,284}
    };

    void mark_remainder_bucket(const BitmapSetSites &site) {
        frame.scratch=frame.read(site.size,frame.record,2);
        frame.at(site.size+3u);
        frame.result=frame.scratch;
        frame.at(site.size+5u);
        frame.result=flags().right(frame.result,3,4,false);
        frame.store(site.size+8u,frame.base-site.index_slot,frame.result);
        frame.at(site.mask);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(site.mask+3u);
        frame.result=flags().logic(0,4);
        frame.at(site.mask+5u);
        frame.result=flags().increment(frame.result,4,false);
        frame.at(site.mask+6u);
        frame.result=flags().shift(frame.result,std::uint8_t(frame.scratch),4);
        frame.store(site.mask+8u,frame.base-site.mask_slot,frame.result);
        frame.scratch=frame.read(site.mask+14u,frame.base-site.index_slot);
        frame.at(site.address);
        frame.scratch+=frame.enabled+heap_bucket_bitmap;
        frame.store(site.save_address,frame.base-site.address_slot,frame.scratch);
        frame.scratch=frame.read(site.read_byte,frame.scratch,1);
        frame.at(site.read_byte+3u);
        frame.scratch=flags().logic(frame.scratch|frame.result,4);
        frame.result=frame.read(site.read_byte+5u,frame.base-site.address_slot);
        frame.store(site.write_byte,frame.result,std::uint8_t(frame.scratch),1);
    }

    void insert_small_remainder(const SmallInsertSites &site) {
        frame.at(site.bucket);
        frame.result=std::uint16_t(frame.link);
        frame.at(site.bucket+3u);
        frame.parameter=frame.enabled+heap_free_lists+frame.result*8u;
        frame.store(site.bucket+10u,frame.base-site.bucket_slot,frame.parameter);
        flags().minus(frame.read(site.bucket+16u,frame.parameter),frame.parameter,4);
        frame.at(site.bucket+18u);
        if(flags().zf)mark_remainder_bucket(site.bitmap);
        frame.store(site.previous,frame.base-site.insertion_slot,frame.parameter);
        frame.scratch=frame.read(site.previous+6u,frame.parameter+4u);
        frame.store(site.previous+9u,frame.base-site.previous_slot,frame.scratch);
        if(site.join)frame.at(site.join);

        frame.at(0x2db1c7u);
        frame.result=frame.record+block_links;
        frame.store(0x2db1cau,frame.result,frame.parameter);
        frame.store(0x2db1ccu,frame.record+block_links+4u,frame.scratch);
        frame.store(0x2db1cfu,frame.scratch,frame.result);
        frame.store(0x2db1d1u,frame.parameter+4u,frame.result);
        frame.at(0x2db1d4u);
    }

    void insert_sorted_remainder(const SortedInsertSites &site) {
        frame.at(site.head);
        frame.scratch=frame.enabled+heap_free_lists;
        frame.store(site.head+6u,frame.base-site.head_slot,frame.scratch);
        frame.result=frame.read(site.head+12u,frame.scratch);
        for(;;) {
            frame.store(site.head+14u,frame.base-site.cursor_slot,frame.result);
            frame.at(site.head+17u);
            flags().minus(frame.scratch,frame.result,4);
            frame.at(site.head+19u);
            if(flags().zf)break;
            frame.at(site.head+21u);
            frame.parameter=frame.result-block_links;
            frame.store(site.head+24u,frame.base-site.header_slot,frame.parameter);
            flags().minus(std::uint16_t(frame.link),frame.read(site.head+30u,frame.parameter,2),2);
            frame.at(site.head+33u);
            if(flags().cf || flags().zf)break;
            frame.result=frame.read(site.head+35u,frame.result);
            frame.at(site.head+37u);
        }
        frame.store(site.head+39u,frame.base-site.insertion_slot,frame.result);
        frame.parameter=frame.read(site.head+45u,frame.result+4u);
        frame.store(site.head+48u,frame.base-site.previous_slot,frame.parameter);
        if(site.join)frame.at(site.join);

        frame.at(0x2db000u);
        frame.scratch=frame.record+block_links;
        frame.store(0x2db003u,frame.scratch,frame.result);
        frame.store(0x2db005u,frame.record+block_links+4u,frame.parameter);
        frame.store(0x2db008u,frame.parameter,frame.scratch);
        frame.store(0x2db00au,frame.result+4u,frame.scratch);
    }

    void insert_remainder(const RemainderInsertSites &site) {
        frame.at(site.flags);
        frame.result=flags().logic(0,4);
        replace_low(frame.result,std::uint8_t(frame.read(site.flags+2u,frame.record+block_flags,1)));
        frame.at(site.flags+5u);
        frame.result=flags().logic(frame.result&last_block_in_range,4);
        frame.store(site.flags+8u,frame.record+block_flags,std::uint8_t(frame.result),1);
        frame.at(site.flags+11u);
        flags().minus(std::uint16_t(frame.link),0x80u,2);
        frame.at(site.flags+16u);
        const auto small=flags().cf;
        if(small)insert_small_remainder(site.small);
        else insert_sorted_remainder(site.sorted);
        store_arithmetic(0x2db00du,frame.enabled+heap_free_units,frame.link,true);
        frame.at(0x2db010u);
    }

    void clear_following_bucket_bit() {
        frame.at(0x2db105u);
        frame.scratch=std::uint16_t(frame.scratch);
        frame.at(0x2db108u);
        frame.parameter=frame.scratch;
        frame.at(0x2db10au);
        frame.parameter=flags().right(frame.parameter,3,4,false);
        frame.store(0x2db10du,frame.base-80,frame.parameter);
        frame.at(0x2db110u);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2db113u);
        frame.parameter=flags().logic(0,4);
        frame.at(0x2db115u);
        frame.parameter=flags().increment(frame.parameter,4,false);
        frame.at(0x2db116u);
        frame.parameter=flags().shift(frame.parameter,std::uint8_t(frame.scratch),4);
        frame.store(0x2db118u,frame.base-220,frame.parameter);
        frame.scratch=frame.read(0x2db11eu,frame.base-80);
        frame.at(0x2db121u);
        frame.scratch+=frame.enabled+heap_bucket_bitmap;
        frame.store(0x2db128u,frame.base-96,frame.scratch);
        frame.scratch=frame.read(0x2db12bu,frame.scratch,1);
        frame.at(0x2db12eu);
        frame.scratch=flags().logic(frame.scratch^frame.parameter,4);
        frame.parameter=frame.read(0x2db130u,frame.base-96);
        frame.store(0x2db133u,frame.parameter,std::uint8_t(frame.scratch),1);
    }

    void coalesce_following_block() {
        frame.store(0x2db0ddu,frame.record+block_flags,std::uint8_t(frame.scratch),1);
        frame.scratch=frame.read(0x2db0e0u,frame.result+block_links);
        frame.store(0x2db0e3u,frame.base-204,frame.scratch);
        frame.parameter=frame.read(0x2db0e9u,frame.result+block_links+4u);
        frame.store(0x2db0ecu,frame.base-212,frame.parameter);
        frame.store(0x2db0f2u,frame.parameter,frame.scratch);
        frame.store(0x2db0f4u,frame.scratch+4u,frame.parameter);
        frame.at(0x2db0f7u);
        flags().minus(frame.scratch,frame.parameter,4);
        frame.at(0x2db0f9u);
        if(flags().zf) {
            replace_low(frame.scratch,std::uint16_t(frame.read(0x2db0fbu,frame.result,2)));
            frame.at(0x2db0feu);
            flags().minus(std::uint16_t(frame.scratch),0x80u,2);
            frame.at(0x2db103u);
            if(flags().cf)clear_following_bucket_bit();
        }
        frame.scratch=frame.read(0x2db135u,frame.result,2);
        store_arithmetic(0x2db138u,frame.enabled+heap_free_units,frame.scratch,false);
        frame.result=frame.read(0x2db13bu,frame.result,2);
        frame.at(0x2db13eu);
        frame.link=flags().plus(frame.link,frame.result,4);
        frame.store(0x2db140u,remainder_units(),frame.link);
        frame.at(0x2db143u);
        flags().minus(frame.link,maximum_block_units,4);
        frame.at(0x2db149u);
        if(!flags().cf && !flags().zf) {
            frame.push(0x2db214u,frame.link);
            frame.push(0x2db215u,frame.record);
            frame.push(0x2db216u,frame.enabled);
            call(0x2db217u,0x2d9d19u,0x2db21cu);
            return;
        }

        frame.store(0x2db14fu,frame.record,std::uint16_t(frame.link),2);
        flags().logic(frame.read(0x2db152u,frame.record+block_flags,1)&last_block_in_range,1);
        frame.at(0x2db156u);
        if(flags().zf) {
            frame.at(0x2db158u);
            frame.result=frame.link;
            frame.at(0x2db15au);
            frame.result=flags().shift(frame.result,4,4);
            frame.store(0x2db15du,frame.record+frame.result+block_previous_units,std::uint16_t(frame.link),2);
        }
        insert_remainder(coalesced);
    }

    void remember_range_end() {
        frame.store(0x2db21cu,original_block_flags(),0,1);
        flags().logic(frame.read(0x2db220u,frame.record+block_flags,1)&last_block_in_range,1);
        frame.at(0x2db224u);
        if(flags().zf)return;
        frame.result=frame.read(0x2db226u,frame.record+block_segment_index,1);
        frame.result=frame.read(0x2db22au,frame.enabled+heap_segments+frame.result*4u);
        frame.store(0x2db22eu,frame.base-292,frame.result);
        frame.store(0x2db234u,frame.result+0x40u,frame.record);
    }

    void split_segment_block() {
        claim_segment_block();
        frame.at(0x2daf08u);
        if(!flags().zf) {
            frame.at(0x2daf0eu);
            flags().minus(frame.link,1,4);
            frame.at(0x2daf11u);
            if(flags().zf)absorb_one_unit();
            else {
                if(start_remainder())insert_remainder(at_range_end);
                else if(following_block_busy())insert_remainder(next_to_busy);
                else coalesce_following_block();
                remember_range_end();
            }
        }

        flags().logic(frame.read(0x2db237u,original_block_flags(),1)&last_block_in_range,1);
        frame.at(0x2db23bu);
        if(flags().zf)return;
        frame.result=frame.read(0x2db23du,block());
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2db240u,frame.result+block_flags,1)));
        frame.at(0x2db243u);
        replace_low(frame.scratch,std::uint8_t(flags().logic(std::uint8_t(frame.scratch)|last_block_in_range,1)));
        frame.store(0x2db246u,frame.result+block_flags,std::uint8_t(frame.scratch),1);
    }

    template<unsigned Width>
    void clear_words(std::uint32_t site) {
        frame.at(site);
        while(frame.scratch) {
            w(frame.state.memory,frame.state.observe,frame.observation_site(site),frame.parameter,Width,frame.result);
            frame.parameter+=(frame.state.other_flags&1024u)?0u-Width:Width;
            --frame.scratch;
            frame.at(site);
        }
    }

    void finish_segment_allocation() {
        frame.record=frame.read(0x2db249u,block());
        frame.at(0x2db24cu);
        frame.record=flags().plus(frame.record,16,4);
        frame.store(0x2db24fu,payload(),frame.record);
        flags().minus(frame.read(0x2db252u,lock_entered(),1),0,1);
        frame.at(0x2db256u);
        if(!flags().zf) {
            frame.forward(0x2db258u,frame.enabled+heap_lock);
            call_cell(0x2db25eu,resolve(leave_lock_import),0x2db264u);
            frame.store(0x2db264u,lock_entered(),0,1);
        }
        flags().logic(frame.read(0x2db268u,flags_argument(),1)&8u,1);
        frame.at(0x2db26cu);
        if(flags().zf)return;
        frame.scratch=frame.read(0x2db272u,bytes_argument());
        frame.at(0x2db275u);
        frame.result=flags().logic(0,4);
        frame.at(0x2db277u);
        frame.parameter=frame.record;
        frame.at(0x2db279u);
        frame.link=frame.scratch;
        frame.at(0x2db27bu);
        frame.scratch=flags().right(frame.scratch,2,4,false);
        clear_words<4>(0x2db27eu);
        frame.at(0x2db280u);
        frame.scratch=frame.link;
        frame.at(0x2db282u);
        frame.scratch=flags().logic(frame.scratch&3u,4);
        clear_words<1>(0x2db285u);
        frame.at(0x2db287u);
    }

    void publish_virtual_block() {
        frame.push(0x2db2d6u,12);
        frame.scratch=frame.pop(0x2db2d8u);
        frame.at(0x2db2d9u);
        frame.result=flags().logic(0,4);
        frame.parameter=frame.read(0x2db2dbu,virtual_base());
        clear_words<4>(0x2db2deu);
        frame.result=frame.read(0x2db2e0u,extent());
        const auto requested=frame.read(0x2db2e3u,bytes_argument());
        frame.result=flags().minus(frame.result,requested,4);
        frame.scratch=frame.read(0x2db2e6u,virtual_base());
        frame.store(0x2db2e9u,frame.scratch+0x20u,std::uint16_t(frame.result),2);
        frame.result=frame.read(0x2db2edu,virtual_base());
        frame.store(0x2db2f0u,frame.result+0x25u,0xbu,1);
        frame.result=frame.read(0x2db2f4u,extent());
        frame.scratch=frame.read(0x2db2f7u,virtual_base());
        frame.store(0x2db2fau,frame.scratch+0x18u,frame.result);
        frame.result=frame.read(0x2db2fdu,virtual_base());
        frame.scratch=frame.read(0x2db300u,extent());
        frame.store(0x2db303u,frame.result+0x1cu,frame.scratch);
        frame.at(0x2db306u);
        frame.record=flags().plus(frame.record,virtual_list,4);
        frame.store(0x2db309u,frame.base-300,frame.record);
        frame.result=frame.read(0x2db30fu,frame.record+4);
        frame.store(0x2db312u,frame.base-308,frame.result);
        frame.scratch=frame.read(0x2db318u,virtual_base());
        frame.store(0x2db31bu,frame.scratch,frame.record);
        frame.scratch=frame.read(0x2db31du,virtual_base());
        frame.store(0x2db320u,frame.scratch+4,frame.result);
        frame.scratch=frame.read(0x2db323u,virtual_base());
        frame.store(0x2db326u,frame.result,frame.scratch);
        frame.result=frame.read(0x2db328u,virtual_base());
        frame.store(0x2db32bu,frame.record+4,frame.result);
        frame.record=frame.read(0x2db32eu,virtual_base());
        frame.at(0x2db331u);
        frame.record=flags().plus(frame.record,0x30u,4);
        frame.at(0x2db334u);
    }

    void fail_allocation() {
        flags().logic(frame.read(0x2db33du,flags_argument(),1)&4u,1);
        frame.at(0x2db341u);
        if(!flags().zf) {
            frame.store(0x2db343u,exception_record(),no_memory);
            frame.clear_word(0x2db34du,exception_record()+8);
            frame.store(0x2db354u,exception_record()+16,1);
            frame.clear_word(0x2db35eu,exception_record()+4);
            frame.result=frame.read(0x2db365u,extent());
            frame.store(0x2db368u,exception_record()+20,frame.result);
            frame.at(0x2db36eu);
            frame.result=exception_record();
            frame.push(0x2db374u,frame.result);
            call_cell(0x2db375u,resolve(raise_import),0x2db37bu);
        }
        frame.at(0x2db37bu);
        frame.record=flags().logic(0,4);
        frame.store(0x2db37du,payload(),frame.record);
    }

    void allocate_virtual() {
        flags().logic(frame.read(0x2db298u,frame.record+0x14u,1)&2u,1);
        frame.at(0x2db29cu);
        if(flags().zf) {
            frame.store(0x2db336u,frame.base-72,too_large);
            fail_allocation();
            return;
        }
        frame.clear_word(0x2db2a2u,virtual_base());
        store_arithmetic(0x2db2a6u,extent(),32,true);
        frame.push(0x2db2aau,4);
        frame.result=frame.read(0x2db2acu,flags_argument());
        frame.at(0x2db2afu);
        frame.result=flags().shift(frame.result,20,4);
        frame.at(0x2db2b2u);
        frame.result=~frame.result;
        frame.at(0x2db2b4u);
        frame.result=flags().logic(frame.result&0x800000u,4);
        frame.at(0x2db2b9u);
        frame.result=flags().logic(frame.result|0x1000u,4);
        frame.push(0x2db2beu,frame.result);
        frame.at(0x2db2bfu);
        frame.result=extent();
        frame.push(0x2db2c2u,frame.result);
        frame.push(0x2db2c3u,0);
        frame.at(0x2db2c5u);
        frame.result=virtual_base();
        frame.push(0x2db2c8u,frame.result);
        call_cell(0x2db2c9u,resolve(virtual_allocate_import),0x2db2cfu);
        frame.store(0x2db2cfu,frame.base-72,frame.result);
        frame.at(0x2db2d2u);
        flags().logic(frame.result,4);
        frame.at(0x2db2d4u);
        if(flags().sf!=flags().of) {
            fail_allocation();
            return;
        }
        publish_virtual_block();
        frame.store(0x2db37du,payload(),frame.record);
    }

    void finish() {
        (void)frame.read(0x2db380u,exception_level());
        w(frame.state.memory,frame.state.observe,frame.observation_site(0x2db380u),exception_level(),4,
            flags().logic(0xffffffffu,4));
        call(0x2db384u,0x2db3c6u,0x2db389u);
        frame.at(0x2db389u);
        flags().logic(frame.record,4);
        frame.at(0x2db38bu);
        if(!flags().zf) {
            frame.store(0x2db38du,report(),frame.record);
            frame.result=frame.read(0x2db390u,bytes_argument());
            frame.store(0x2db393u,report()+4,frame.result);
            frame.clear_word(0x2db396u,report()+8);
            frame.result=frame.read(0x2db39au,frame.state.fs_base+0x20u);
            frame.result=frame.read(0x2db3a0u,frame.result+0x250u);
            frame.at(0x2db3a6u);
            flags().logic(frame.result,4);
            frame.at(0x2db3a8u);
            if(!flags().zf) {
                frame.at(0x2db3aau);
                frame.scratch=report();
                frame.push(0x2db3adu,frame.scratch);
                frame.push(0x2db3aeu,10);
                call_cell(0x2db3b0u,frame.result+0x14u,0x2db3b3u);
            }
        }
        frame.at(0x2db3b3u);
        frame.result=frame.record;
        call(0x2db3b5u,0x326bafu,0x2db3bau);
        (void)frame.pop(0x2db3bau);
        frame.stack+=12;
    }

    void allocate_payload() {
        frame.at(0x2dacb7u);
        flags().minus(frame.parameter,0x80u,4);
        frame.at(0x2dacbdu);
        const auto small_request=flags().cf;
        if(small_request) {
            if(take_exact_block()) {
                finish_segment_allocation();
                return;
            }
        } else {
            const auto threshold=frame.read(0x2dae54u,frame.record+virtual_threshold);
            flags().minus(frame.parameter,threshold,4);
            frame.at(0x2dae57u);
            if(!flags().cf && !flags().zf) {
                allocate_virtual();
                return;
            }
        }
        if(small_request && find_bitmap_group())take_bitmap_block();
        else if(!take_sorted_block()) {
            report_growth_failure();
            return;
        }
        split_segment_block();
        finish_segment_allocation();
    }

    void run() {
        prepare();
        allocate_payload();
        finish();
    }

    void report_growth_failure() {
        frame.store(0x2db28cu,frame.base-72,no_memory);
        frame.at(0x2db293u);
        fail_allocation();
    }
};

template<std::uint32_t ObservationOffset,class State,class Resolve,class Dispatch>
void allocate(State &state,Resolve resolve,Dispatch dispatch) {
    Allocation<ObservationOffset,State,Resolve,Dispatch>{{state},resolve,dispatch}.run();
}

template<std::uint32_t ObservationOffset,class State,class Resolve,class Dispatch>
void leave_allocation_lock(State &state,Resolve resolve,Dispatch dispatch) {
    Allocation<ObservationOffset,State,Resolve,Dispatch> allocation{{state},resolve,dispatch};
    auto &frame=allocation.frame;
    frame.flags().minus(frame.read(0x2db3c6u,allocation.lock_entered(),1),0,1);
    frame.at(0x2db3cau);
    if(!frame.flags().zf) {
        frame.forward(0x2db3ccu,frame.enabled+allocation.heap_lock);
        allocation.call_cell(0x2db3d2u,resolve(allocation.leave_lock_import),0x2db3d8u);
    }
    (void)frame.pop(0x2db3d8u);
}

} // namespace halo2::native_world_heap_allocation
