#pragma once

#include "local_scene_projection.hpp"
#include "halo2/cache.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace halo2 {

// The first listener may consume sound variation before weather. Hand the
// resulting stream to the display once. Each split viewport continues that
// same stream. The next sound operation consumes the completed word.
class LocalWeatherRandom final {
    std::uint32_t before_,value_;
    unsigned views_,next_{};
public:
    LocalWeatherRandom(unsigned views,std::uint32_t after_ambience)
        :before_(after_ambience),value_(after_ambience),views_(views) {
        if(!views_ || views_>4)throw FormatError("Invalid local weather view count");
    }
    std::uint32_t& visit(unsigned view) {
        if(view!=next_ || view>=views_)throw FormatError("Out-of-order local weather visit");
        ++next_;
        return value_;
    }
    bool accept(std::uint32_t& auxiliary) {
        if(!views_ || next_!=views_ || auxiliary!=before_)
            throw FormatError("Stale or incomplete weather random stream");
        views_=0;
        auxiliary=value_;
        return before_!=value_;
    }
};

// A temporary WORLD relocation uses 14D0E0. Its undo journal restores
// exactly the words that relocation touched. Later shadow queries can mark
// other clusters. The restored counter and *all* surviving marks are the
// input to the next native traversal, even when it reuses a counter value.
// Never infer the next stamp or union the two banks' visited sets.
class LocalClusterVisits final {
    static constexpr std::uint32_t active=0x4f3ce1u,epoch=0x4f3ce4u,marks=0x4f3ce8u;
    static constexpr unsigned count=512;
    static_assert(marks+count*4u==0x4f44e8u); // Next byte is the private instance guard.
    std::uint16_t bsp_;
    std::array<std::byte,4> counter_;
    std::array<std::byte,count*4> visited_;
    static std::uint16_t idle_bsp(const SourceRuntimeMemory& bank) {
        const auto bsp=Bytes(bank.view(0x474c24u,2)).u16(0);
        if(bsp==0xffffu || bank.view(active,1)[0]!=std::byte{})
            throw FormatError("Local cluster feedback requires an idle BSP traversal");
        return bsp;
    }
public:
    // A command-side verification sample, independent of feedback staging.
    // The serial and isolated owners must expose the same counter and all
    // surviving marks in the same order, including repeated displays.
    struct Evidence {
        std::uint64_t samples{},missing{},busy{},ahead{},next{},order=14695981039346656037ull;
        void sample(const SourceRuntimeMemory* bank) noexcept {
            const auto word=[&](std::uint32_t value){order=(order^value)*1099511628211ull;};
            const auto absent=[&]{++missing;word(1u);};
            if(!bank)return absent();
            const auto identity=bank->try_read_view(0x474c24u,2);
            if(!identity)return absent();
            const auto bsp=Bytes(*identity).u16(0);
            if(bsp==0xffffu)return absent();
            const auto guard=bank->try_read_view(active,1);
            if(!guard)return absent();
            if((*guard)[0]!=std::byte{}){++busy;word(2u);word(bsp);return;}
            const auto counter=bank->try_read_view(epoch,4);
            const auto cells=bank->try_read_view(marks,count*4u);
            if(!counter || !cells)return absent();
            const auto current=Bytes(*counter).u32(0);
            ++samples;word(0u);word(bsp);word(current);
            const Bytes visits(*cells);
            for(unsigned i=0;i<count;++i) {
                const auto mark=visits.u32(i*4u);
                word(mark);
                // Count later stamps modulo 2^32 without assuming a signed
                // ordering at rollover. Hash even ambiguous or stale words.
                const std::uint32_t distance=mark-current;
                ahead+=distance && distance<0x80000000u;
                next+=distance==1u;
            }
        }
    };
    explicit LocalClusterVisits(const SourceRuntimeMemory& display):bsp_(idle_bsp(display)) {
        display.read(epoch,counter_);
        display.read(marks,visited_);
    }
    template<class Collect>
    void collect(const SourceRuntimeMemory& command,Collect stage) const {
        if(idle_bsp(command)!=bsp_)
            throw FormatError("Local cluster feedback crossed a BSP change");
        stage(epoch,std::span(counter_));
        stage(marks,std::span(visited_));
    }
};

// 172200 returns one retained 0x358-byte camera record per local player.
// publish_observer supplies its position and 174BF0 lens scale. No controls,
// displacement history, camera scratch or other observers cross with it.
class LocalDisplayObservers {
    using Word=std::uint32_t;
    static Word value(const SourceRuntimeMemory& m,Word at) {return Bytes(m.view(at,4)).u32(0);}
    static Word record(const SourceRuntimeMemory& m,unsigned view,Word& player) {
        if(view>=4 || Bytes(m.view(0x474c24u,2)).u16(0)==0xffffu)
            throw FormatError("Local observer lost its camera or BSP");
        const auto locals=value(m,0x4f54f0u);
        if(!locals || locals>0xffffffe4u ||
           (player=value(m,locals+0xcu+view*4u))==0xffffffffu)
            throw FormatError("Local observer lost its original player");
        return 0x4f655cu+view*0x358u;
    }
    unsigned mask_{};
public:
    void published(unsigned view) {
        if(view>=4 || (mask_&(1u<<view)))
            throw FormatError("Local observer was published twice or outside its view");
        mask_|=1u<<view;
    }
    unsigned mask() const {return mask_;}
    class Completed {
        struct Camera {
            Word address{},player{};
            std::uint16_t bsp{};
            std::array<std::byte,12> position{};
            std::array<std::byte,4> scale{};
        };
        std::array<Camera,4> cameras_{};
        unsigned mask_{};
    public:
        Completed(const SourceRuntimeMemory& display,unsigned mask):mask_(mask) {
            for(unsigned view=0;view<cameras_.size();++view)if(mask_&(1u<<view)) {
                auto& camera=cameras_[view];
                camera.address=record(display,view,camera.player);
                camera.bsp=Bytes(display.view(0x474c24u,2)).u16(0);
                display.read(camera.address,camera.position);
                display.read(camera.address+0x50u,camera.scale);
            }
        }
        unsigned mask() const {return mask_;}
        template<class Collect>
        void collect(const SourceRuntimeMemory& command,Collect stage) const {
            for(unsigned view=0;view<cameras_.size();++view)if(mask_&(1u<<view)) {
                const auto& camera=cameras_[view];
                Word player;
                if(record(command,view,player)!=camera.address || camera.player!=player ||
                   Bytes(command.view(0x474c24u,2)).u16(0)!=camera.bsp)
                    throw FormatError("Local observer changed player or BSP before feedback");
            }
            for(const auto& camera:cameras_)if(camera.address) {
                stage(camera.address,std::span(camera.position));
                stage(camera.address+0x50u,std::span(camera.scale));
            }
        }
    };
    Completed seal(const SourceRuntimeMemory& display) const {return {display,mask_};}
};

// TU1.5 14172/1417C/ADC publish one 64-bit stamp only after a submitted
// frame. In particular, a command overlapped with GPU submission (including
// decal placement in 181DA0) still sees the previous successful frame.
class LocalDisplayStamp {
    static constexpr std::uint32_t address=0x4922c0u;
    static std::uint64_t read(const SourceRuntimeMemory& m) {
        const Bytes bytes(m.view(address,8));
        return bytes.u32(0) | std::uint64_t(bytes.u32(4))<<32;
    }
    const std::uint64_t before_;
public:
    explicit LocalDisplayStamp(const SourceRuntimeMemory& command):before_(read(command)) {}
    LocalSceneFields finish(const SourceRuntimeMemory& command,const SourceRuntimeMemory& display,
                            bool submitted) const {
        if(read(command)!=before_ || read(display)!=before_+std::uint64_t(submitted))
            throw FormatError("Local display stamp escaped the completed lens submission");
        LocalSceneFields result;
        if(submitted)result.add(address,display.view(address,8));
        return result;
    }
};
} // namespace halo2
