#include "rendering/renderer/object_motion_blur_history.hpp"
#include <iostream>

namespace {
using namespace halo2;
constexpr std::uint32_t moving_owner = 0xe0010002;
constexpr std::uint32_t still_owner = 0xe0020005;

void require(bool condition, const char* message) {
    if (!condition) throw FormatError(message);
}

std::array<Vertex, 3> triangle(float offset, std::uint32_t section = 0) {
    std::array<Vertex, 3> vertices{};
    vertices[1].source_local_position.x = 1;
    vertices[2].source_local_position.y = 1;
    for (auto& vertex : vertices) {
        vertex.position = vertex.source_local_position;
        vertex.position.x += offset;
        vertex.source_section = section;
        vertex.source_part = 0;
    }
    return vertices;
}

ModelObjectDraw draw(std::span<const Vertex> vertices, std::optional<std::uint32_t> owner) {
    ModelObjectDraw result{};
    result.vertices = vertices;
    result.source_object = owner;
    return result;
}

void check_world_history() {
    ObjectMotionBlurHistory history;
    const auto first = triangle(1), second = triangle(2), third = triangle(3), stationary = triangle(6);
    auto objects = std::array{draw(first, moving_owner), draw(stationary, still_owner)};
    require(history.update(10, false, objects).empty(), "First frame emitted object motion");
    objects = {draw(stationary, still_owner), draw(second, moving_owner)};
    const std::array<unsigned, 1> kernels{7};
    const auto motion = history.update(11, false, objects, {}, kernels);
    require(motion.size() == 3 && motion[0].current.x == 2 && motion[0].previous.x == 1 &&
        motion[1].current.x == 3 && motion[1].previous.x == 2 && motion[0].source_raster,
        "Reordered owners lost motion, or stationary geometry entered the pass");
    require(history.update(12, false, objects).empty(), "Unchanged WORLD geometry produced camera motion");

    objects[1] = draw(third, moving_owner);
    require(history.update(14, false, objects).empty(), "A skipped frame reused stale motion history");
    objects[1] = draw(first, moving_owner);
    require(history.update(15, true, objects).empty(), "A camera cut reused stale motion history");
    objects[1] = draw(second, moving_owner);
    require(history.update(16, false, objects).size() == 3, "A camera cut failed to seed new history");
    objects[1] = draw(third, moving_owner + 0x10000u);
    require(history.update(17, false, objects).empty(), "A recycled object slot matched an older salt");

    auto altered = third;
    altered[1].source_local_position.z = 1;
    objects[1] = draw(altered, moving_owner + 0x10000u);
    require(history.update(18, false, objects).empty(), "Changed source topology reused old vertex positions");

    objects[1] = draw(first, std::nullopt);
    require(history.update(19, false, objects).empty(), "Unowned or static world geometry entered motion history");
    objects[1] = draw(second, moving_owner + 0x10000u);
    require(history.update(20, false, objects).empty(), "Reappearing geometry reused a missing owner's pose");
    const auto duplicate = std::array{draw(third, moving_owner + 0x10000u)};
    objects[1] = duplicate[0];
    require(history.update(21, false, objects, duplicate).empty(), "A duplicate owner received ambiguous motion");
    objects[1] = draw(first, moving_owner + 0x10000u);
    require(history.update(22, false, objects).empty(), "An ambiguous prior owner seeded motion history");

    auto stippled = first;
    for (auto& vertex : stippled) vertex.source_stipple_level = 8;
    objects[1] = draw(stippled, moving_owner + 0x10000u);
    require(history.update(23, false, objects).empty(), "Changed stipple pattern reused old motion");
    for (auto& vertex : stippled) vertex.position.x += 1;
    require(history.update(24, false, objects).empty(), "Partially covered geometry entered the motion pass");
}

void check_selected_sections() {
    ObjectMotionBlurHistory history;
    const auto first = triangle(1, 3), second = triangle(2, 3), third = triangle(3, 3);
    const auto stationary = triangle(7, 6);
    const std::array<std::uint32_t, 3> moving_ordinals{10, 11, 12}, stationary_ordinals{100, 101, 102};
    auto selected = [&](const auto& vertices, auto& ordinals) {
        auto result = draw(vertices, std::nullopt);
        result.source_model_selection = SourceModelDepthSelection{moving_owner, 30, 31, 1, nullptr, 0, ordinals};
        return result;
    };
    auto objects = std::array{selected(first, moving_ordinals), selected(stationary, stationary_ordinals)};
    require(history.update(0, false, objects).empty(), "Initial selected sections emitted motion");
    objects = {selected(stationary, stationary_ordinals), selected(second, moving_ordinals)};
    require(history.update(1, false, std::span(objects).first(1), std::span(objects).last(1)).size() == 3,
        "Supplemental submissions or distinct sections of one owner lost motion");
    const std::array<std::uint32_t, 3> reordered{11, 10, 12};
    objects[1] = selected(third, reordered);
    require(history.update(2, false, objects).empty(), "Different source ordinals reused previous vertices");
    objects[1] = selected(first, reordered);
    objects[1].source_model_selection->lod = 2;
    require(history.update(3, false, objects).empty(), "An LOD switch reused previous vertices");
}

void check_shared_world() {
    ObjectMotionBlurHistory history;
    auto body = triangle(0), primary = triangle(1), secondary = triangle(2), other = triangle(3);
    auto shared = std::array{draw(body, moving_owner), draw(primary, moving_owner + 1),
        draw(secondary, moving_owner + 2)};
    auto object = draw(other, still_owner);
    auto frame = [&](unsigned n) { return history.update(n, false, std::span(&object, 1), shared); };
    require(frame(1).empty(), "Shared bank emitted initial motion");
    body = triangle(1);
    primary = triangle(2);
    secondary = triangle(3);
    require(frame(2).size() == 9, "Body or carried models missing from world motion");
    for (auto& draw : shared) ++draw.object_motion_epoch;
    body = triangle(31);
    primary = triangle(32);
    secondary = triangle(33);
    other = triangle(4);
    const auto unrelated = frame(3);
    require(unrelated.size() == 3 && unrelated[0].previous.x == 3 && unrelated[0].current.x == 4,
        "Teleport smeared across the cut or interrupted an unrelated object's motion");
    body = triangle(32);
    require(frame(4).size() == 3, "Teleport did not seed a new body pose");
    shared[0].camouflage = 0.6f;
    body = triangle(33);
    require(frame(5).empty(), "Cloaked geometry emitted motion");
    shared[0].camouflage.reset();
    body = triangle(34);
    require(frame(6).empty(), "Cloaked pose carried over after reveal");
}

void check_first_person() {
    ObjectMotionBlurHistory history;
    ModelView view{};
    view.camera.oriented = true;
    // Extra geometry before the hands models a shield copy. Each hand can
    // have the same source owner, model and vertex ordinals.
    std::array<Vertex, 15> bank{};
    std::array ranges{ForegroundMotionRange{3, 3, moving_owner, 12, 13, 0},
        ForegroundMotionRange{6, 3, still_owner, 40, 41, 1},
        ForegroundMotionRange{9, 3, moving_owner, 12, 13, 2},
        ForegroundMotionRange{12, 3, still_owner + 1, 40, 41, 3}};
    view.foreground = bank;
    view.foreground_motion_ranges = ranges;
    const auto place = [&](unsigned start, float x) {
        const auto t = camera_transform(view.camera.position, view.camera.forward, view.camera.up);
        auto vertices = triangle(x);
        for (auto& vertex : vertices) {
            const auto p = vertex.position;
            vertex.position = t.position + t.basis[0] * p.x + t.basis[1] * p.y + t.basis[2] * p.z;
        }
        std::ranges::copy(vertices, bank.begin() + start);
    };
    auto frame = [&](unsigned n, bool cut = false) { return history.update_foreground(n, cut, view); };
    for (unsigned i = 0; i < 5; ++i) place(3 * i, i);
    require(frame(1).empty(), "First-person model emitted motion on first appearance");
    view.camera.position = {10, 20, 30};
    view.camera.forward = {0, 1, 0};
    view.camera.up = {1, 0, 0};
    view.foreground_projection_vertical_angle = 1.1f;
    for (unsigned i = 0; i < 5; ++i) place(3 * i, i);
    place(0, 15);
    require(frame(2).empty(), "Camera translation, rotation, lens change or shield generated motion");
    place(3, 2);
    place(12, 5);
    auto motion = frame(3);
    require(motion.size() == 6 && motion[0].previous.y == 21 && motion[0].current.y == 22 &&
        motion[3].previous.y == 24 && motion[3].current.y == 25,
        "Independent first-person arm and opposite held model lost motion");
    view.camera.position = {-5, 2, 6};
    view.camera.forward = {1, 0, 0};
    view.camera.up = {0, 0, 1};
    place(3, 2);
    place(6, 2);
    place(9, 4);
    place(12, 5);
    motion = frame(4);
    require(motion.size() == 3 && motion[0].previous.x == -2 && motion[0].current.x == -1 &&
        motion[0].previous.y == 2 && motion[0].previous.z == 6,
        "Camera motion survived pose rebasing");
    place(9, 5);
    require(frame(5, true).empty(), "First-person motion survived an observer cut");
    place(9, 6);
    require(frame(7).empty(), "First-person motion survived a missing view");
    view.foreground_motion_ranges = {};
    require(frame(8).empty(), "Unowned foreground generated motion");
    view.foreground_motion_ranges = ranges;
    place(9, 7);
    require(frame(9).empty(), "Hidden model seeded first-person history");
    ranges[3].count = 6;
    place(9, 8);
    require(frame(10).empty(), "Out-of-bounds foreground range admitted motion");
    ranges[3].count = 3;
    place(9, 9);
    require(frame(11).empty(), "Malformed bank seeded motion");
    view.camera.position = {-37.75f, 29.4f, -4.15f};
    view.camera.forward = direction(.73f, -.51f);
    view.camera.up = cross(view.camera.forward, {-std::sin(.73f), std::cos(.73f), 0});
    place(3, 2);
    place(6, 2);
    place(9, 9);
    place(12, 5);
    require(frame(12).empty(), "Floating-point camera placement noise triggered an extra post pass");
    ranges[1].object += 0x10000u;
    place(3, 7);
    place(6, 8);
    require(frame(13).empty(), "A replacement item inherited the prior item or shared arms' pose");
    place(3, 8);
    require(frame(14).size() == 3, "A replacement item failed to seed the new arms pose");
}

void check_deferred_skin() {
    ObjectMotionBlurHistory history;
    auto vertices = triangle(0);
    auto geometry = std::make_shared<ModelSkinGeometry>();
    geometry->owner = moving_owner;
    geometry->definition = 12;
    geometry->render_model = 13;
    geometry->vertices.assign(vertices.begin(), vertices.end());
    geometry->bindings.resize(vertices.size());
    geometry->source_vertices = {23, 24, 25};
    geometry->palette.push_back({1, 0, 0, 2, 0, 1, 0, 0, 0, 0, 1, 0});
    const std::array submissions{ModelSkinSubmission{0, geometry}};
    auto object = draw(vertices, moving_owner);
    object.deferred_skins = submissions;
    const auto objects = std::span(&object, 1);
    require(history.update(5, false, objects).empty(), "New deferred skin emitted object motion");
    geometry->palette[0][3] = 4;
    const auto motion = history.update(6, false, objects);
    require(motion.size() == 3 && motion[0].previous.x == 2 && motion[0].current.x == 4 &&
        vertices[0].position.x == 0, "Deferred skin used local positions or mutated its source vertices");
    geometry->source_vertices = {25, 24, 23};
    geometry->palette[0][3] = 7;
    require(history.update(7, false, objects).empty(), "Changed deferred vertex ordinals reused the old pose");
    geometry->palette[0][3] = 10;
    geometry->owner = still_owner;
    require(history.update(8, false, objects).empty(), "Mismatched deferred owner supplied motion");

    // CPU arms precede the GPU bank. The submission offset is relative to
    // the combined foreground, while source ordinals are model-local.
    ObjectMotionBlurHistory first_person;
    ModelView view{};
    std::vector<Vertex> bank(vertices.begin(), vertices.end());
    bank.insert(bank.end(), vertices.begin(), vertices.end());
    const std::array ranges{ForegroundMotionRange{0, 3, moving_owner, 21, 28, 0},
        ForegroundMotionRange{3, 3, still_owner, 12, 13, 1}};
    const std::array skins{ModelSkinSubmission{3, geometry}};
    view.foreground = bank;
    view.foreground_motion_ranges = ranges;
    view.deferred_foreground_skins = skins;
    geometry->post_identity_placement = true;
    require(first_person.update_foreground(1, false, view).empty(), "Deferred foreground lacked a seed frame");
    geometry->palette[0][3] = 11;
    const auto posed = first_person.update_foreground(2, false, view);
    require(posed.size() == 3 && posed[0].previous.x == 10 && posed[0].current.x == 11 && bank[3].position.x == 0,
        "Deferred foreground used the wrong palette, offset or source positions");
    geometry->palette[0][3] = 12;
    geometry->source_vertices[0] = 6;
    require(first_person.update_foreground(3, false, view).empty(), "Changed foreground ordinals reused history");
    geometry->palette[0][3] = 13;
    geometry->render_model = 77;
    require(first_person.update_foreground(4, false, view).empty(), "Mismatched foreground skin supplied motion");
}
}

int main() try {
    check_world_history();
    check_selected_sections();
    check_shared_world();
    check_first_person();
    check_deferred_skin();
    std::cout << "PASS world and camera-relative first-person object motion history\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
