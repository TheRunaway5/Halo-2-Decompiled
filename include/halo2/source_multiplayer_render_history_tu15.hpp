#pragma once
#include "halo2/source_runtime_memory.hpp"
#include <array>
#include <functional>
#include <vector>

namespace halo2 {
// An immutable receipt for one completed local render cache. No source span
// or borrowed simulation pointer survives the display's collection scope.
// Payload and salted links are validated together on the command executor.
using SourceLocalViewFieldTu15=std::function<void(std::uint32_t,std::span<const std::byte>)>;
class SourceLocalRenderCacheTu15 final {
    using Word=std::uint32_t;
    struct Link {Word owner,body,definition,token;};
    Word header_,records_,bits_,objects_,frame_;
    std::array<std::byte,14> allocator_;
    std::array<std::byte,32> occupancy_;
    std::vector<std::byte> payload_;
    std::vector<Link> links_;
public:
    explicit SourceLocalRenderCacheTu15(const SourceRuntimeMemory& display);
    void collect(const SourceRuntimeMemory& simulation,const SourceLocalViewFieldTu15& stage) const;
};

// BF640 may complete a deferred orientation bank. BC380/1D38A0 copies
// that bank into the next animation crossfade. Snapshot only pending owners
// before the view and only completed ones after all temporary poses retire.
class SourceLocalDeferredNodesTu15 final {
    using Word=std::uint32_t;
    struct Pending {
        Word owner,body,definition;
        std::array<Word,8> blocks;
    };
    struct Completed {
        Pending object;
        std::vector<std::byte> orientations;
    };
    std::vector<Pending> pending_;
    std::vector<Completed> completed_;
    bool sealed_{};
public:
    // Verification only. Sample the actual command bank after each display,
    // including on the serial route where no feedback packet is produced.
    struct Evidence {
        std::uint64_t samples{},pending{},completed{},bytes{},order=14695981039346656037ull;
        void sample(const SourceLocalDeferredNodesTu15& before,const SourceRuntimeMemory& command);
    };
    explicit SourceLocalDeferredNodesTu15(const SourceRuntimeMemory& display);
    void seal(const SourceRuntimeMemory& display);
    std::size_t size() const {return completed_.size();}
    void collect(const SourceRuntimeMemory& simulation,const SourceLocalViewFieldTu15& stage) const;
};

// Stage the recipient's actual native renderer owners into a separately
// prepared complete multiplayer world. No object allocation, visibility,
// resource completion or model choice is supplied. The enclosing authority
// transaction holds both banks quiescent and discards a rejected replacement.
void source_stage_multiplayer_render_history_tu15(const SourceRuntimeMemory &current,
    SourceRuntimeMemory &replacement);
}
