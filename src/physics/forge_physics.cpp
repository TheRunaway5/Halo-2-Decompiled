#include "halo2/forge_physics.hpp"
#include "halo2/collision.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstring>
#include <numeric>

namespace halo2 {
namespace {
// 11EA5C publishes the active structure. 1CC6FA publishes the MOPP tree
// shared by the structure's fixed body and the engine's collision queries.
constexpr std::uint32_t active_structure = 0x4ecc18, active_tree = 0x52be78;
constexpr std::uint32_t definition_size = 0xc8, instance_size = 0x58;
constexpr unsigned surfaces_per_instance = 0x2000;

using Blob = std::vector<std::byte>;
static_assert(std::endian::native == std::endian::little);
template<class T> void put(Blob &bytes, std::size_t offset, T value) {
  std::memcpy(bytes.data() + offset, &value, sizeof(value));
}
std::uint32_t word(const SourceRuntimeMemory &memory, std::uint32_t p) {
  return Bytes(memory.view(p, 4)).u32(0);
}
ForgePhysics::Hit identity(std::uint32_t first, std::size_t i) {
  const auto local = std::uint16_t(i % surfaces_per_instance);
  return {std::uint16_t(first + i / surfaces_per_instance), local, local};
}

// Emit the same MOPP instructions consumed by the original AABB, oriented
// box and ray queries. The existing program keeps its original coordinate
// scale and all its relative branches. Each new terminal is a kind-5 surface
// key, the form 1F6D10 normally obtains by expanding an instance key.
struct Program {
  Blob bytes;
  Vec3 origin;
  float scale;
  std::uint32_t first;

  void emit(std::uint32_t value, unsigned length = 1) {
    while (length)
      bytes.push_back(std::byte(value >> (8 * --length)));
  }
  template<class Left> void branch(Left left) {
    // Overlapping X split. Visit both children in the map's coordinate
    // range. The four-byte jump makes a full-sized stock tree addressable.
    emit(0x23); emit(255); emit(0); emit(4, 2); emit(0, 2);
    const auto jump = bytes.size();
    emit(0x07); emit(0, 3);
    left();
    const auto distance = bytes.size() - jump - 4;
    if (distance > 0xffffff)
      throw FormatError("Forge collision tree exceeds a MOPP branch");
    for (unsigned i = 0; i < 3; ++i)
      bytes[jump + 1 + i] = std::byte(distance >> (16 - i * 8));
  }
  void surface_tree(std::span<const CollisionTriangle> triangles, std::span<std::uint32_t> order) {
    Vec3 low{INFINITY, INFINITY, INFINITY}, high{-INFINITY, -INFINITY, -INFINITY};
    for (const auto i : order) {
      const auto &t = triangles[i];
      low = minimum(low, minimum(t.a, minimum(t.b, t.c)));
      high = maximum(high, maximum(t.a, maximum(t.b, t.c)));
    }
    const auto component = [](Vec3 p, unsigned axis) { return axis == 0 ? p.x : axis == 1 ? p.y : p.z; };
    for (unsigned axis = 0; axis < 3; ++axis) {
      // Outward rounding includes a zero-thickness face even when a query
      // quantizes to the adjacent integer (30A1EF subtracts one).
      const auto lower = std::floor(component(low - origin, axis) * scale) - 2.f;
      const auto upper = std::ceil(component(high - origin, axis) * scale) + 2.f;
      emit(0x29 + axis);
      emit(std::uint32_t(std::clamp(lower, 0.f, 16777215.f)), 3);
      emit(std::uint32_t(std::clamp(upper, 0.f, 16777215.f)), 3);
    }
    if (order.size() == 1) {
      const auto id = identity(first, order.front());
      emit(0x53);
      emit(0xa0000000u | (std::uint32_t(id.surface) << 16) | id.instance, 4);
      return;
    }
    const auto extent = high - low;
    const unsigned axis = extent.x > extent.y && extent.x > extent.z ? 0 : extent.y > extent.z ? 1 : 2;
    const auto middle = order.size() / 2;
    const auto center = [&](unsigned index) {
      const auto &t = triangles[index];
      return component(t.a + t.b + t.c, axis);
    };
    std::nth_element(order.begin(), order.begin() + middle, order.end(), [&](auto a, auto b) {
      return center(a) == center(b) ? a < b : center(a) < center(b);
    });
    branch([&] { surface_tree(triangles, order.first(middle)); });
    surface_tree(triangles, order.subspan(middle));
  }
};

// Build the collision-only part of a structure instance definition in
// world coordinates. Identity transforms and a separate local BSP for
// every 8192 surfaces keep the original 13-bit face and 16-bit edge fields
// valid even when the map already fills its own structure surface table.
void instance(Blob &bytes, std::uint32_t base, unsigned row, unsigned definition, unsigned index,
              std::span<const CollisionTriangle> triangles) {
  put(bytes, row, 1.f);
  put(bytes, row + 4, 1.f);
  put(bytes, row + 0x14, 1.f);
  put(bytes, row + 0x24, 1.f);
  put(bytes, row + 0x34, std::uint16_t(index));
  const auto bsp = definition + 0x70;
  const auto collision = unsigned(bytes.size());
  const auto count = unsigned(triangles.size());
  const auto planes = collision + 0x40;
  const auto surfaces = planes + 16 * count;
  const auto edges = surfaces + 8 * count;
  const auto vertices = edges + 36 * count;
  bytes.resize(vertices + 48 * count);
  put(bytes, definition + 0xb4, base + collision);
  put(bytes, collision + 0x0c, base + bsp);
  put(bytes, collision + 0x30, 0xffffffffu);
  const auto block = [&](unsigned offset, unsigned size, unsigned address) {
    put(bytes, bsp + offset, size);
    put(bytes, bsp + offset + 4, base + address);
  };
  block(8, count, planes);
  block(0x28, count, surfaces);
  block(0x30, count * 3, edges);
  block(0x38, count * 3, vertices);
  for (unsigned i = 0; i < count; ++i) {
    const auto &t = triangles[i];
    put(bytes, planes + 16 * i, t.source_normal);
    put(bytes, planes + 16 * i + 12, dot(t.a, t.source_normal));
    put(bytes, surfaces + 8 * i, std::uint16_t(i));
    put(bytes, surfaces + 8 * i + 2, std::uint16_t(3 * i));
    put(bytes, surfaces + 8 * i + 5, std::uint8_t{0xff});
    const std::array points{t.a, t.b, t.c};
    for (unsigned j = 0; j < 3; ++j) {
      const auto k = std::uint16_t(3 * i + j);
      const auto next = std::uint16_t(3 * i + (j + 1) % 3);
      const std::uint16_t none = 0xffff;
      put(bytes, edges + 12 * k, std::array{k, next, next, none, std::uint16_t(i), none});
      put(bytes, vertices + 16 * k, points[j]);
      put(bytes, vertices + 16 * k + 12, k);
    }
  }
}
} // namespace

ForgePhysics::Hit ForgePhysics::hit(std::size_t triangle) const {
  if (triangle >= count_)
    throw FormatError("Forge contact outside the installed layout");
  return identity(first_instance_, triangle);
}

void ForgePhysics::install(SourceRuntimeMemory &memory, const CollisionWorld &solids) {
  if (!storage_ && !solids.size())
    return;
  const auto bsp = word(memory, active_structure), tree = word(memory, active_tree);
  if (!bsp || !tree || word(memory, tree) != 0x46214c)
    throw FormatError("Forge requires the active TU1.5 structure collision shape");
  const auto original_instances = word(memory, bsp + 0x144);
  const auto original_definitions = word(memory, bsp + 0x13c);
  const auto original_code = word(memory, tree + 0x10);
  const auto instances = word(memory, bsp + 0x140), definitions = word(memory, bsp + 0x138);
  const auto chunks = unsigned((solids.size() + surfaces_per_instance - 1) / surfaces_per_instance);
  if (instances + chunks > 0x7fff || definitions + chunks > 0x7fff)
    throw FormatError("Forge layout exceeds TU1.5 instance indices");
  std::uint32_t storage = 0;
  std::uint32_t new_instances = 0, new_definitions = 0;
  if (chunks) {
    const Bytes header(memory.view(original_code, 0x30));
    const auto size = header.u32(0x20);
    if (size <= 0x30 || size > 0xffffff || !(header.f32(12) > 0))
      throw FormatError("Invalid structure MOPP for Forge");
    const auto stock = memory.view(original_code, size);
    Program program{{stock.begin(), stock.begin() + 0x30},
                    {header.f32(0), header.f32(4), header.f32(8)}, header.f32(12), instances};
    program.branch([&] { program.bytes.insert(program.bytes.end(), stock.begin() + 0x30, stock.end()); });
    std::vector<std::uint32_t> order(solids.size());
    std::iota(order.begin(), order.end(), 0);
    program.surface_tree(solids.triangles(), order);
    auto &bytes = program.bytes;
    put(bytes, 0x20, std::uint32_t(bytes.size()));
    const auto instance_offset = (bytes.size() + 15u) & ~std::size_t{15};
    const auto definition_offset = instance_offset + instance_size * (instances + chunks);
    const auto data_offset = definition_offset + definition_size * (definitions + chunks);
    const auto total = data_offset + 0x40 * chunks + 108 * solids.size();
    // Every leaf and split has a fixed encoded length. Motion changes
    // bounds and ordering, so rebuild the tree, but keep the world's
    // private allocation when the section layout and extent still fit.
    if (storage_ && count_ == solids.size() && instances_ == storage_ + instance_offset &&
        definitions_ == storage_ + definition_offset && memory.try_write_extent(storage_, total)) {
      storage = storage_;
    } else {
      const auto available = memory.find_unowned_range(0x60000000, 0x80000000, total, 16);
      if (!available)
        throw FormatError("No free runtime address for Forge collision");
      storage = *available;
    }
    new_instances = storage + instance_offset;
    new_definitions = storage + definition_offset;
    bytes.reserve(total);
    bytes.resize(data_offset);
    if (instances)
      memory.read(original_instances, std::span(bytes).subspan(instance_offset, instances * instance_size));
    if (definitions)
      memory.read(original_definitions, std::span(bytes).subspan(definition_offset, definitions * definition_size));
    auto remaining = solids.triangles();
    for (unsigned i = 0; i < chunks; ++i) {
      const auto count = std::min<std::size_t>(remaining.size(), surfaces_per_instance);
      instance(bytes, storage, instance_offset + (instances + i) * instance_size,
               definition_offset + (definitions + i) * definition_size, definitions + i, remaining.first(count));
      remaining = remaining.subspan(count);
    }
    if (storage == storage_)
      memory.write(storage, bytes);
    else
      memory.mount(storage, bytes, SourceRuntimeMemory::Access::ReadWrite, "Forge structure collision");
  }
  if (storage_ && storage_ != storage)
    memory.release(storage_);
  storage_ = storage;
  instances_ = new_instances;
  definitions_ = new_definitions;
  count_ = solids.size();
  first_instance_ = instances;
}

ForgePhysics::Binding::Binding(const ForgePhysics &forge, SourceRuntimeMemory &memory) {
  if (!forge.storage_)
    return;
  const auto bsp = word(memory, active_structure), tree = word(memory, active_tree);
  const std::array addresses{bsp + 0x144, bsp + 0x13c, tree + 0x10};
  const std::array replacements{forge.instances_, forge.definitions_, forge.storage_};
  // Validate all fields before publication. The live world's synchronous
  // step keeps these three regions mounted until this binding is destroyed.
  for (unsigned i = 0; i < fields_.size(); ++i) {
    fields_[i] = memory.mutable_view(addresses[i], 4).data();
    std::memcpy(&saved_[i], fields_[i], 4);
  }
  for (unsigned i = 0; i < fields_.size(); ++i)
    std::memcpy(fields_[i], &replacements[i], 4);
}
ForgePhysics::Binding::~Binding() {
  if (fields_[0])
    for (unsigned i = 0; i < fields_.size(); ++i)
      std::memcpy(fields_[i], &saved_[i], 4);
}
} // namespace halo2
