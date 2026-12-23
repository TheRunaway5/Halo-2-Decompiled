#pragma once

// TU1.5 display texture state. Keep the guest stack and the command stream
// visible to ordinary memory observers. Direct views cover only contiguous,
// callback-free reads. A dispatch, write or traced read can change the device.
#include "physics/runtime/native_tu15_census_admission.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <type_traits>

namespace halo2::native_lens_frame_device {
using physics_world_runtime_detail::WorldState;
using physics_step_detail::r;
using physics_step_detail::w;
using Word = std::uint32_t;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word device = 0x411568, dirty = 0x411570, allocation = 0x412728;
constexpr Word texture_cache = 0x52df98, stages = 4;
constexpr Word reference = 0, complete = 1;

struct TextureCache { std::array<Word, stages> current, requested; };
struct CommandBuffer { Word cursor, limit; };
struct Texture { Word common, data, lock, format, size; };
static_assert(sizeof(TextureCache) == 32 && offsetof(TextureCache, requested) == 16);
static_assert(sizeof(CommandBuffer) == 8 && sizeof(Texture) == 20);

inline bool enabled(const WorldState &s) {
    static const bool disabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_FRAME_DEVICE");
        return value && *value;
    }();
    return !disabled && s.image == SourcePhysicsContactImage::TitleUpdate15;
}

struct Frame {
    WorldState &s;
    const bool report;
    Frame(WorldState &state, Word first, Word last)
        : s(state), report(!native_census_detail::uncursored(state, first, last) ||
                          native_census_detail::count_native_reports()) {}

    // Only group operations when no callback can run between them. Check
    // the current service identity and trace bits again after every transfer.
    bool quiet() const {
        if (!report || !s.services.instruction) return true;
        const auto *p = s.live_instruction_cursor();
        return s.literal_service_sites && p && WorldState::has_literal_service_sites(*p) &&
            !(p->first_trace && *p->first_trace) && !(p->second_trace && *p->second_trace);
    }
    void at(Word pc) const {
        if (report && (s.instruction_cursor || s.services.instruction)) s.instruction_literal(pc);
    }
    // Copy into a typed local. No host pointer escapes the immediate read.
    template<class T> bool read_fields(Word address, T &fields) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if constexpr (std::endian::native != std::endian::little) return false;
        if (!quiet()) return false;
        if (const auto *page = s.memory.direct_page(address, sizeof(T))) {
            std::memcpy(&fields, page->bytes + (address & 4095u), sizeof(T));
            return true;
        }
        if (std::uint64_t(address) + sizeof(T) > (std::uint64_t{1} << 32)) return false;
        const auto bytes = s.memory.try_read_view(address, sizeof(T));
        if (!bytes || bytes->size() != sizeof(T)) return false;
        std::memcpy(&fields, bytes->data(), sizeof(T));
        return true;
    }
    Word global(Word pc, Word address) const {
        at(pc);
        return r(s.memory, address);
    }
    Word field(Word pc, const Word &base, Word offset = 0, unsigned width = 4) const {
        at(pc);
        return r(s.memory, base + offset, width);
    }
    void store(Word pc, const Word &base, Word offset, const Word &value) const {
        at(pc);
        w(s.memory, s.observe, pc, base + offset, 4, value);
    }
    void push(Word pc, const Word &value) const {
        at(pc);
        s.push(pc, value);
    }
    Word pop(Word pc) const {
        at(pc);
        return s.pop();
    }
    void finish(Word pc, Word cleanup) const {
        pop(pc);
        s.gp[esp] += cleanup;
    }
    template<class Dispatch> void invoke(Word pc, Word target, Dispatch &dispatch) const {
        push(pc, pc + 5);
        dispatch(target, pc);
    }
    template<class Dispatch> void refill(Word pc, Dispatch &dispatch) const {
        auto &size = s.gp[eax], &half = s.gp[ecx];
        size = global(pc, allocation);
        at(pc + 5); half = size;
        at(pc + 7); half = s.flags.right(half, 1, 4, false);
        push(pc + 9, half);
        invoke(pc + 10, 0x404bc0, dispatch);
    }
    template<class Dispatch> void reserve(Word pc, const Word &base, Dispatch &dispatch) const {
        auto &cursor = s.gp[eax];
        CommandBuffer queue;
        if (read_fields(base, queue)) {
            cursor = queue.cursor;
            s.flags.minus(cursor, queue.limit, 4);
        } else {
            cursor = field(pc, base);
            at(pc + 2); s.flags.minus(cursor, r(s.memory, base + 4), 4);
        }
        at(pc + 5);
        if (!s.flags.cf) refill(pc + 7, dispatch);
    }
    void publish(Word pc, const Word &base, Word bytes) const {
        auto &cursor = s.gp[eax];
        at(pc); cursor = s.flags.plus(cursor, bytes, 4);
        store(pc + 3, base, 0, cursor);
    }
};

// 1CF30. The common case skips all unchanged slots in one paired table
// read. A bind can rewrite either array, including the requested value of
// its own slot. Reacquire it before publishing the cache entry.
template<class Bind> bool commit_textures(WorldState &s, Bind bind) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x1cf30, 0x1cf5f);
    auto &value = s.gp[eax], &slot = s.gp[esi], &stage = s.gp[edi];
    constexpr Word requested = texture_cache + offsetof(TextureCache, requested);
    frame.push(0x1cf30, slot);
    frame.push(0x1cf31, stage);
    frame.at(0x1cf32); slot = requested;
    frame.at(0x1cf37); stage = s.flags.logic(0, 4);
    frame.at(0x1cf39);
    for (;;) {
        TextureCache cache;
        if (stage < stages && slot == requested + stage * 4 && frame.read_fields(texture_cache, cache)) {
            for (; stage < stages; ++stage, slot += 4) {
                value = cache.requested[stage];
                if (cache.current[stage] != value) break;
            }
            if (stage == stages) {
                s.flags.minus(stage, stages, 4);
                frame.at(0x1cf5b);
                break;
            }
            s.flags.minus(cache.current[stage], value, 4);
        } else {
            value = frame.field(0x1cf40, slot);
            frame.at(0x1cf42); s.flags.minus(r(s.memory, slot - 16), value, 4);
        }
        frame.at(0x1cf45);
        if (!s.flags.zf) {
            frame.push(0x1cf47, value);
            frame.at(0x1cf48); value = stage;
            frame.push(0x1cf4a, 0x1cf4f);
            bind();
            value = frame.field(0x1cf4f, slot);
            frame.store(0x1cf51, slot, -16u, value);
        }
        frame.at(0x1cf54); slot = s.flags.plus(slot, 4, 4);
        frame.at(0x1cf57); stage = s.flags.increment(stage, 4, false);
        frame.at(0x1cf58); s.flags.minus(stage, stages, 4);
        frame.at(0x1cf5b);
        if (s.flags.sf == s.flags.of) break;
    }
    stage = frame.pop(0x1cf5d);
    slot = frame.pop(0x1cf5e);
    frame.finish(0x1cf5f, 0);
    return true;
}

// 406FE0 uses SSE truncation, including the invalid result and MXCSR.
inline bool truncate_bias(WorldState &s) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x406fe0, 0x406fe6);
    const auto bits = frame.field(0x406fe0, s.gp[esp], 4);
    s.gp[eax] = Word(_mm_cvttss_si32(_mm_set_ss(std::bit_cast<float>(bits))));
    frame.finish(0x406fe6, 4);
    return true;
}

// 4054C0. The low byte comes from the stack again after reserving space.
// Keep that second read separate from the initially captured color.
template<class Dispatch> bool emit_color(WorldState &s, Dispatch dispatch) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x4054c0, 0x405513);
    auto &cursor = s.gp[eax], &method = s.gp[ecx], &packed = s.gp[edx];
    auto &stack = s.gp[esp], &color = s.gp[esi], &base = s.gp[edi];
    frame.push(0x4054c0, color);
    color = frame.field(0x4054c1, stack, 12);
    frame.push(0x4054c5, base);
    base = frame.global(0x4054c6, device);
    frame.reserve(0x4054cc, base, dispatch);
    packed = frame.field(0x4054e2, stack, 12);
    frame.at(0x4054e6); method = 0x41940 + packed * 4;
    packed = frame.field(0x4054ed, stack, 18, 1);
    frame.store(0x4054f2, cursor, 0, method);
    if (frame.quiet()) {
        method = (color & 0xff) << 16;
        color &= 0xff00ff00;
        packed = s.flags.logic(packed | method | color, 4);
    } else {
        frame.at(0x4054f4); method = color;
        frame.at(0x4054f6); method = s.flags.logic(method & 0xff, 4);
        frame.at(0x4054fc); method = s.flags.shift(method, 16, 4);
        frame.at(0x4054ff); color = s.flags.logic(color & 0xff00ff00, 4);
        frame.at(0x405505); packed = s.flags.logic(packed | method, 4);
        frame.at(0x405507); packed = s.flags.logic(packed | color, 4);
    }
    frame.store(0x405509, cursor, 4, packed);
    frame.publish(0x40550c, base, 8);
    base = frame.pop(0x405511);
    color = frame.pop(0x405512);
    frame.finish(0x405513, 8);
    return true;
}

// A supplied shader bypasses the fixed-function program synthesis.
inline Word program_mask(WorldState &s) {
    if (!enabled(s)) return reference;
    const Frame frame(s, 0x40d4e0, 0x40d501);
    auto &result = s.gp[eax], &base = s.gp[ecx], &stack = s.gp[esp];
    base = frame.field(0x40d4e0, stack, 4);
    result = frame.field(0x40d4e4, base, 0x784);
    frame.at(0x40d4ea); stack = s.flags.minus(stack, 0xb8, 4);
    frame.at(0x40d4f0); s.flags.logic(result, 4);
    frame.at(0x40d4f2);
    if (s.flags.zf) return 0x40d504;
    result = frame.field(0x40d4f4, stack, 0xc0);
    frame.at(0x40d4fb); stack = s.flags.plus(stack, 0xb8, 4);
    frame.finish(0x40d501, 8);
    return complete;
}

template<class Dispatch> Word emit_stage_program(WorldState &s, Dispatch dispatch) {
    if (!enabled(s)) return reference;
    const Frame frame(s, 0x409b60, 0x409edd);
    auto &cursor = s.gp[eax], &program = s.gp[esi], &base = s.gp[edi];
    cursor = frame.field(0x409b60, base, 0x784);
    frame.at(0x409b66); s.flags.logic(cursor, 4);
    frame.push(0x409b68, program);
    frame.at(0x409b69);
    if (s.flags.zf) return 0x409b6f;
    struct Program { Word rewrite, value; } fields;
    if (frame.read_fields(base + 0x78c, fields)) {
        cursor = fields.rewrite;
        s.flags.logic(cursor, 4);
        program = fields.value;
    } else {
        cursor = frame.field(0x409cc1, base, 0x78c);
        frame.at(0x409cc7); s.flags.logic(cursor, 4);
        program = frame.field(0x409cc9, base, 0x790);
    }
    frame.at(0x409ccf);
    if (!s.flags.zf) return 0x409cd5;
    frame.reserve(0x409eb8, base, dispatch);
    frame.store(0x409ece, cursor, 0, 0x41e70);
    frame.store(0x409ed4, cursor, 4, program);
    frame.publish(0x409ed7, base, 8);
    program = frame.pop(0x409edc);
    frame.finish(0x409edd, 0);
    return complete;
}

// 4024DD. A nonzero texture size emits pitch and dimensions. Width and
// height are stored minus one. TU1.5 uses the consumed argument slot for
// height, so its later load must see aliases of the command writes.
inline void texture_size(const Frame &frame) {
    auto &s = frame.s;
    auto &width = s.gp[eax], &height = s.gp[ecx], &pitch = s.gp[edx];
    auto &out = s.gp[ebx], &stack = s.gp[esp], &texture = s.gp[ebp];
    auto &stage = s.gp[esi], &saved = s.gp[edi];
    pitch = frame.field(0x4024dd, texture, 19, 1);
    if (frame.quiet()) {
        width = (height & 0xfff) + 1;
        s.flags.cf = false;
        height = s.flags.increment((height >> 12) & 0xfff, 4, false);
    } else {
        frame.at(0x4024e1); width = height;
        frame.at(0x4024e3); height = s.flags.right(height, 12, 4, false);
        frame.at(0x4024e6); width = s.flags.logic(width & 0xfff, 4);
        frame.at(0x4024eb); height = s.flags.logic(height & 0xfff, 4);
        frame.at(0x4024f1); width = s.flags.increment(width, 4, false);
        frame.at(0x4024f2); height = s.flags.increment(height, 4, false);
    }
    frame.store(0x4024f3, stack, 28, height);
    frame.at(0x4024f7); pitch = s.flags.increment(pitch, 4, false);
    frame.at(0x4024f8); height = stage;
    frame.at(0x4024fa); height = s.flags.shift(height, 6, 4);
    frame.at(0x4024fd); saved = 0x41b10 + height;
    frame.at(0x402503); pitch = s.flags.shift(pitch, 6, 4);
    frame.store(0x402506, out, 0, saved);
    saved = frame.field(0x402508, stack, 16);
    frame.at(0x40250c); pitch = s.flags.shift(pitch, 16, 4);
    frame.at(0x40250f); height = s.flags.plus(height, 0x41b1c, 4);
    frame.store(0x402515, out, 4, pitch);
    frame.store(0x402518, out, 8, height);
    height = frame.field(0x40251b, stack, 28);
    frame.at(0x40251f); width = s.flags.shift(width, 16, 4);
    frame.at(0x402522); width = s.flags.logic(width | height, 4);
    frame.store(0x402524, out, 12, width);
    frame.at(0x402527); out = s.flags.plus(out, 16, 4);
}

// When a stage gains its first texture the enable command is appended
// only on a format change. A previous nonzero stage keeps its old enable.
inline void texture_format(const Frame &frame) {
    auto &s = frame.s;
    auto &format = s.gp[eax], &base = s.gp[ecx], &bits = s.gp[edx];
    auto &out = s.gp[ebx], &stack = s.gp[esp], &source = s.gp[ebp];
    auto &stage = s.gp[esi], &old = s.gp[edi];
    source = frame.field(0x40252a, source, offsetof(Texture, format));
    base = frame.field(0x40252d, stack, 20);
    frame.at(0x402531); bits = r(s.memory, base + 12 + stage * 4);
    frame.at(0x402535); format = source;
    frame.at(0x402537); format = s.flags.logic(format & 0x20f4, 4);
    frame.at(0x40253c); s.flags.minus(bits, format, 4);
    frame.at(0x40253e);
    if (s.flags.zf) return;
    if (frame.quiet()) {
        if (format & 0x2000) {
            source &= 0xff00;
            format &= ~0x2000u;
            if (source < 0x2a00) {
                s.flags.minus(source, 0x2a00, 4);
            } else if (source > 0x3100) {
                s.flags.minus(source, 0x3100, 4);
            } else {
                format = s.flags.logic(format | 0x40000000, 4);
            }
        } else {
            s.flags.logic(0, 1);
        }
    } else {
        frame.at(0x402540); s.flags.logic((format >> 8) & 0x20, 1);
        frame.at(0x402543);
        if (!s.flags.zf) {
            frame.at(0x402545); source = s.flags.logic(source & 0xff00, 4);
            frame.at(0x40254b); format = s.flags.logic(format & ~0x2000u, 4);
            frame.at(0x402550); s.flags.minus(source, 0x2a00, 4);
            frame.at(0x402556);
            if (!s.flags.cf) {
                frame.at(0x402558); s.flags.minus(source, 0x3100, 4);
                frame.at(0x40255e);
                if (s.flags.cf || s.flags.zf) {
                    frame.at(0x402560); format = s.flags.logic(format | 0x40000000, 4);
                }
            }
        }
    }
    bits = frame.global(0x402565, dirty);
    frame.at(0x40256b); bits = s.flags.logic(bits | 0x4000, 4);
    frame.at(0x402571); s.flags.logic(old, 4);
    frame.at(0x402573); w(s.memory, s.observe, 0x402573, base + 12 + stage * 4, 4, format);
    frame.store(0x402577, dirty, 0, bits);
    frame.at(0x40257d);
    if (s.flags.zf) {
        frame.at(0x40257f); format = r(s.memory, base + 0x774 + stage * 4);
        frame.at(0x402586); stage = s.flags.shift(stage, 6, 4);
        frame.at(0x402589); stage = s.flags.plus(stage, 0x41b0c, 4);
        frame.store(0x40258f, out, 0, stage);
        frame.store(0x402591, out, 4, format);
        frame.at(0x402594); format = bits;
        frame.at(0x402596); out = s.flags.plus(out, 8, 4);
        frame.at(0x402599); format = s.flags.logic(format | 0x800, 4);
        frame.store(0x40259e, dirty, 0, format);
    }
}

// 402400. Reference counts, lock timestamps, device bindings and command
// words commit individually. Both the allocator and the release owner may
// run arbitrary guest code, including changes to the incoming arguments.
template<class Dispatch> bool bind_texture(WorldState &s, Dispatch dispatch) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x402400, 0x4025ac);
    auto &cursor = s.gp[eax], &common = s.gp[ecx], &data = s.gp[edx];
    auto &base = s.gp[ebx], &stack = s.gp[esp], &texture = s.gp[ebp];
    auto &stage = s.gp[esi], &old = s.gp[edi];
    frame.at(0x402400); stack = s.flags.minus(stack, 8, 4);
    frame.push(0x402403, base);
    base = frame.global(0x402404, device);
    frame.push(0x40240a, texture);
    texture = frame.field(0x40240b, stack, 20);
    frame.push(0x40240f, stage);
    frame.at(0x402410); stage = cursor;
    frame.push(0x402412, old);
    frame.at(0x402413); old = r(s.memory, base + 0xf88 + stage * 4);
    frame.at(0x40241a); s.flags.logic(old, 4);
    frame.store(0x40241c, stack, 20, base);
    frame.store(0x402420, stack, 16, old);
    frame.at(0x402424);
    if (!s.flags.zf) {
        cursor = frame.field(0x402426, base, 0x2c);
        common = frame.field(0x402429, old);
        frame.at(0x40242b); common = s.flags.plus(common, -0x80000u, 4);
        frame.store(0x402431, old, offsetof(Texture, lock), cursor);
        frame.at(0x402434); cursor = common;
        frame.at(0x402436); s.flags.logic(cursor & 0x78ffff, 4);
        frame.store(0x40243b, old, 0, common);
        frame.at(0x40243d);
        if (s.flags.zf) frame.invoke(0x40243f, 0x405600, dispatch);
    }
    frame.at(0x402444); s.flags.logic(texture, 4);
    frame.at(0x402446); w(s.memory, s.observe, 0x402446, base + 0xf88 + stage * 4, 4, texture);
    frame.at(0x40244d);
    if (s.flags.zf) {
        frame.reserve(0x40244f, base, dispatch);
        frame.at(0x402465); data = stage;
        frame.at(0x402467); data = s.flags.shift(data, 6, 4);
        frame.at(0x40246a); data = s.flags.plus(data, 0x41b0c, 4);
        frame.store(0x402470, cursor, 0, data);
        frame.store(0x402472, cursor, 4, 0);
        frame.publish(0x402479, base, 8);
        cursor = frame.global(0x40247e, dirty);
        old = frame.pop(0x402483);
        frame.at(0x402484); w(s.memory, s.observe, 0x402484, base + 12 + stage * 4, 4, 0x80000000);
        stage = frame.pop(0x40248c);
        frame.at(0x40248d); cursor = s.flags.logic(cursor | 0x4800, 4);
        texture = frame.pop(0x402492);
        frame.store(0x402493, dirty, 0, cursor);
        base = frame.pop(0x402498);
        frame.at(0x402499); stack = s.flags.plus(stack, 8, 4);
        frame.finish(0x40249c, 4);
        return true;
    }
    frame.at(0x40249f);
    w(s.memory, s.observe, 0x40249f, texture, 4, s.flags.plus(r(s.memory, texture), 0x80000, 4));
    frame.reserve(0x4024a6, base, dispatch);
    Texture header;
    if (frame.read_fields(texture, header)) {
        common = header.format;
        data = header.data;
    } else {
        common = frame.field(0x4024bc, texture, offsetof(Texture, format));
        data = frame.field(0x4024bf, texture, offsetof(Texture, data));
    }
    frame.at(0x4024c2); base = 0x206c + stage;
    frame.at(0x4024c8); base = s.flags.shift(base, 6, 4);
    frame.store(0x4024cb, cursor, 0, base);
    frame.store(0x4024cd, cursor, 4, data);
    frame.store(0x4024d0, cursor, 8, common);
    common = frame.field(0x4024d3, texture, offsetof(Texture, size));
    frame.at(0x4024d6); s.flags.logic(common, 4);
    frame.at(0x4024d8); base = cursor + 12;
    frame.at(0x4024db);
    if (!s.flags.zf) texture_size(frame);
    texture_format(frame);
    old = frame.pop(0x4025a3);
    stage = frame.pop(0x4025a4);
    texture = frame.pop(0x4025a5);
    frame.store(0x4025a6, common, 0, base);
    base = frame.pop(0x4025a8);
    frame.at(0x4025a9); stack = s.flags.plus(stack, 8, 4);
    frame.finish(0x4025ac, 4);
    return true;
}

// 409EE0. The sampler table advances in 128-byte rows. The source keeps a
// pointer to the V word, so all offsets in the ordered fallback use V as
// their origin. Each dirty stage publishes a five-word command.
struct Sampler {
    Word u, v, w, mag, min, mip, bias, max_level, anisotropy;
    Word control, filter, options, operation;
    Word reserved[15];
    Word lookup;
    Word tail[3];
};
static_assert(sizeof(Sampler) == 128 && offsetof(Sampler, lookup) == 0x70);

inline void sampler_address(const Frame &frame) {
    auto &s = frame.s;
    auto &mode = s.gp[eax], &mag = s.gp[ecx], &min = s.gp[edx];
    auto &binding = s.gp[ebx], &address = s.gp[ebp], &row = s.gp[esi], &control = s.gp[edi];
    Sampler sampler;
    Word lookup, texture;
    // All three regions must be ordinary. If even one can fault or invoke
    // a service, acquire them in the original order with their own PCs.
    if (frame.read_fields(row - 4, sampler) &&
        frame.read_fields(0x411700 + (sampler.lookup & 0xffff) * 4, lookup) &&
        frame.read_fields(binding + 0x814, texture)) {
        address = (sampler.w << 16) | (sampler.v << 8) | lookup | sampler.u;
        control = (sampler.max_level << 26) | sampler.options | sampler.control |
                  0x3ffc0 | (texture ? 0x40000000 : 0);
        min = sampler.min;
        mag = sampler.mag;
        s.flags.minus(min, 3, 4);
        mode = 0x2000;
    } else {
        address = frame.field(0x409f1b, row, 4);
        min = frame.field(0x409f1e, row);
        mode = frame.field(0x409f20, row, 0x6c);
        frame.at(0x409f23); address = s.flags.shift(address, 8, 4);
        frame.at(0x409f26); address = s.flags.logic(address | min, 4);
        min = frame.field(0x409f28, row, -4u);
        frame.at(0x409f2b); mode = s.flags.logic(mode & 0xffff, 4);
        frame.at(0x409f30); control = r(s.memory, 0x411700 + mode * 4);
        mode = frame.field(0x409f37, row, 0x28);
        frame.at(0x409f3a); address = s.flags.shift(address, 8, 4);
        frame.at(0x409f3d); address = s.flags.logic(address | control, 4);
        control = frame.field(0x409f3f, row, 0x18);
        frame.at(0x409f42); control = s.flags.shift(control, 26, 4);
        frame.at(0x409f45); control = s.flags.logic(control | mode, 4);
        mode = frame.field(0x409f47, binding, 0x814);
        frame.at(0x409f4d); address = s.flags.logic(address | min, 4);
        frame.at(0x409f4f); control = s.flags.logic(control | r(s.memory, row + 0x20), 4);
        frame.at(0x409f52); control = s.flags.logic(control | 0x3ffc0, 4);
        frame.at(0x409f58); s.flags.logic(mode, 4);
        frame.at(0x409f5a);
        if (!s.flags.zf) {
            frame.at(0x409f5c); control = s.flags.logic(control | 0x40000000, 4);
        }
        min = frame.field(0x409f62, row, 12);
        frame.at(0x409f65); s.flags.minus(min, 3, 4);
        mag = frame.field(0x409f68, row, 8);
        frame.at(0x409f6b); mode = 0x2000;
    }
    frame.store(0x409f70, s.gp[esp], 20, mode);
}

inline void sampler_filter(const Frame &frame) {
    auto &s = frame.s;
    auto &mode = s.gp[eax], &mag = s.gp[ecx], &min = s.gp[edx];
    auto &row = s.gp[esi], &control = s.gp[edi];
    frame.at(0x409f74);
    if (s.flags.cf) {
        frame.at(0x409f76); s.flags.minus(mag, 3, 4);
        frame.at(0x409f79);
        if (s.flags.cf) return;
        frame.at(0x409f7b); s.flags.minus(min, 3, 4);
    }
    frame.at(0x409f7e);
    if (s.flags.cf || s.flags.zf) {
        frame.at(0x409f80); s.flags.minus(mag, 3, 4);
        frame.at(0x409f83);
        if (s.flags.cf || s.flags.zf) {
            mode = frame.field(0x409f85, row, 0x1c);
            frame.at(0x409f88); s.flags.logic(mode, 4);
            frame.at(0x409f8a);
            if (s.flags.zf) {
                frame.at(0x409f8c); min = 1;
                frame.at(0x409f91); mode = s.flags.shift(mode, 4, 4);
                frame.at(0x409f94); mag = min;
                frame.at(0x409f96); control = s.flags.logic(control | mode, 4);
                frame.at(0x409f98);
            } else {
                frame.at(0x409f9a); mode = s.flags.increment(mode, 4, true);
                frame.at(0x409f9b); min = 2;
                frame.at(0x409fa0); mode = s.flags.shift(mode, 4, 4);
                frame.at(0x409fa3); mag = min;
                frame.at(0x409fa5); control = s.flags.logic(control | mode, 4);
                frame.at(0x409fa7);
            }
            return;
        }
    }
    frame.at(0x409fa9); s.flags.minus(min, 5, 4);
    frame.at(0x409fac);
    if (!s.flags.zf) {
        frame.at(0x409fae); s.flags.minus(mag, 5, 4);
        frame.at(0x409fb1);
    }
    if (s.flags.zf) {
        frame.at(0x409fb3); mode = 0x4000;
    }
    frame.at(0x409fb8); mode = s.flags.logic(mode | 0x70000, 4);
    frame.store(0x409fbd, s.gp[esp], 20, mode);
    frame.at(0x409fc1); min = 2;
    frame.at(0x409fc6); mag = 4;
}

// x87 rounding occurs at the original FSTP. The spill's C1 and the
// conversion's SSE exceptions both survive, even on a rejected store.
template<class Convert, class Spill>
void sampler_bias(const Frame &frame, Convert &convert, Spill &spill) {
    using namespace physics_step_detail;
    auto &s = frame.s;
    auto &value = s.gp[eax], &stack = s.gp[esp];
    frame.at(0x409fcb); value = s.gp[edi];
    frame.at(0x409fcd); value = s.flags.logic(value | 0x40000000, 4);
    frame.store(0x409fd2, s.gp[ebx], 0, value);
    value = frame.field(0x409fd4, s.gp[esi], 0x14);
    frame.store(0x409fd7, stack, 16, value);
    value = frame.field(0x409fdb, stack, 40);
    s.fp.push(ext(f(frame.field(0x409fdf, stack, 16))));
    s.fp.status &= ~0x200u;
    frame.at(0x409fe3); s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, value + 0x968))));
    frame.push(0x409fe9, s.gp[ecx]);
    frame.at(0x409fea); s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a26c))));
    frame.at(0x409ff0); s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0cc))));
    frame.at(0x409ff6);
    w(s.memory, s.observe, 0x409ff6, stack, 4, spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    frame.push(0x409ff9, 0x409ffe);
    convert();
    frame.at(0x409ffe); s.flags.minus(value, -4096u, 4);
    frame.at(0x40a003);
    if (s.flags.sf != s.flags.of) {
        frame.at(0x40a005); value = -4096u;
        frame.at(0x40a00a);
    } else {
        frame.at(0x40a00c); s.flags.minus(value, 4095, 4);
        frame.at(0x40a011);
        if (!s.flags.zf && s.flags.sf == s.flags.of) {
            frame.at(0x40a013); value = 4095;
        }
    }
}

template<class Dispatch> void sampler_packet(const Frame &frame, Dispatch &dispatch) {
    auto &s = frame.s;
    auto &cursor = s.gp[eax], &method = s.gp[ecx], &bits = s.gp[edx];
    auto &base = s.gp[ebx], &stack = s.gp[esp], &row = s.gp[esi];
    frame.at(0x40a018); s.flags.minus(r(s.memory, row + 0x2c), 25, 4);
    frame.at(0x40a01c);
    if (!s.flags.cf) {
        frame.store(0x40a01e, stack, 16, 0xc0000000);
        frame.at(0x40a026);
    } else {
        base = frame.field(0x40a028, row, 0x24);
        frame.store(0x40a02b, stack, 16, base);
    }
    base = frame.field(0x40a02f, row, 0x10);
    frame.at(0x40a032); bits *= 3;
    frame.at(0x40a035); base = s.flags.plus(base, bits, 4);
    frame.at(0x40a037); bits = r(s.memory, 0x40daa4 + base * 4);
    base = frame.field(0x40a03e, stack, 16);
    frame.at(0x40a042); cursor = s.flags.logic(cursor & 0x1fff, 4);
    frame.at(0x40a047); cursor = s.flags.logic(cursor | bits, 4);
    bits = frame.field(0x40a049, stack, 20);
    frame.at(0x40a04d); method = s.flags.shift(method, 24, 4);
    frame.at(0x40a050); cursor = s.flags.logic(cursor | method, 4);
    frame.at(0x40a052); cursor = s.flags.logic(cursor | base, 4);
    base = frame.field(0x40a054, stack, 40);
    method = frame.field(0x40a058, base, 4);
    frame.at(0x40a05b); cursor = s.flags.logic(cursor | bits, 4);
    frame.store(0x40a05d, stack, 20, cursor);
    cursor = frame.field(0x40a061, base);
    frame.at(0x40a063); s.flags.minus(cursor, method, 4);
    frame.at(0x40a065);
    if (!s.flags.cf) frame.refill(0x40a067, dispatch);
    method = frame.field(0x40a076, stack, 28);
    frame.at(0x40a07a); bits = 0x3fff4 + method;
    frame.store(0x40a080, cursor, 0, bits);
    bits = frame.field(0x40a082, stack, 20);
    frame.store(0x40a086, cursor, 4, s.gp[ebp]);
    frame.store(0x40a089, cursor, 8, s.gp[edi]);
    frame.store(0x40a08c, cursor, 12, method);
    frame.store(0x40a08f, cursor, 16, bits);
    frame.publish(0x40a092, base, 20);
    base = frame.field(0x40a097, stack, 24);
}

template<class Convert, class Spill, class Dispatch>
bool emit_samplers(WorldState &s, Convert convert, Spill spill, Dispatch dispatch) {
    if (!enabled(s)) return false;
    const Frame frame(s, 0x409ee0, 0x40a0cf);
    auto &remaining = s.gp[eax], &method = s.gp[ecx], &mask = s.gp[edx];
    auto &binding = s.gp[ebx], &stack = s.gp[esp], &row = s.gp[esi];
    frame.at(0x409ee0); stack = s.flags.minus(stack, 20, 4);
    frame.push(0x409ee3, binding);
    binding = frame.field(0x409ee4, stack, 28);
    frame.push(0x409ee8, s.gp[ebp]);
    frame.push(0x409ee9, row);
    frame.at(0x409eea); method = 0x41b14;
    frame.at(0x409eef); binding = s.flags.plus(binding, 0x774, 4);
    frame.push(0x409ef5, s.gp[edi]);
    frame.store(0x409ef6, stack, 28, method);
    frame.store(0x409efa, stack, 24, binding);
    frame.at(0x409efe); row = 0x40eeb4;
    frame.store(0x409f03, stack, 32, stages);
    frame.at(0x409f0b);
    do {
        frame.at(0x409f10); s.flags.logic(r(s.memory, stack + 44, 1) & 1, 1);
        frame.at(0x409f15);
        if (!s.flags.zf) {
            sampler_address(frame);
            sampler_filter(frame);
            sampler_bias(frame, convert, spill);
            sampler_packet(frame, dispatch);
        }
        mask = frame.field(0x40a09b, stack, 44);
        remaining = frame.field(0x40a09f, stack, 32);
        if (frame.quiet()) {
            binding += 4;
            method += 64;
            mask >>= 1;
            row = s.flags.plus(row, sizeof(Sampler), 4);
            remaining = s.flags.increment(remaining, 4, true);
        } else {
            frame.at(0x40a0a3); binding = s.flags.plus(binding, 4, 4);
            frame.at(0x40a0a6); method = s.flags.plus(method, 64, 4);
            frame.at(0x40a0a9); mask = s.flags.right(mask, 1, 4, false);
            frame.at(0x40a0ab); row = s.flags.plus(row, sizeof(Sampler), 4);
            frame.at(0x40a0b1); remaining = s.flags.increment(remaining, 4, true);
        }
        frame.store(0x40a0b2, stack, 24, binding);
        frame.store(0x40a0b6, stack, 28, method);
        frame.store(0x40a0ba, stack, 44, mask);
        frame.store(0x40a0be, stack, 32, remaining);
        frame.at(0x40a0c2);
    } while (!s.flags.zf);
    s.gp[edi] = frame.pop(0x40a0c8);
    row = frame.pop(0x40a0c9);
    s.gp[ebp] = frame.pop(0x40a0ca);
    binding = frame.pop(0x40a0cb);
    frame.at(0x40a0cc); stack = s.flags.plus(stack, 20, 4);
    frame.finish(0x40a0cf, 8);
    return true;
}

} // namespace halo2::native_lens_frame_device
