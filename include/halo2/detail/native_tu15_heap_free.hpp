#pragma once

#include "halo2/detail/native_tu15_heap_decommit.hpp"

namespace halo2::native_tu15_heap_growth {

template<class State, class Dispatch, SourcePhysicsContactImage Image>
struct FreeHeapBlock {
    HeapFrame<State, Image> frame;
    Dispatch dispatch;

    static constexpr auto heap_flags=0x18u;
    static constexpr auto heap_lock=0x580u;
    static constexpr auto enter_lock_import=0x41b680u;
    static constexpr auto leave_lock_import=0x41b67cu;
    static constexpr auto large_bucket=0x80u;
    static constexpr auto free_lists=native_process_heap_segment::heap_free_lists;

    auto &flags() const {return frame.flags();}
    auto heap_argument() const {return frame.base+8;}
    auto flags_argument() const {return frame.base+12;}
    auto payload_argument() const {return frame.base+16;}
    auto exception_level() const {return frame.base-4;}
    auto saved_heap() const {return frame.base-36;}
    auto result_ok() const {return frame.base-26;}
    auto lock_entered() const {return frame.base-25;}
    auto units_or_release_extent() const {return frame.base-32;}
    auto release_base() const {return frame.base-44;}
    auto notification() const {return frame.base-108;}

    void call(std::uint32_t site,std::uint32_t target,std::uint32_t resume) {
        frame.call_code(site,target,resume, dispatch);
    }

    void notify_before_free() {
        frame.store(0x2deeb3u,notification(),frame.parameter);
        frame.clear_word(0x2deeb6u,notification()+4);
        frame.clear_word(0x2deebau,notification()+8);
        frame.result=frame.read(0x2deebeu,frame.state.fs_base+0x20u);
        frame.result=frame.read(0x2deec4u,frame.result+0x250u);
        frame.at(0x2deecau);
        flags().logic(frame.result,4);
        frame.at(0x2deeccu);
        if(flags().zf)return;
        frame.at(0x2deeceU);
        frame.scratch=notification();
        frame.push(0x2deed1u,frame.scratch);
        frame.push(0x2deed2u,11);
        frame.call_pointer(0x2deed4u,frame.result+0x14u,0x2deed7u, dispatch);
    }

    void enter_optional_heap_lock() {
        frame.result=frame.read(0x2deed7u,flags_argument());
        const auto configured=frame.read(0x2deedau,frame.record+heap_flags);
        frame.result=flags().logic(frame.result|configured,4);
        frame.at(0x2deeddu);
        frame.parameter=flags().plus(frame.parameter,0xfffffff0u,4);
        frame.clear_word(0x2deee0u,exception_level());
        frame.at(0x2deee4u);
        flags().logic(frame.result&1u,1);
        frame.at(0x2deee6u);
        if(!flags().zf)return;
        frame.forward(0x2deee8u,frame.record+heap_lock);
        frame.call_pointer(0x2deeeeu, frame.address(enter_lock_import),0x2deef4u, dispatch);
        frame.store(0x2deef4u,lock_entered(),1,1);
    }

    void mark_small_bucket() {
        frame.scratch=frame.read(0x2def40u,frame.result,2);
        frame.at(0x2def43u);
        frame.parameter=frame.scratch;
        frame.at(0x2def45u);
        frame.parameter=flags().right(frame.parameter,3,4,false);
        frame.store(0x2def48u,frame.base-56,frame.parameter);
        frame.at(0x2def4bu);
        frame.scratch=flags().logic(frame.scratch&7u,4);
        frame.at(0x2def4eu);
        frame.enabled=flags().logic(0,4);
        frame.at(0x2def50u);
        frame.enabled=flags().increment(frame.enabled,4,false);
        frame.at(0x2def51u);
        frame.enabled=flags().shift(frame.enabled,std::uint8_t(frame.scratch),4);
        frame.store(0x2def53u,frame.base-60,frame.enabled);
        frame.at(0x2def56u);
        frame.parameter+=frame.record+heap_bucket_bitmap;
        frame.at(0x2def5du);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2def5fu,frame.parameter,1)));
        frame.at(0x2def61u);
        frame.scratch=flags().logic(frame.scratch|frame.enabled,4);
        frame.store(0x2def63u,frame.parameter,std::uint8_t(frame.scratch),1);
        frame.enabled=frame.read(0x2def65u,saved_heap());
    }

    void link_small_block() {
        frame.at(0x2def23u);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2def25u,frame.result+block_flags,1)));
        frame.at(0x2def28u);
        frame.scratch=flags().logic(frame.scratch&last_block_in_range,4);
        frame.store(0x2def2bu,frame.result+block_flags,std::uint8_t(frame.scratch),1);
        frame.scratch=frame.read(0x2def2eu,units_or_release_extent(),2);
        frame.at(0x2def32u);
        frame.link=frame.record+free_lists+frame.scratch*8;
        frame.store(0x2def39u,frame.base-52,frame.link);
        flags().minus(frame.read(0x2def3cu,frame.link),frame.link,4);
        frame.at(0x2def3eu);
        if(flags().zf)mark_small_bucket();
        frame.store(0x2def68u,frame.base-64,frame.link);
        frame.parameter=frame.read(0x2def6bu,frame.link+4);
        frame.store(0x2def6eu,frame.base-68,frame.parameter);
        frame.at(0x2def71u);
        frame.scratch=frame.result+block_links;
        frame.store(0x2def74u,frame.scratch,frame.link);
        frame.store(0x2def76u,frame.result+block_links+4,frame.parameter);
        frame.store(0x2def79u,frame.parameter,frame.scratch);
        frame.store(0x2def7bu,frame.link+4,frame.scratch);
        frame.result=frame.read(0x2def7eu,units_or_release_extent());
        const auto total=frame.read(0x2def81u,frame.record+heap_free_units);
        frame.write_at(0x2def81u,frame.record+heap_free_units,4,
            flags().plus(total,frame.result,4));
        frame.at(0x2def84u);
    }

    void link_large_block() {
        frame.at(0x2defadu);
        frame.scratch=flags().logic(0,4);
        replace_low(frame.scratch,std::uint8_t(frame.read(0x2defafu,frame.result+block_flags,1)));
        frame.at(0x2defb2u);
        frame.scratch=flags().logic(frame.scratch&last_block_in_range,4);
        frame.store(0x2defb5u,frame.result+block_flags,std::uint8_t(frame.scratch),1);
        frame.at(0x2defb8u);
        frame.record=flags().plus(frame.record,free_lists,4);
        frame.store(0x2defbeu,frame.base-72,frame.record);
        frame.scratch=frame.read(0x2defc1u,frame.record);
        for(;;) {
            frame.store(0x2defc3u,frame.base-40,frame.scratch);
            frame.at(0x2defc6u);
            flags().minus(frame.record,frame.scratch,4);
            frame.at(0x2defc8u);
            if(flags().zf)break;
            frame.at(0x2defcau);
            frame.link=frame.scratch-block_links;
            frame.store(0x2defcdu,frame.base-76,frame.link);
            replace_low(frame.parameter,std::uint16_t(frame.read(0x2defd0u,units_or_release_extent(),2)));
            flags().minus(std::uint16_t(frame.parameter),frame.read(0x2defd4u,frame.link,2),2);
            frame.at(0x2defd7u);
            if(flags().cf || flags().zf)break;
            frame.scratch=frame.read(0x2defd9u,frame.scratch);
            frame.at(0x2defdbu);
        }
        frame.store(0x2defddu,frame.base-80,frame.scratch);
        frame.record=frame.read(0x2defe0u,frame.scratch+4);
        frame.store(0x2defe3u,frame.base-84,frame.record);
        frame.at(0x2defe6u);
        frame.link=frame.result+block_links;
        frame.store(0x2defe9u,frame.link,frame.scratch);
        frame.store(0x2defebu,frame.result+block_links+4,frame.record);
        frame.store(0x2defeeu,frame.record,frame.link);
        frame.store(0x2deff0u,frame.scratch+4,frame.link);
        frame.result=frame.read(0x2deff3u,units_or_release_extent());
        const auto total=frame.read(0x2deff6u,frame.enabled+heap_free_units);
        frame.write_at(0x2deff6u,frame.enabled+heap_free_units,4,
            flags().plus(total,frame.result,4));
        frame.at(0x2deff9u);
    }

    void free_segment_block() {
        frame.result=frame.read(0x2def02u,frame.parameter,2);
        frame.store(0x2def05u,units_or_release_extent(),frame.result);
        frame.push(0x2def08u,0);
        frame.at(0x2def0au);
        frame.result=units_or_release_extent();
        frame.push(0x2def0du,frame.result);
        frame.push(0x2def0eu,frame.parameter);
        frame.push(0x2def0fu,frame.record);
        call(0x2def10u,0x2dd524u,0x2def15u);
        frame.store(0x2def15u,frame.base-48,frame.result);
        frame.scratch=frame.read(0x2def18u,units_or_release_extent());
        frame.at(0x2def1bu);
        flags().minus(frame.scratch,large_bucket,4);
        frame.at(0x2def21u);
        if(flags().cf) {
            link_small_block();
            return;
        }

        flags().minus(frame.scratch,frame.read(0x2def89u,frame.record+0x28u),4);
        frame.at(0x2def8cu);
        if(!flags().cf) {
            frame.link=frame.read(0x2def8eu,frame.record+heap_free_units);
            frame.at(0x2def91u);
            frame.link=flags().plus(frame.link,frame.scratch,4);
            flags().minus(frame.link,frame.read(0x2def93u,frame.record+0x2cu),4);
            frame.at(0x2def96u);
            if(!flags().cf) {
                frame.push(0x2def98u,frame.scratch);
                frame.push(0x2def99u,frame.result);
                frame.push(0x2def9au,frame.record);
                call(0x2def9bu,0x2de040u,0x2defa0u);
                frame.at(0x2defa0u);
                return;
            }
        }
        frame.at(0x2defa5u);
        flags().minus(frame.scratch,maximum_block_units,4);
        frame.at(0x2defabu);
        if(flags().cf || flags().zf)link_large_block();
        else {
            frame.push(0x2deffbu,frame.scratch);
            frame.push(0x2deffcu,frame.result);
            frame.push(0x2deffdu,frame.record);
            call(0x2deffeu,0x2dd7c9u,0x2df003u);
            frame.at(0x2df003u);
        }
    }

    void free_virtual_block() {
        frame.at(0x2df005u);
        // The virtual allocation's list link is 32 bytes before the block header.
        frame.result=frame.parameter-32;
        frame.store(0x2df008u,release_base(),frame.result);
        frame.scratch=frame.read(0x2df00bu,frame.result);
        frame.store(0x2df00du,frame.base-88,frame.scratch);
        frame.result=frame.read(0x2df010u,frame.result+4);
        frame.store(0x2df013u,frame.base-92,frame.result);
        frame.store(0x2df016u,frame.result,frame.scratch);
        frame.store(0x2df018u,frame.scratch+4,frame.result);
        flags().minus(frame.read(0x2df01bu,lock_entered(),1),0,1);
        frame.at(0x2df01fu);
        if(!flags().zf) {
            frame.forward(0x2df021u,frame.record+heap_lock);
            frame.call_pointer(0x2df027u, frame.address(leave_lock_import),0x2df02du, dispatch);
            frame.store(0x2df02du,lock_entered(),0,1);
        }

        frame.clear_word(0x2df031u,units_or_release_extent());
        frame.push(0x2df035u,0x8000u);
        frame.at(0x2df03au);
        frame.result=units_or_release_extent();
        frame.push(0x2df03du,frame.result);
        frame.at(0x2df03eu);
        frame.result=release_base();
        frame.push(0x2df041u,frame.result);
        frame.call_pointer(0x2df042u, frame.address(release_import),0x2df048u, dispatch);
        frame.store(0x2df048u,frame.base-96,frame.result);
        frame.at(0x2df04bu);
        flags().logic(frame.result,4);
        frame.at(0x2df04du);
        if(flags().sf!=flags().of)frame.store(0x2df04fu,result_ok(),0,1);
    }

    void run() {
        frame.push(0x2dee89u,0x5cu);
        frame.push(0x2dee8bu,frame.address(0x41bc50u));
        call(0x2dee90u,0x32a6e4u,0x2dee95u);
        frame.record=frame.read(0x2dee95u,heap_argument());
        frame.at(0x2dee98u);
        frame.enabled=frame.record;
        frame.store(0x2dee9au,saved_heap(),frame.enabled);
        frame.store(0x2dee9du,lock_entered(),0,1);
        frame.store(0x2deea1u,result_ok(),1,1);
        frame.parameter=frame.read(0x2deea5u,payload_argument());
        frame.at(0x2deea8u);
        flags().logic(frame.parameter,4);
        frame.at(0x2deeaau);
        if(flags().zf) {
            frame.at(0x2deeacu);
            replace_low(frame.result,std::uint8_t(1));
            frame.at(0x2deeaeu);
        } else {
            notify_before_free();
            enter_optional_heap_lock();
            constexpr auto virtual_block=8u;
            flags().logic(frame.read(0x2deef8u,frame.parameter+block_flags,1)&virtual_block,1);
            frame.at(0x2deefcu);
            if(flags().zf)free_segment_block();
            else free_virtual_block();

            (void)frame.read(0x2df053u,exception_level());
            frame.write_at(0x2df053u,exception_level(),4,flags().logic(0xffffffffu,4));
            call(0x2df057u,0x2df06au,0x2df05cu);
            replace_low(frame.result,std::uint8_t(frame.read(0x2df05cu,result_ok(),1)));
        }
        call(0x2df05fu,0x32a71fu,0x2df064u);
        (void)frame.pop(0x2df064u);
        frame.stack+=12;
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Dispatch>
void free_heap_block(State &state,Dispatch dispatch) {
    FreeHeapBlock<State, Dispatch, Image>{HeapFrame<State, Image>{state}, dispatch}.run();
}

} // namespace halo2::native_tu15_heap_growth
