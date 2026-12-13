#define SDL_MAIN_HANDLED
#include "halo2/renderer.hpp"
#include "halo2/source_frustum_camera.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace halo2;
namespace fs = std::filesystem;
using Pixel = std::array<unsigned char, 3>;
using Image = std::vector<Pixel>;
constexpr int width = 320, height = 240;
constexpr int top = 72, bottom = 168, stripe = 8;
constexpr int world_left = 32, foreground_left = 192, panel_width = 96;

void require(bool ok, const std::string& message) {
    if (!ok) throw FormatError(message);
}

struct Capture {
    fs::path file;
    Capture() {
        const char* scratch = std::getenv("HALO2_TEST_SCRATCH");
        require(scratch && *scratch, "Run this test with CTest or tools/run_test.py");
        file = fs::path(scratch) / "object-motion-blur" / "frame.ppm";
        require(fs::create_directory(file.parent_path()), "Expected a private capture directory");
    }
    ~Capture() {
        std::error_code ignored;
        fs::remove(file, ignored);
        fs::remove(file.parent_path(), ignored);
    }
    Image read() const {
        std::ifstream stream(file, std::ios::binary);
        std::string type;
        int w{}, h{}, maximum{};
        stream >> type >> w >> h >> maximum;
        require(type == "P6" && w == width && h == height && maximum == 255 && stream.get() == '\n',
            "Unexpected motion blur capture format or extent");
        Image image(width * height);
        stream.read(reinterpret_cast<char*>(image.data()), std::streamsize(image.size() * sizeof(Pixel)));
        require(bool(stream), "Incomplete motion blur capture");
        return image;
    }
};

// Look along +X with +Z up. The two independent lenses place the panels at
// known integer pixel edges. Only the submitted position changes between frames.
void stripes(std::vector<Vertex>& out, int left, int count, float depth, float angle, int shift) {
    const float units = 2.f * depth * std::tan(angle * .5f) / height;
    for (int n = 0; n < count; ++n) {
        const float tint = float(n % 2);
        for (const auto uv : std::array{Vec2{0, 0}, Vec2{1, 0}, Vec2{1, 1},
                                        Vec2{0, 0}, Vec2{1, 1}, Vec2{0, 1}}) {
            const float x = left + (n + uv.x) * stripe;
            const float y = top + uv.y * (bottom - top);
            Vertex v{};
            v.source_local_position = {depth, (width / 2 - x) * units, (height / 2 - y) * units};
            v.position = v.source_local_position;
            v.position.y -= shift * units;
            v.color = {tint, tint, tint};
            v.uv = uv;
            v.source_section = 0;
            v.source_part = 0;
            out.push_back(v);
        }
    }
}

void verify(const Image& moving, const Image& stopped, const std::string& label) {
    std::array<unsigned, 2> darkened{}, brightened{};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int index = y * width + x;
            const unsigned side = x >= width / 2;
            const int local = x - (side ? foreground_left : world_left);
            if (local < 0 || local >= panel_width || y < top || y >= bottom) {
                if (moving[index] != stopped[index])
                    throw FormatError(label + " blur leaked outside an owner at " +
                        std::to_string(x) + "," + std::to_string(y));
                continue;
            }
            const int base = stopped[index][0], value = moving[index][0];
            const bool white = (local / stripe) % 2;
            if (white ? base < 200 : base > 40)
                throw FormatError(label + " stopped stripe did not match its lens at " +
                    std::to_string(x) + "," + std::to_string(y) + " channel=" + std::to_string(base));
            darkened[side] += white && value + 8 < base;
            brightened[side] += !white && value > base + 8;
        }
    }
    for (unsigned side = 0; side < 2; ++side) {
        const auto name = label + (side ? " first-person" : " world");
        std::cout << name << " darkened=" << darkened[side] << " brightened=" << brightened[side] << '\n';
        constexpr unsigned minimum = panel_width * (bottom - top) / 8;
        require(darkened[side] > minimum && brightened[side] > minimum, name + " stripes did not soften");
    }
}

void exercise(Renderer& renderer, const Capture& capture, bool w_depth) {
    ModelView view{};
    view.full_surface = true;
    view.width = 640;
    view.height = 480;
    view.camera.oriented = true;
    const float world_angle = 2.f * std::atan(1.f), foreground_angle = 2.f * std::atan(.5f);
    view.camera.projection_vertical_angle = world_angle;
    view.foreground_projection_vertical_angle = foreground_angle;
    if (w_depth) {
        view.atmosphere.emplace();
        view.atmosphere->bloom = {1, .9f, 0, 0};
        view.projection_clip_planes = Vec2{.015625f, 256.f};
        const auto constants = [&](float angle, bool foreground) {
            SourceFrustumProjectionInput lens;
            lens.outer = lens.safe = {0, 0, height, width};
            lens.projection_angle = angle;
            const auto bank = source_view_projection({{}, view.camera.forward, view.camera.up,
                view.projection_clip_planes->x, view.projection_clip_planes->y, {},
                source_frustum_projection(lens).projection_program});
            return source_view_shader_constants(bank, view.projection_clip_planes->y, foreground);
        };
        auto& source = view.source_view_shader_constants.emplace();
        source.world = constants(world_angle, false);
        source.reflection = source.world;
        const auto foreground = constants(foreground_angle, true);
        std::copy_n(foreground.begin(), 4, source.foreground.begin());
    }

    const auto frame = [&](int offset) {
        std::vector<Vertex> world, foreground;
        stripes(world, world_left, panel_width / stripe, 2.f, world_angle, offset);
        // Moving unowned geometry before the first-person model must stay sharp.
        stripes(foreground, 144, 4, .25f, foreground_angle, offset / 2);
        const auto first = foreground.size();
        stripes(foreground, foreground_left, panel_width / stripe, .375f, foreground_angle, -offset);
        ModelObjectDraw object{};
        object.source_object = 0xe0010002u;
        object.vertices = world;
        const ForegroundMotionRange range{first, foreground.size() - first, 0xe0020003u, 21, 22, 1};
        if (w_depth) {
            view.vertices = world;
            view.object_motion_owners = {&object, 1};
        } else {
            view.objects = {&object, 1};
        }
        view.foreground = foreground;
        view.foreground_motion_ranges = {&range, 1};
        for (int attempt = 0; attempt < 4; ++attempt)
            if (renderer.draw(view.camera, capture.file, {}, false, {}, {}, {}, {&view, 1}))
                return capture.read();
        throw FormatError("Motion blur frame did not submit");
    };

    // Warm the render pipelines before seeding history. Slow first submissions
    // can legitimately cross the renderer's discontinuity timeout.
    frame(-24);
    frame(-24);
    const auto moving = frame(0);
    const auto stopped = frame(0);
    verify(moving, stopped, w_depth ? "W-depth" : "Z-depth");
    if (!Renderer::object_motion_blur_requested()) {
        auto settings = renderer.display_settings();
        settings.object_motion_blur = false;
        renderer.display_settings(settings);
        frame(-24);
        require(frame(0) == stopped, "Disabled object blur changed the sharp frame");
        settings.object_motion_blur = true;
        renderer.display_settings(settings);
        frame(-24);
        ++view.object_motion_camera_epochs[0];
        require(frame(0) == stopped, "Camera cut retained motion across drawing spaces");
    }
}
}

int main(int argc, char** argv) try {
    require(argc == 2, "Expected the renderer shader directory");
#if defined(__linux__)
    if (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY")) return 77;
#endif
    Capture capture;
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) throw FormatError(SDL_GetError());
    struct Quit { ~Quit() { SDL_Quit(); } } quit;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("First-person object blur", 0, 0, width, height,
            SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN), SDL_DestroyWindow);
    require(bool(window), SDL_GetError());

    Mesh mesh;
    mesh.vertices.resize(3);
    mesh.materials.emplace_back().diffuse = {1, 1, 11, {std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}}};
    BspAtmosphere atmosphere;
    atmosphere.gradient = mesh.materials.front().diffuse;
    Renderer renderer(window.get(), mesh, true, {}, nullptr, {}, nullptr, argv[1]);
    auto display = renderer.display_settings();
    display.object_motion_blur = true;
    renderer.display_settings(display);
    exercise(renderer, capture, false);
    renderer.scene_bsp_atmosphere(atmosphere);
    exercise(renderer, capture, true);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
