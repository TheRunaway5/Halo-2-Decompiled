#pragma once

#include "halo2/native_campaign_map_recovery_tu15.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cached_tags_tu15 {

template<class State,class Dispatch>
class CachedTags {
public:
    CachedTags(State &state,Dispatch &dispatch):state_(state),dispatch_(dispatch) {}

    void run(const NativeCampaignPreparedCacheReservationTu15 *prepared=nullptr) {
        mark(0x1252e0u);
        gp()[4]=flags().minus(gp()[4],0x120u,4);
        push(0x1252e6u,gp()[3]);
        push(0x1252e7u,gp()[5]);
        push(0x1252e8u,gp()[6]);
        push(0x1252e9u,gp()[7]);
        mark(0x1252eau);
        gp()[6]=gp()[0];
        mark(0x1252ecu);
        gp()[5]=flags().logic(none,4);
        clear_byte(0x1252efu,3);
        call(0x1252f1u,0x21b4e0u,0x1252f6u);
        push(0x1252f6u,gp()[6]);
        mark(0x1252f7u);
        gp()[0]=gp()[4]+0x14u;
        call(0x1252fbu,0x21b540u,0x125300u);
        if(!test_byte(0x125300u,0x125302u,0)) {
            reject_signature();
            return;
        }

        mark(0x125308u);
        gp()[0]=gp()[6];
        call(0x12530au,0x1a4e80u,0x12530fu);
        load_selected_header();
        if(!test_byte(0x12533au,0x12533cu,0)) {
            publish_scenario();
            return;
        }
        push(0x125342u,0x5566b0u);
        call(0x125347u,0x12130u,0x12534cu);
        if(!test_byte(0x12534cu,0x12534eu,0)) {
            publish_scenario();
            return;
        }

        if(!acquire_backing(prepared))return;
        read_first_section();
        if(!finish_first_section())return;
        read_second_section();
        if(!finish_second_section())return;
        publish_tag_index();
    }

    void load_selected_header() {
        put(0x12530fu,0x569af0u,gp()[0]);
        mark(0x125314u);
        const auto product=std::int64_t(std::bit_cast<std::int32_t>(gp()[0]))*0x804;
        gp()[0]=std::uint32_t(product);
        flags().of=flags().cf=product!=std::bit_cast<std::int32_t>(gp()[0]);
        mark(0x12531au);
        gp()[0]=flags().plus(gp()[0],0x566ad8u,4);
        mark(0x12531fu);
        gp()[6]=gp()[0]+4u;
        mark(0x125322u);
        gp()[1]=0x200u;
        mark(0x125327u);
        gp()[7]=cached_header;
        const auto stride=state_.other_flags&0x400u?0xfffffffcu:4u;
        while(gp()[1]) {
            mark(0x12532cu);
            const auto word=read(gp()[6]);
            store(0x12532cu,gp()[7],word);
            gp()[6]+=stride;
            gp()[7]+=stride;
            --gp()[1];
        }
        mark(0x12532eu);
        gp()[6]=cached_header;
        mark(0x125333u);
        state_.set(3,1,1,0);
        call(0x125335u,0x125260u,0x12533au);
    }

    bool acquire_backing(const NativeCampaignPreparedCacheReservationTu15 *prepared=nullptr) {
        if(prepared)reserve_prepared_tags(*prepared);
        else reserve_tag_partition();
        if(publish_tag_base())return true;
        retire_failed_cache();
        return false;
    }

    void reserve_tag_partition() {
        mark(0x125354u);
        gp()[2]=read(0x4f2cf0u);
        mark(0x12535au);
        gp()[1]=read(0x5565acu);
        mark(0x125360u);
        gp()[0]=read(0x4f2cfcu+gp()[2]*4u);
        mark(0x125367u);
        gp()[1]=flags().plus(gp()[1],0xfffu,4);
        mark(0x12536du);
        gp()[6]=0x4f2cfcu+gp()[2]*4u;
        mark(0x125374u);
        gp()[1]=flags().logic(gp()[1]&0xfffff000u,4);
        mark(0x12537au);
        gp()[3]=gp()[0]+gp()[1];
        mark(0x12537du);
        gp()[7]=flags().logic(0,4);
        mark(0x12537fu);
        flags().minus(gp()[3],read(0x4f2d10u+gp()[2]*4u),4);
        mark(0x125386u);
        if(!flags().zf && flags().sf==flags().of)return;
        mark(0x125388u);
        flags().logic(gp()[0],4);
        put(0x12538au,gp()[6],gp()[3]);
        mark(0x12538cu);
        gp()[7]=gp()[0];
        mark(0x12538eu);
        if(flags().zf)return;
        mark(0x125390u);
        gp()[0]=flags().logic(gp()[0]|0x80000000u,4);
        mark(0x125395u);
        gp()[7]=gp()[0];
        mark(0x125397u);
        if(flags().zf)return;
        protect_tag_partition();
    }

    void reserve_prepared_tags(NativeCampaignPreparedCacheReservationTu15 prepared) {
        const auto extent=read(0x5565acu);
        const auto pages=(std::uint64_t(extent)+0xfffu)&~std::uint64_t(0xfffu);
        if(!extent || prepared.address<0x90000000u || prepared.address%4096u ||
            pages!=prepared.bytes || std::uint64_t(prepared.address)+pages>0x100000000ull)
            throw std::runtime_error("Prepared cache header differs from its admitted reservation");
        gp()[1]=prepared.bytes;
        gp()[7]=prepared.address;
        protect_tag_partition();
    }

    void protect_tag_partition() {
        push(0x125399u,4);
        push(0x12539bu,gp()[1]);
        push(0x12539cu,gp()[7]);
        call(0x12539du,0x2db4cau,0x1253a2u);
    }

    bool publish_tag_base() {
        mark(0x1253a2u);
        flags().logic(gp()[7],4);
        mark(0x1253a4u);
        state_.set(3,!flags().zf,1,0);
        mark(0x1253a7u);
        flags().logic(gp()[3]&0xffu,1);
        mark(0x1253a9u);
        gp()[0]=gp()[7];
        put(0x1253abu,tag_base,gp()[0]);
        mark(0x1253b0u);
        return !flags().zf;
    }

    void read_first_section() {
        mark(0x1253b2u);
        gp()[0]=read(0x5565a4u);
        align_section(0x1253b7u,0x1253bcu,0x1253beu,0x1253c3u);
        mark(0x1253c4u);
        gp()[1]=read(0x5565a0u);
        push(0x1253cau,gp()[1]);
        push(0x1253cbu,none);
        mark(0x1253cdu);
        gp()[2]=gp()[7];
        mark(0x1253cfu);
        gp()[6]=gp()[0];
        call(0x1253d1u,0x125870u,0x1253d6u);
    }

    bool finish_first_section() {
        mark(0x1253d6u);
        state_.set(3,gp()[0]&0xffu,1,0);
        if(test_byte(0x1253d8u,0x1253dau,3)) {
            mark(0x1253e0u);
            gp()[2]=read(0x5565a4u);
            mark(0x1253e6u);
            gp()[1]=read(tag_base);
            push(0x1253ecu,gp()[2]);
            call(0x1253edu,0x21b5b0u,0x1253f2u);
            mark(0x1253f2u);
        } else {
            read_failed(0x125483u,0x12548du);
        }
        if(test_byte(0x125494u,0x125496u,3))return true;
        release_failed_cache();
        return false;
    }

    void read_second_section() {
        mark(0x12549cu);
        gp()[0]=read(0x5565a8u);
        mark(0x1254a1u);
        gp()[7]=read(tag_base);
        mark(0x1254a7u);
        gp()[2]=read(0x5565acu);
        mark(0x1254adu);
        gp()[7]=flags().minus(gp()[7],gp()[0],4);
        mark(0x1254afu);
        gp()[7]=flags().plus(gp()[7],gp()[2],4);
        align_section(0x1254b1u,0x1254b6u,0x1254b8u,0x1254bdu);
        mark(0x1254beu);
        gp()[1]=read(0x5565a4u);
        mark(0x1254c4u);
        gp()[2]=read(0x5565a0u);
        mark(0x1254cau);
        gp()[2]=flags().plus(gp()[2],gp()[1],4);
        push(0x1254ccu,gp()[2]);
        push(0x1254cdu,none);
        mark(0x1254cfu);
        gp()[2]=gp()[7];
        mark(0x1254d1u);
        gp()[6]=gp()[0];
        call(0x1254d3u,0x125870u,0x1254d8u);
    }

    bool finish_second_section() {
        mark(0x1254d8u);
        state_.set(3,gp()[0]&0xffu,1,0);
        if(test_byte(0x1254dau,0x1254dcu,3)) {
            mark(0x1254deu);
            gp()[0]=read(0x5565a8u);
            push(0x1254e3u,gp()[0]);
            mark(0x1254e4u);
            gp()[1]=gp()[7];
            call(0x1254e6u,0x21b5b0u,0x1254ebu);
            mark(0x1254ebu);
        } else {
            read_failed(0x1254edu,0x1254f7u);
        }
        if(test_byte(0x1254feu,0x125500u,3))return true;
        release_failed_cache();
        return false;
    }

    void release_failed_cache() {
        mark(0x125405u);
        gp()[0]=read(tag_base);
        retire_failed_cache();
    }

    void publish_tag_index() {
        mark(0x125506u);
        gp()[0]=read(tag_base);
        mark(0x12550bu);
        gp()[1]=read(gp()[0]+8u);
        mark(0x12550eu);
        flags().logic(gp()[1],4);
        mark(0x125510u);
        auto valid=!flags().zf;
        if(valid) {
            mark(0x125512u);
            gp()[1]=read(gp()[0]+0x18u);
            mark(0x125515u);
            flags().logic(gp()[1],4);
            mark(0x125517u);
            valid=!flags().zf && !flags().sf;
        }
        if(valid) {
            mark(0x125519u);
            valid=flags().minus(read(gp()[0]+0x1cu),0x74616773u,4)==0;
            mark(0x125520u);
        }
        if(!valid) {
            clear_byte(0x125522u,3);
            read_failed(0x125524u,0x12552eu);
            mark(0x125535u);
            retire_failed_cache();
            return;
        }
        put(0x12553au,0x556d90u,gp()[0]);
        mark(0x12553fu);
        gp()[1]=read(gp()[0]+8u);
        mark(0x125542u);
        state_.set(3,1,1,0);
        put(0x125544u,0x556588u,1,1);
        mark(0x12554au);
        gp()[5]=read(gp()[0]+0xcu);
        put(0x12554du,0x4f0414u,gp()[1]);
        mark(0x125553u);
        publish_scenario();
    }

    void publish_scenario() {
        mark(0x125434u);
        const bool has_scenario=flags().minus(gp()[5],none,4)!=0;
        put(0x125437u,0x474c20u,gp()[5]);
        mark(0x12543du);
        if(!has_scenario) {
            mark(0x125558u);
            gp()[7]=state_.pop();
            mark(0x125559u);
            gp()[6]=state_.pop();
            mark(0x12555au);
            gp()[5]=state_.pop();
            mark(0x12555bu);
            state_.set(0,gp()[3]&0xffu,1,0);
            finish(0x12555du,0x12555eu,0x125564u);
            return;
        }
        mark(0x125443u);
        gp()[0]=read(0x4f0414u);
        mark(0x125448u);
        gp()[1]=read(0x556d90u);
        mark(0x12544eu);
        gp()[5]=flags().logic(gp()[5]&0xffffu,4);
        mark(0x125454u);
        gp()[5]=flags().shift(gp()[5],4,4);
        mark(0x125457u);
        gp()[2]=read(gp()[0]+gp()[5]+8u);
        put(0x12545bu,0x4ecc20u,gp()[2]);
        mark(0x125461u);
        gp()[2]=read(gp()[1]+0x10u);
        mark(0x125464u);
        gp()[7]=state_.pop();
        mark(0x125465u);
        gp()[2]=flags().logic(gp()[2]&0xffffu,4);
        mark(0x12546bu);
        gp()[2]=flags().shift(gp()[2],4,4);
        mark(0x12546eu);
        gp()[0]=read(gp()[2]+gp()[0]+8u);
        mark(0x125472u);
        gp()[6]=state_.pop();
        mark(0x125473u);
        gp()[5]=state_.pop();
        put(0x125474u,0x4ecc1cu,gp()[0]);
        mark(0x125479u);
        state_.set(0,1,1,0);
        finish(0x12547bu,0x12547cu,0x125482u);
    }
private:
    static constexpr auto none=0xffffffffu;
    static constexpr auto cached_header=0x556590u;
    static constexpr auto tag_base=0x55658cu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address) { return physics_step_detail::r(state_.memory,address,4); }
    void store(std::uint32_t pc,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        physics_step_detail::w(state_.memory,state_.observe,pc,address,width,value);
    }
    void put(std::uint32_t pc,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        mark(pc);
        store(pc,address,value,width);
    }
    void push(std::uint32_t pc,std::uint32_t value) {
        mark(pc);
        state_.push(pc,value);
    }
    void call(std::uint32_t pc,std::uint32_t owner,std::uint32_t resume) {
        push(pc,resume);
        dispatch_(state_,owner,pc);
    }
    void clear_byte(std::uint32_t pc,unsigned reg) {
        mark(pc);
        state_.set(reg,flags().logic(0,1),1,0);
    }
    bool test_byte(std::uint32_t site,std::uint32_t branch,unsigned reg) {
        mark(site);
        flags().logic(gp()[reg]&0xffu,1);
        mark(branch);
        return !flags().zf;
    }
    void reject_signature() {
        mark(0x1253f7u);
        gp()[0]=0x120u;
        mark(0x1253fcu);
        gp()[2]=gp()[4]+0x10u;
        call(0x125400u,0x9b3c0u,0x125405u);
        release_failed_cache();
    }
    void retire_failed_cache() {
        mark(0x12540au);
        flags().logic(gp()[0],4);
        mark(0x12540cu);
        if(!flags().zf)put(0x12540eu,tag_base,0);
        mark(0x125418u);
        gp()[0]=read(0x569af0u);
        mark(0x12541du);
        gp()[6]=flags().logic(none,4);
        mark(0x125420u);
        flags().minus(gp()[0],gp()[6],4);
        mark(0x125422u);
        if(!flags().zf) {
            call(0x125424u,0x1a3ca0u,0x125429u);
            put(0x125429u,0x569af0u,gp()[6]);
        }
        call(0x12542fu,0x21b710u,0x125434u);
        publish_scenario();
    }
    void read_failed(std::uint32_t clear,std::uint32_t failure) {
        put(clear,0x51dd08u,0);
        put(failure,0x51db19u,1,1);
    }
    void align_section(std::uint32_t mask,std::uint32_t aligned,std::uint32_t round,std::uint32_t increment) {
        mark(mask);
        flags().logic(gp()[0]&0x1ffu,4);
        mark(aligned);
        if(flags().zf)return;
        mark(round);
        gp()[0]=flags().logic(gp()[0]|0x1ffu,4);
        mark(increment);
        gp()[0]=flags().increment(gp()[0],4,false);
    }
    void finish(std::uint32_t pop_ebx,std::uint32_t pop_scratch,std::uint32_t ret) {
        mark(pop_ebx);
        gp()[3]=state_.pop();
        mark(pop_scratch);
        gp()[4]=flags().plus(gp()[4],0x120u,4);
        mark(ret);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cached_tags_tu15
