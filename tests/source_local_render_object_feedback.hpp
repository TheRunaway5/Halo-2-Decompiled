#pragma once
#include "halo2/source_multiplayer_render_history_tu15.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/cache.hpp"
#include <array>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace halo2::local_feedback_test {
using Memory=SourceRuntimeMemory;
using Word=std::uint32_t;
constexpr Word pool=0x81001,cache=0x81103,records=0xb0003,occupancy=0x81201;
constexpr Word rows=0x90005,first=0xa0003,last=0xa0201;
constexpr Word owner0=0xf1330000,owner4=0x80220004,token0=0x51000009,token4=0x50010007;

inline void require(bool condition) {
    if(!condition)throw std::runtime_error("Local object feedback validation or order differs");
}
inline void mount(Memory& m,Word at,std::size_t n) {
    m.mount(at,std::vector<std::byte>(n),Memory::Access::ReadWrite,"render feedback fixture");
}
template<class T> void put(Memory& m,Word at,T value) {
    m.write(at,std::as_bytes(std::span(&value,1)));
}
inline void table(Memory& m,Word pointer,Word count) {
    mount(m,0x4ecbd0,4);mount(m,pool,0x50);
    put(m,0x4ecbd0,pool);put(m,pool+0x20,count);put(m,pool+0x24,12u);
    put(m,pool+0x38,count);put(m,pool+0x44,pointer);
}
inline void fixture(Memory& m,bool display,bool split) {
    table(m,rows,6);
    if(split) {
        // No contiguous array spans both owners. The last unused header
        // has only its original salt, so a complete row would fault.
        mount(m,rows,48);mount(m,rows+48,14);
    } else mount(m,rows,72);
    mount(m,0x515f14,4);mount(m,0x4c6854,4);mount(m,cache,0x54);
    mount(m,occupancy,32);mount(m,records,65536);
    put(m,0x515f14,cache);put(m,0x4c6854,display?19u:18u);
    put(m,cache+0x20,256u);put(m,cache+0x24,256u);
    put(m,cache+0x44,records);put(m,cache+0x48,occupancy);
    auto attach=[&](Word owner,Word body,Word token) {
        const Word row=rows+12u*(owner&65535u);
        mount(m,body,0x130);
        put(m,row,std::uint16_t(owner>>16));put(m,row+6,std::uint16_t(0x130));
        put(m,row+8,body);put(m,body,owner^0x60010011u);
        put(m,body+0xcc,display?token:0xffffffffu);
        put(m,records+(token&65535u)*256u+4,owner);
    };
    attach(owner0,first,token0);attach(owner4,last,token4);
}
template<class F> void reject(F body) {
    try {body();}
    catch(const FormatError&){return;}
    throw std::runtime_error("Local object feedback accepted an invalid identity");
}
inline void verify(bool split) {
    Memory display,game;
    fixture(display,true,split);fixture(game,false,split);
    const SourceLocalRenderCacheTu15 sealed(display);
    SourceLocalDeferredNodesTu15 pending(game);pending.seal(game);require(!pending.size());
    put(display,rows,std::uint16_t{});put(display,first+0xcc,0u);
    using Fields=std::vector<Word>;
    const Fields all{cache+0x34,occupancy,last+0xcc,first+0xcc};
    Fields writes;
    const auto stage=[&](Word at,std::span<const std::byte> value) {
        if(at==first+0xcc || at==last+0xcc) {
            Word token{};require(value.size()==sizeof(token));
            std::memcpy(&token,value.data(),sizeof(token));
            require(token==(at==first+0xcc?token0:token4));
        }
        writes.push_back(at);
    };
    sealed.collect(game,stage);require(writes==all);writes.clear();
    // No alias into the validated header or link may cross an arbitrary
    // stage. A nested collect sees the command's actual updated token.
    auto alias=game.mutable_view(first+0xcc,4);
    sealed.collect(game,[&](Word at,std::span<const std::byte> value) {
        if(writes.empty()) {
            std::memcpy(alias.data(),&token0,4);
            sealed.collect(game,stage);
            require(writes==Fields{cache+0x34,occupancy,last+0xcc});writes.clear();
        }
        stage(at,value);
    });
    require(writes==Fields{cache+0x34,occupancy,last+0xcc});writes.clear();
    alias={};
    put(game,first+0xcc,0xffffffffu);
    const auto denied=[&] {
        reject([&]{sealed.collect(game,stage);});require(writes.empty());
    };
    put(game,rows,std::uint16_t(0x8012));denied();
    put(game,rows,std::uint16_t{});denied();
    put(game,rows,std::uint16_t(owner0>>16));
    put(game,rows+8,0u);denied();
    put(game,rows+8,last);denied();
    put(game,rows+8,first);
    put(game,rows+6,std::uint16_t(0xcf));denied();
    put(game,rows+6,std::uint16_t(0x130));
    put(game,pool+0x38,7u);denied();put(game,pool+0x38,6u);
    put(game,pool+0x24,16u);denied();put(game,pool+0x24,12u);
    if(detail::SourceRuntimeRenderFields::supported(game)) {
        detail::SourceRuntimeRenderFields temporary(game);
        temporary.claim(rows,2);
        put(game,rows,std::uint16_t(0x7013));denied();
        temporary.finish();
        sealed.collect(game,stage);require(writes==all);writes.clear();
    }
    // A topology guard already holds the policy registry. A read-only
    // feedback check here must never try to borrow write permission.
    unsigned nested{};
    source_runtime_register_topology_guard(game,&nested,[&](Word,std::size_t) {
        ++nested;sealed.collect(game,stage);
    });
    mount(game,0xa1000,8);
    source_runtime_unregister_topology_guard(game,&nested);
    require(nested==1 && writes==all);writes.clear();
    // Read-only reentry on an observed command store cannot reacquire
    // the active registry or create additional notifications.
    SourceRuntimeWriteSerial serial(game);
    unsigned observed{};
    source_runtime_register_write_observer(game,&observed,[&](Word,std::size_t) {
        ++observed;sealed.collect(game,stage);
    });
    put(game,first+0x40,11u);
    source_runtime_unregister_write_observer(game,&observed);
    require(observed==1 && serial.load()==1 && writes==all);
}
inline void deferred_evidence() {
    using Nodes=SourceLocalDeferredNodesTu15;
    constexpr Word deferred=1u<<30,flags=0x80000009u;
    Memory game,display;
    for(auto* m:{&game,&display}) {
        table(*m,rows,5);mount(*m,rows,60);
        for(const auto owner:{owner0,owner4}) {
            const Word row=rows+12u*(owner&65535u),body=owner==owner0?first:last;
            mount(*m,body,0x1b0);
            put(*m,row,std::uint16_t(owner>>16));put(*m,row+6,std::uint16_t(0x1b0));
            put(*m,row+8,body);put(*m,body,owner^7u);put(*m,body+4,flags|deferred);
            put(*m,body+0x10c,0x01300020u); // previous orientations
            put(*m,body+0x110,0x01500020u); // current orientations
            put(*m,body+0x114,0x01700034u); // WORLD
        }
    }
    const Nodes before(game);
    Nodes receipt(display);
    put(display,first+4,flags);
    put(display,first+0x16f,std::byte{0x82});
    Nodes::Evidence serial;
    serial.sample(before,display);
    require(serial.samples==1 && serial.pending==2 && serial.completed==1 && serial.bytes==32);
    receipt.seal(display);
    receipt.collect(game,[&](Word at,auto value){game.write(at,value);});
    SourceRuntimeWriteSerial writes(game);
    const auto digest=[&] {
        Nodes::Evidence actual;
        actual.sample(before,game);
        return actual.order;
    };
    require(digest()==serial.order && writes.load()==0);
    put(game,first+0x16f,std::byte{0x83});require(digest()!=serial.order);
    put(game,first+0x16f,std::byte{0x82});
    put(game,first+0x130,1u);put(game,first+0x170,2u);require(digest()==serial.order);
    put(game,first+4,flags^1u);require(digest()!=serial.order);
    put(game,first+4,flags);
    put(game,last+4,flags);require(digest()!=serial.order);
    put(game,last+4,flags|deferred);
    const auto once=serial;
    // The earlier sorted object remains pending. Reject a stale second
    // object without exposing a partial sample or changing the command.
    put(game,rows,std::uint16_t(0x8012));
    reject([&]{serial.sample(before,game);});
    put(game,rows,std::uint16_t(owner0>>16));
    reject([&]{serial.sample(receipt,game);});
    require(serial.samples==once.samples && serial.order==once.order);
    const Nodes second(game);
    serial.sample(second,game);
    require(serial.samples==2 && serial.completed==1 && serial.pending==3 && serial.bytes==32);
    Nodes::Evidence reverse;
    reverse.sample(second,game);reverse.sample(before,game);require(reverse.order!=serial.order);
    put(game,last+4,flags);
    const auto prior=serial.order;
    serial.sample(Nodes(game),game);
    require(serial.order!=prior && serial.samples==3 && serial.pending==3);
}
inline void run() {
    deferred_evidence();
    verify(false);verify(true);
    Memory invalid;
    table(invalid,rows,65536);mount(invalid,rows,12u*65536u);
    put(invalid,rows+12u*65535u,std::uint16_t(0xffff));
    reject([&]{SourceLocalDeferredNodesTu15 pending(invalid);});
    Memory zero;
    table(zero,0,1);mount(zero,0,12);
    put(zero,0,std::uint16_t(1));
    reject([&]{SourceLocalDeferredNodesTu15 pending(zero);});
    Memory sparse;
    table(sparse,0x90ff2,2);
    sparse.reserve(0x90000,8192,4096,"partial header pages");
    sparse.commit(0x90000,std::vector<std::byte>(4096));
    // The second row's salt ends on the final committed byte. An empty
    // slot needs no body. A live slot faults on its original operand.
    SourceLocalDeferredNodesTu15 pending(sparse);
    put(sparse,0x90ffe,std::uint16_t{1});
    try {SourceLocalDeferredNodesTu15 invalid(sparse);}
    catch(const std::out_of_range&){return;}
    throw std::runtime_error("Local object feedback skipped an unmapped active row");
}
}
