#pragma once
#include "halo2/object_sky_lighting.hpp"
#include "halo2/path_tracing/geometry.hpp"
#include "halo2/path_tracing/scene.hpp"

// BSP 1 contains the ceremony bridge, including the overhead panes, side
// glazing, interior glass railings and the powered display behind the podium.
inline void cairo_window_source_fixture(const Cache& cache) {
    const auto bridge=cache.load_bsp(1);
    const auto& materials=bridge.materials;
    constexpr std::string_view exterior="scenarios\\shaders\\human\\military\\glass\\glass_basic_bridge";
    constexpr std::string_view interior="scenarios\\shaders\\human\\military\\glass\\glass_interior";
    std::vector<bool> used(materials.size());
    for(const auto& v:bridge.vertices)used.at(v.material)=true;
    unsigned slots=0,rails=0,displays=0,hull=0;
    for(std::size_t i=0;i<materials.size();++i)if(used[i]) {
        const auto& m=materials[i];
        const bool glass=m.name==exterior || m.name==interior;
        if(pt::clear_window(m)!=glass || (glass && pt::ray_material(m)))
            throw FormatError("Cairo window changed closest-hit visibility: "+m.name);
        if(m.name==exterior)++slots;
        if(m.name==interior)++rails;
        if(m.name.ends_with("\\glass_interior_holoscreen")) {
            if(!pt::glow_material(m))throw FormatError("Cairo window filter removed the powered display");
            ++displays;
        }
        if(m.name.ends_with("\\panel_mech_ext_window")) {
            if(!pt::traces_material(m))throw FormatError("Cairo hull was mistaken for a transparent window");
            ++hull;
        }
    }
    const auto count=pt::bsp_window_triangles(bridge.vertices,materials);
    if(slots!=7 || !rails || !displays || !hull || count!=816)
        throw FormatError("Cairo lost exterior glass or counted interior glazing as an opening");

    // Admit the real geometry before replacing texture data. These rays
    // test the original triangle positions and material slots. No alpha
    // coverage is needed on the solid bridge framing.
    std::vector<Vertex> admitted,panes;
    pt::append_secondary_geometry(admitted,bridge.vertices,materials);
    for(const auto& v:bridge.vertices)if(materials[v.material].name==exterior)panes.push_back(v);
    if(panes.size()!=3*count || pt::bsp_window_triangles(admitted,materials))
        throw FormatError("Cairo pane geometry leaked into the ray scene");
    std::vector<Material> flat(materials.size());
    for(auto& m:flat)m.diffuse={1,1,11,{std::byte{255},std::byte{255},std::byte{255},std::byte{255}}};
    const auto windows=pt::build_scene(panes,flat);
    const auto world=pt::build_scene(admitted,flat);
    const auto sky=cache.load_object_sky_lighting(0);
    if(!sky)throw FormatError("Missing Cairo sky");
    const auto sun=object_sky_light_frame(*sky).incident;
    // Sample a clear pane, a mullion, then a pane with framing behind it.
    // The latter ray must travel beyond its glass intersection.
    struct Probe {Vec3 origin;float glass,frame;};
    for(const auto& probe:std::array{Probe{{53,-2,8.15f},6.528f,0},Probe{{54,0,8.15f},0,7.585f},
                                    Probe{{57,-1,8.15f},11.225f,11.399f}}) {
        pt::Hit pane{},solid{};
        const bool crossed=pt::intersect(windows,probe.origin,sun,1024,pane);
        const bool blocked=pt::intersect(world,probe.origin,sun,1024,solid);
        if(crossed!=(probe.glass>0) || (crossed && std::abs(pane.distance-probe.glass)>.01f))
            throw FormatError("Cairo sun path missed its reference window geometry");
        if(blocked!=(probe.frame>0) || (blocked && std::abs(solid.distance-probe.frame)>.01f))
            throw FormatError("Cairo sun no longer distinguishes glass from its metal framing");
        if(blocked && !materials[world.triangles[solid.triangle].metadata[0]].name.ends_with("\\panel_strips_unpainted"))
            throw FormatError("Cairo sun hit an unexpected occluder");
    }
    std::cout<<"Cairo BSP 1 verified "<<count<<" window triangles and three sun paths\n";
}
