#pragma once
#include "halo2/effect_light_draw.hpp"
#include "halo2/effect_light.hpp"

namespace halo2 {
struct ResidentSpherePass;
namespace pstencil {class SharedLightMaterials;}
struct SourceModelEffectLightDrawInput {
    std::uint32_t object=0xffffffffu,light=0xffffffffu,shader=0xffffffffu;
    unsigned part{},shader_lod{},pass{},vertex_class{};
    MenuWorldSourceTopology topology{};
    std::optional<MenuWorldSourceIndexRange> range;
    std::span<const std::array<float,12>> palette;
    EffectLightUniforms uniforms;
    MenuWorldSourceConstants constants{};
    MenuWorldRasterPacket raster;
    std::array<float,4> clip_range{};
    std::array<float,2> fog_parameters{};
};
// Resident layer12/implementation1 binding for an actual selected model
// section. Preload before Renderer creation. Collector, receiver admission,
// shared sorting, selected ranges and current palettes remain caller owners.
// Local classes consume unchanged bone-index/weight streams and actual c50
// palettes. This consumer does not create live skinned receiver ownership.
class SourceModelEffectLights {
    struct Impl;
public:
    // Produced after binding actual geometry and copying its palette.
    // A worker can complete the image-free resident pass without access
    // to live model nodes, the command arena or the display owner.
    class Packet {
        friend class SourceModelEffectLights;
        std::shared_ptr<const Impl> owner_;
        const ResidentSpherePass* sphere_; // Stable entry held by owner_.
        MenuWorldSourceBinding source_;
        std::uint32_t light_,shader_;
        unsigned lod_,pass_;
        EffectLightUniforms uniforms_;
        MenuWorldRasterPacket raster_;
        std::array<float,4> clip_;
        std::array<float,2> fog_;
        Packet(std::shared_ptr<const Impl>,const ResidentSpherePass&,
               MenuWorldSourceBinding,const SourceModelEffectLightDrawInput&);
    public:
        EffectLightRawDraw complete() const;
        std::uint32_t object() const {return source_.owner().generation.value();}
    };
    SourceModelEffectLights(const Cache&,Mesh&,std::uint32_t render_model,unsigned section,
        std::span<const std::uint32_t> lights);
    SourceModelEffectLights(const Cache&,Mesh&,std::uint32_t render_model,unsigned section,
        std::span<const std::uint32_t> lights,std::shared_ptr<pstencil::SharedLightMaterials>);
    ~SourceModelEffectLights();
    SourceModelEffectLights(const SourceModelEffectLights&)=delete;
    SourceModelEffectLights& operator=(const SourceModelEffectLights&)=delete;
    EffectLightRawDraw draw(const SourceModelEffectLightDrawInput&)const;
    // Display owner only. Admit any new color shift before dispatch.
    std::optional<Packet> prepare(const SourceModelEffectLightDrawInput&,MenuWorldSourceBindingCache&);
    const std::vector<std::string>& unavailable()const;
private:
    std::shared_ptr<Impl> impl_;
};

// One camera owns a single ordered stream of immediate BSP draws and
// deferred model work. The caller joins it before retiring the map cache.
class SourceModelLightBatch {
    struct Item {
        std::size_t before;
        SourceModelEffectLights::Packet packet;
        std::vector<MenuWorldSourceIndexRange> ranges;
        std::uint32_t identity,definition;
        Vec3 position;
    };
    std::vector<Item> items_;
    std::size_t ranges_{};
    template<class Draw> std::vector<EffectLightRawDraw> ordered(std::span<Draw>) const;
public:
    std::size_t size() const noexcept {return items_.size();}
    std::size_t ranges() const noexcept {return ranges_;}
    void add(std::size_t before,SourceModelEffectLights::Packet,
             std::vector<MenuWorldSourceIndexRange>,std::uint32_t,std::uint32_t,Vec3);
    template<class Count> void count_models(Count count) const {
        for(const auto& item:items_)count(item.packet.object(),item.ranges.size());
    }
    std::vector<EffectLightRawDraw> complete(std::vector<EffectLightRawDraw> immediate) const;
    // Keep the sealed prefix intact until an early camera job is accepted.
    // An arithmetic retry may have to emit this exact stream again.
    std::vector<EffectLightRawDraw> replay(std::span<const EffectLightRawDraw> immediate) const;
};
}
