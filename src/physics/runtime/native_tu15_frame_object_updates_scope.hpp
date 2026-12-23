#pragma once
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_marker_product.hpp"
#include "physics/runtime/native_tu15_basis_matrix_systems.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace halo2::native_frame_object_updates {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Validate = bool (*)(const void *,const Owner &,const Services &) noexcept;
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
using native_frame_gather::overlaps;
using native_frame_gather::view;
using native_frame_gather::Product;
namespace basis = native_basis_matrix::basis_matrix;

struct IslandCounts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, tick{}, cluster{}, empty{}, active{}, rows{}, stores{};
    ~IslandCounts() {
        if (calls)
            std::fprintf(stderr,"Native component island: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
                         "tick=%llu cluster=%llu empty=%llu active=%llu rows=%llu stores=%llu\n",
                         calls,direct,policy,inputs,writes,tick,cluster,empty,active,rows,stores);
    }
};
struct ChannelCounts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, linear{}, angular{}, defaults{}, stores{};
    ~ChannelCounts() {
        if (calls)
            std::fprintf(stderr,"Native phantom channels: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
                         "linear=%llu angular=%llu defaults=%llu stores=%llu\n",
                         calls,direct,policy,inputs,writes,linear,angular,defaults,stores);
    }
};
struct Counts {
    const char *name;
    bool velocity;
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, branches{}, stores{};
    unsigned long long linear{}, angular{}, single{}, multiple{}, presented{};
    ~Counts() {
        if (!calls) return;
        if (velocity)
            std::fprintf(stderr, "Native %s: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
                         "notify=%llu linear=%llu angular=%llu stores=%llu\n",
                         name,calls,direct,policy,inputs,writes,branches,linear,angular,stores);
        else
            std::fprintf(stderr, "Native %s: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
                         "single=%llu multiple=%llu presented=%llu parent=%llu stores=%llu\n",
                         name,calls,direct,policy,inputs,writes,single,multiple,presented,branches,stores);
    }
};
template<class Arguments>
auto metrics() -> std::conditional_t<std::is_same_v<Arguments,Island>, IslandCounts,
                  std::conditional_t<std::is_same_v<Arguments,Channel>, ChannelCounts, Counts>> * {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled) return nullptr;
    if constexpr (std::is_same_v<Arguments,Island>) {
        thread_local IslandCounts counts;
        return &counts;
    } else if constexpr (std::is_same_v<Arguments,Channel>) {
        thread_local ChannelCounts counts;
        return &counts;
    } else {
        constexpr bool velocity = std::is_same_v<Arguments,Velocity>;
        thread_local Counts counts{velocity ? "phantom velocity" : "component frame", velocity};
        return &counts;
    }
}

inline bool reference() {
    static const bool disabled =
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS");
    return disabled;
}
inline bool reference_velocity() {
    static const bool disabled = reference() || std::getenv("HALO2_REFERENCE_FRAME_PHANTOM_VELOCITY") ||
        std::getenv("HALO2_REFERENCE_OBJECT_SUBTREE") || std::getenv("HALO2_VERIFY_OBJECT_SUBTREE") ||
        std::getenv("HALO2_REFERENCE_VEHICLE_POSE_UPDATE");
    return disabled;
}
inline bool reference_channels() {
    static const bool disabled = reference_velocity() || std::getenv("HALO2_REFERENCE_FRAME_PHANTOM_CHANNELS") ||
        std::getenv("HALO2_REFERENCE_MODEL_PRT_HELPERS");
    return disabled;
}
inline bool reference_frame() {
    static const bool disabled = reference() || std::getenv("HALO2_REFERENCE_FRAME_COMPONENT_FRAME") ||
        std::getenv("HALO2_REFERENCE_OBJECT_MOTION_TAIL") || std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL") ||
        std::getenv("HALO2_REFERENCE_OBJECT_MODEL_VIEW") || std::getenv("HALO2_VERIFY_OBJECT_MODEL_VIEW") ||
        std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES") || std::getenv("HALO2_REFERENCE_VEHICLE_TRANSFORMS") ||
        std::getenv("HALO2_REFERENCE_MATRIX_INPUTS") ||
        std::getenv("HALO2_REFERENCE_MATRIX_LEAVES") || std::getenv("HALO2_VERIFY_MATRIX_LEAVES") ||
        std::getenv("HALO2_REFERENCE_BASIS_MATRIX") || std::getenv("HALO2_VERIFY_BASIS_MATRIX");
    return disabled;
}
inline bool reference_island() {
    static const bool disabled = reference() || std::getenv("HALO2_REFERENCE_FRAME_COMPONENT_ISLAND") ||
        std::getenv("HALO2_REFERENCE_PHANTOM_ISLAND") || std::getenv("HALO2_REFERENCE_BODY_ISLAND_TRANSFER") ||
        std::getenv("HALO2_REFERENCE_OBJECT_SUBTREE") || std::getenv("HALO2_VERIFY_OBJECT_SUBTREE") ||
        std::getenv("HALO2_REFERENCE_OBJECT_MOTION_TAIL") || std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL") ||
        std::getenv("HALO2_REFERENCE_CHARACTER_GROUND_CONTACT") || std::getenv("HALO2_VERIFY_CHARACTER_GROUND_CONTACT") ||
        std::getenv("HALO2_REFERENCE_OBJECT_COMPONENT_TICK");
    return disabled;
}

// Every borrowed field is read-only for this call, including through
// secondary mappings. The cursor can never alias an input or an output.
struct Fields {
    const SourceRuntimeMemory &bank;
    Bytes cursor, stack, output{};
    bool separate(Bytes bytes) const {
        return !bytes.empty() && !overlaps(cursor,bytes) && !overlaps(stack,bytes) &&
               (output.empty() || !overlaps(output,bytes));
    }
    Bytes get(std::uint64_t address, Word n) const {
        const auto bytes = view(bank,address,n);
        return separate(bytes) ? bytes : Bytes{};
    }
};
struct Objects {
    Bytes array, data, row;
    Word table{}, rows{}, object{};
    bool lookup(const Fields &fields, Word handle) {
        array = fields.get(0x4ecbd0,4);
        if (array.empty()) return false;
        table = load<Word>(array);
        data = fields.get(std::uint64_t(table) + 0x44,4);
        if (data.empty()) return false;
        rows = load<Word>(data);
        row = fields.get(std::uint64_t(rows) + 12*(handle & 0xffff) + 8,4);
        if (row.empty()) return false;
        object = load<Word>(row);
        return true;
    }
};

// Reuse the 144BF0 arithmetic, including the original SSE operand order
// and MXCSR effects. Position, forward and up occupy nine adjacent words.
struct Basis {
    Product &out;
    State &state;
    Bytes vectors;
    Word scale;
    Word load32(basis::Access role, Word offset) const {
        return role == basis::Access::one ? scale : load<Word>(vectors,offset);
    }
    void store32(basis::Access, Word address, Word value) { out.word(address,value); }
    void cleared() { state.xmm[0] = _mm_setzero_ps(); }
    void crossed(const basis::Left &left) {
        state.xmm[1] = _mm_set_ss(std::bit_cast<float>(left.y));
        state.xmm[2] = _mm_set_ss(std::bit_cast<float>(left.x));
        state.xmm[3] = _mm_set_ss(std::bit_cast<float>(left.uz_fy));
    }
    void build(Word target) { basis::compose(*this,*this,12,24,0,target); }
};

// At 144BF0 the first scalar store precedes all three register saves.
struct SavedBasis : Basis {
    Word sp,ebx,ebp,edi;
    void store32(basis::Access role,Word address,Word value) {
        out.word(address,value);
        if(role==basis::Access::scale_store) {
            out.word(sp-4,ebx);
            out.word(sp-8,ebp);
            out.word(sp-12,edi);
        }
    }
};

struct Placement {
    const SourceRuntimeNativeWriteLease &lease;
    const void *journal;
    Word entry, component;
};

class Scope {
    const Owner owner;
    const Services &live;
    const void *world;
    const Validate valid;
    const std::optional<Placement> placement;
    const Provider *previous{Provider::current};
    const Provider provider{this, reference_velocity() ? nullptr : enter<Velocity>,
                                  reference_frame() ? nullptr : enter<Frame>,
                                  reference_island() ? nullptr : enter<Island>,
                                  reference_channels() ? nullptr : enter<Channel>};

    bool admitted(State &s, Word *cursor) const {
        const auto *pc = s.live_instruction_cursor();
        if (!native_basis_matrix::sse::available || std::endian::native != std::endian::little ||
            !world || !valid || &s.memory != &owner.bank || &s.services != &live ||
            !owner.unwatched || !owner.receipts || cursor != &owner.cursor ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || s.fp.top || (s.other_flags & 0x400) || !pc || pc->position != cursor ||
            !State::has_literal_service_sites(*pc) || (pc->first_trace && *pc->first_trace) ||
            (pc->second_trace && *pc->second_trace) || !live.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live) ||
            !valid(world,owner,live) || (_mm_getcsr() & 0x1f80) != 0x1f80) return false;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        unsigned short control;
        asm volatile("fnstcw %0" : "=m"(control));
        return (control & 63) == 63;
#else
        return false;
#endif
    }

    enum class Result { completed, inputs, writes };
    bool watched(std::span<const Range> ranges) const {
        for (auto range : ranges)
            if (!owner.unwatched(owner.receipts,range.address,range.bytes)) return true;
        return false;
    }

    // BE718 / BE72F call Scene's 1D8C80 / 1D8D80 with body index zero.
    // Prove each input independent of the return word and destination, even
    // through another mapping. Only direct pages guarantee that inspecting
    // the future loads cannot consume a monitored read or realize a field.
    Result deliver(State &s, const Registers &g, Channel args, ChannelCounts *stats) const {
        const bool angular = args.site == angular_site;
        const Word top = g[4], local = angular ? 0x1cu : 0x28u;
        if ((!angular && args.site != linear_site) || owner.cursor != args.site || g[5] != args.component ||
            (top & 3) || top < 4 || top-4 < owner.low || std::uint64_t(top)+local+12 > owner.high ||
            args.output != top+local) return Result::inputs;
        const auto page = [&](std::uint64_t at, Word bytes) -> Bytes {
            if (at > 0xffffffffu) return {};
            const auto *p = owner.bank.direct_page(Word(at),bytes);
            return p ? Bytes{p->bytes+(at & 4095u),bytes} : Bytes{};
        };
        Fields fields{owner.bank,std::as_bytes(std::span(&owner.cursor,1)),page(top-4,4)};
        if (fields.stack.empty() || overlaps(fields.stack,fields.cursor)) return Result::inputs;
        const auto get = [&](std::uint64_t at, Word bytes) {
            const auto block = page(at,bytes);
            return fields.separate(block) ? block : Bytes{};
        };
        fields.output = get(args.output,12);
        if (fields.output.empty()) return Result::inputs;
        const auto body = get(std::uint64_t(args.component)+0x70,4);
        if (body.empty()) return Result::inputs;
        const Word rows = load<Word>(body);
        const auto first = get(std::uint64_t(rows)+0x40,4);
        if (first.empty()) return Result::inputs;
        const Word descriptor = load<Word>(first);
        const auto flag = get(std::uint64_t(descriptor)+0x40,1);
        if (flag.empty()) return Result::inputs;
        const auto disabled = load<std::uint8_t>(flag);
        const auto base = get(disabled ? 0x474d04u : std::uint64_t(descriptor)+0x3c,4);
        if (base.empty()) return Result::inputs;
        const Word data = load<Word>(base), offset = angular ? 0x50 : 0x40;
        const auto source = get(std::uint64_t(data)+(disabled ? 0 : offset),12);
        if (source.empty()) return Result::inputs;
        const std::array ranges{Range{top-4,4},Range{args.output,12}};
        if (watched(ranges)) return Result::writes;
        Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if (!window) return Result::writes;

        const auto put = [&](Word at, Word value) {
            if (!window.store(at,std::as_bytes(std::span(&value,1)))) std::terminate();
        };
        put(top-4,args.site+5);
        s.gp = g;
        s.gp[1] = args.output;
        if (disabled) {
            // The default is a live three-word vector. The moves alternate
            // loads and stores, leave Y in EAX, Z in EDX and preserve XMM.
            put(args.output,load<Word>(source));
            s.gp[0] = load<Word>(source,4);
            put(args.output+4,s.gp[0]);
            s.gp[2] = load<Word>(source,8);
            put(args.output+8,s.gp[2]);
            s.flags.logic(disabled,1);
        } else {
            // Authored channels load Z and Y into cleared MOVSS lanes before
            // loading X. ADD owns the final flags. The two MOVSS values undergo no
            // floating-point arithmetic.
            const auto z = load<Word>(source,8), y = load<Word>(source,4);
            s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(z)));
            s.xmm[1] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(y)));
            s.flags.plus(data,offset,4);
            s.gp[0] = load<Word>(source);
            s.gp[2] = rows & 0xffffff00u;
            put(args.output,s.gp[0]);
            put(args.output+4,y);
            put(args.output+8,z);
        }
        // Scene's native channel does not publish child instruction PCs.
        // The private RET consumes exactly the disjoint word written above.
        s.fp.status = s.fp.word();
        if (stats) {
            stats->linear += !angular;
            stats->angular += angular;
            stats->defaults += disabled != 0;
            stats->stores += window.writes();
        }
        return Result::completed;
    }

    // BE74C..BE753. The low argument byte is zero. The three-word
    // velocity inputs may coincide with one another. They must both
    // be independent of all bytes this call can change.
    Result deliver(State &s, const Registers &g, Velocity args, Counts *stats) const {
        const Word top = g[4];
        const Word depth = args.linear ? (args.arg_pushed ? 16u : 20u) : (args.arg_pushed ? 12u : 16u);
        const Word arg_bytes = args.arg_pushed ? 4u : 0u;
        if ((top & 3) || top < depth || top-depth < owner.low || std::uint64_t(top)+arg_bytes > owner.high ||
            g[0] != args.handle || g[1] != args.linear || g[7] != args.angular) return Result::inputs;
        const auto scratch = view(owner.bank,top-depth,depth+arg_bytes);
        Fields fields{owner.bank,std::as_bytes(std::span(&owner.cursor,1)),scratch};
        if (scratch.empty() || overlaps(scratch,fields.cursor)) return Result::inputs;
        if (args.arg_pushed && load<Word>(scratch,depth) != 0u) return Result::inputs;
        Objects objects;
        if (!objects.lookup(fields,args.handle)) return Result::inputs;
        const Word mask = (args.linear ? 0x10 : 0) | (args.angular ? 0x20 : 0);
        const Word size = mask == 0x30 ? 24 : 12;
        const auto target = std::uint64_t(objects.object) + (args.linear ? 0x88 : 0x94);
        if (mask) {
            fields.output = fields.get(target,size);
            if (fields.output.empty() || !fields.separate(objects.array) || !fields.separate(objects.data) ||
                !fields.separate(objects.row)) return Result::inputs;
            const auto notice = fields.get(std::uint64_t(objects.object)+0xd4,4);
            if (notice.empty()) return Result::inputs;
            // B97EA requires the live network owner. Decide before any
            // write so the checked route sees the same original inputs.
            if (load<Word>(notice) != ~0u) {
                if (stats) ++stats->branches;
                return Result::inputs;
            }
        }
        const auto linear = args.linear ? fields.get(args.linear,12) : Bytes{};
        const auto angular = args.angular ? fields.get(args.angular,12) : Bytes{};
        if ((args.linear && linear.empty()) || (args.angular && angular.empty())) return Result::inputs;
        const std::array writes{Range{top-depth,depth},Range{Word(target),size}};
        const auto ranges = std::span(writes).first(mask ? 2 : 1);
        if (watched(ranges)) return Result::writes;
        Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if (!window) return Result::writes;

        if (args.arg_pushed) {
            const std::array saved{g[5],g[6],g[3],args.resume};
            if (!window.store_words(top-depth,std::span(saved).last(depth/4))) std::terminate();
        } else {
            const std::array saved{g[5],g[6],g[3],args.resume,0u};
            if (!window.store_words(top-depth,std::span(saved).last(depth/4))) std::terminate();
        }
        const auto copy = [&](Word dest, Bytes vector) {
            const auto words = load<std::array<Word,3>>(vector);
            if (!window.store_words(dest,words)) std::terminate();
        };
        if (args.linear) copy(objects.object+0x88,linear);
        if (args.angular) copy(objects.object+0x94,angular);
        s.gp = g;
        s.gp[0] = mask ? ~0u : (args.handle & 0xffff)*12;
        s.gp[1] = mask ? objects.rows : 0;
        s.gp[2] = mask;
        s.gp[4] = top + arg_bytes;
        if (mask) s.flags.minus(~0u,~0u,4);
        else s.flags.logic(0,4);
        s.fp.status = s.fp.word();
        owner.cursor = 0xb97f1;
        if (stats) {
            stats->linear += args.linear != 0;
            stats->angular += args.angular != 0;
            stats->stores += window.writes();
        }
        return Result::completed;
    }

    // BC190's EBX/EBP/ESI/EDI and the three nested basis saves remain in
    // the real caller stack. At 1DC352 and generic arg_pushed callers the
    // caller already wrote [top-4].
    Result deliver(State &s, const Registers &g, Frame args, Counts *stats) const {
        const bool multiple = args.site == multiple_site;
        const bool generic_pushed = !multiple && args.arg_pushed;
        const bool already_pushed = multiple || generic_pushed;
        const Word top = g[4]+(already_pushed ? 4 : 0), offset_out = multiple ? 0x74 : 12;
        if ((top & 3) || top < 40 || top-40 < owner.low || g[0] != args.handle)
            return Result::inputs;
        if (generic_pushed) {
            if (placement || top > owner.high || args.output > 0xffffffcbu) return Result::inputs;
        } else {
            if (std::uint64_t(top)+offset_out+52 > owner.high || args.output != top+offset_out ||
                (multiple ? owner.cursor != 0x1dc34f : (args.site != single_site || g[2] != args.output)))
                return Result::inputs;
        }
        const auto stack = view(owner.bank,top-40,generic_pushed ? 40 : 40+offset_out+52);
        Fields fields{owner.bank,std::as_bytes(std::span(&owner.cursor,1)),stack};
        if (stack.empty() || overlaps(stack,fields.cursor)) return Result::inputs;
        if (generic_pushed) {
            if (load<Word>(stack,36) != args.output) return Result::inputs;
            const auto out_view = view(owner.bank,args.output,52);
            if (out_view.empty() || overlaps(out_view,stack) || overlaps(out_view,fields.cursor))
                return Result::inputs;
            fields.output = out_view;
        } else if (multiple && (load<Word>(stack,36) != args.output || fields.get(std::uint64_t(g[7])+8,4).empty()))
            return Result::inputs;
        Objects objects;
        if (!objects.lookup(fields,args.handle)) return Result::inputs;
        const auto source = std::uint64_t(objects.object);
        const auto vectors = fields.get(source+0x64,36);
        const auto scale = fields.get(0x46a0d0,4);
        const auto parent = fields.get(source+0x14,4);
        if (vectors.empty() || scale.empty() || parent.empty()) return Result::inputs;
        const Word handle = load<Word>(parent);
        Word node{}, offset{}, relative{};
        Bytes left;
        if (handle != ~0u) {
            const auto row = fields.get(std::uint64_t(objects.rows)+12*(handle & 0xffff)+8,4);
            const auto index = fields.get(source+0x18,1);
            if (row.empty() || index.empty()) return Result::inputs;
            const auto object = std::int64_t(load<Word>(row));
            const auto start = fields.get(object+0x116,2);
            if (start.empty()) return Result::inputs;
            const auto base = object + 52*load<std::int8_t>(index);
            const auto delta = load<std::int16_t>(start);
            if (base < 0 || base > ~0u || base+delta < 0 || base+delta > ~0u) return Result::inputs;
            offset = Word(base);
            relative = Word(delta);
            node = offset+relative;
            left = fields.get(node,52);
            if (left.empty()) return Result::inputs;
        }
        const Word bytes = already_pushed ? 36 : 40;
        const std::array writes{Range{top-40,bytes},Range{args.output,52}};
        std::optional<Window> aperture;
        if (placement) {
            // Presented 1DC270 owns its stack for the call. This is its
            // SUB ESP,13C and the two saved words, before either BC190
            // argument. The intervening locals are checked but never stored.
            const auto &p = *placement;
            if (!p.journal || !p.lease || p.entry > owner.high ||
                std::uint64_t(top)+0x144u != p.entry || g[7] != p.component)
                return Result::inputs;
            const Range area{top-40,40+offset_out+52};
            if (!owner.unwatched(owner.receipts,area.address,area.bytes)) return Result::writes;
            aperture.emplace(owner.bank,area,owner.serial,std::array{owner.receipts,p.journal},
                             Window::WithinCall{p.lease});
        } else {
            if (watched(writes)) return Result::writes;
            aperture.emplace(owner.bank,writes,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        }
        auto &window = *aperture;
        if (!window) return Result::writes;

        const std::array saved{objects.object,objects.table,args.output,0xbc1bdu,g[7],g[6],g[5],g[3],
                               args.site+5u,args.output};
        if (!window.store_words(top-40,std::span(saved).first(bytes/4))) std::terminate();
        Product out{window};
        Basis{out,s,vectors,load<Word>(scale)}.build(args.output);
        s.gp = g;
        s.gp[0] = args.output;
        s.gp[4] = top;
        if (handle == ~0u) {
            s.gp[1] = load<Word>(vectors,8);
            s.gp[2] = load<Word>(vectors,4);
            s.flags.minus(handle,~0u,4);
        } else {
            // BC1E6 pushes EBX over 144BF0's return, then the nested
            // CALL overwrites its EBX save. The right operand is also
            // the destination, just as on the original in-place product.
            out.word(top-28,args.output);
            out.word(top-32,0xbc1ee);
            s.gp[1] = s.flags.plus(relative,offset,4);
            s.gp[2] = args.output;
            const auto *right_ptr = generic_pushed ? fields.output.data() : (stack.data()+40+offset_out);
            native_tu15_leaves::compose_transform(out,s.xmm,left.data(),right_ptr,args.output);
            if (stats) ++stats->branches;
        }
        s.fp.status = s.fp.word();
        owner.cursor = 0xbc1f4;
        if (stats) {
            if (placement) ++stats->presented;
            if (already_pushed) ++stats->multiple;
            else ++stats->single;
            stats->stores += window.writes();
        }
        return Result::completed;
    }

    // The component tick saves ESI. The cluster caller saves EBP and ESI.
    // Direct callers already hold component in ESI (saves == 0).
    // 1D9EC0 receives the component in ESI. Its inner 315C90 stores each
    // activity byte over the high byte of the saved ECX at [ESP+15].
    Result deliver(State &s, const Registers &g, Island args, IslandCounts *stats) const {
        namespace field = native_phantom_island_detail;
        const bool tick = args.site == tick_site;
        const bool cluster = args.site == cluster_site;
        const bool direct_caller = !tick && !cluster;
        const Word saves = tick ? 4 : (cluster ? 8 : 0);
        if ((g[4] & 3) || g[4] < 28+saves || g[4] > owner.high ||
            (tick ? args.component != g[7] :
             (cluster ? args.component != g[2] + 160u*(g[0] & 0xffffu) :
              args.component != g[6])))
            return Result::inputs;
        const Word top = g[4]-saves;
        const auto count_bytes = view(owner.bank,std::uint64_t(args.component)+field::component_count,4);
        if (count_bytes.empty()) return Result::inputs;
        const Word count = load<Word>(count_bytes);
        const bool positive = std::bit_cast<std::int32_t>(count) > 0;
        const Word start = top-(positive ? 28 : 16);
        if (start < owner.low) return Result::inputs;
        const auto stack = view(owner.bank,start,g[4]-start);
        Fields fields{owner.bank,std::as_bytes(std::span(&owner.cursor,1)),stack};
        if (stack.empty() || overlaps(stack,fields.cursor) || !fields.separate(count_bytes)) return Result::inputs;

        // Read only visited rows. An earlier active body can make an
        // inaccessible later row irrelevant. Any input aliasing a save,
        // argument, return or output keeps the original ordered route.
        Word rows{}, active{};
        if (positive) {
            const auto data = fields.get(std::uint64_t(args.component)+field::component_entries,4);
            if (data.empty()) return Result::inputs;
            const auto base = std::uint64_t(load<Word>(data));
            while (rows < count && !active) {
                const auto row = fields.get(base+std::uint64_t(rows)*field::entry_stride+field::entry_body,4);
                if (row.empty()) return Result::inputs;
                const auto body = fields.get(std::uint64_t(load<Word>(row))+field::body_island,4);
                if (body.empty()) return Result::inputs;
                if (const auto island = load<Word>(body)) {
                    const auto flag = fields.get(std::uint64_t(island)+field::island_active,1);
                    if (flag.empty()) return Result::inputs;
                    active = load<std::uint8_t>(flag);
                }
                ++rows;
            }
        }

        const Range range{start,g[4]-start};
        if (watched(std::span(&range,1))) return Result::writes;
        Window window(owner.bank,range,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        const std::array saved{g[7],cluster ? args.component : g[5],g[3],g[1],args.site+5u,g[6],g[5]};
        const auto words = std::span(saved).subspan(positive ? 0 : 1,(positive ? 5 : 4)+saves/4);
        if (!window.store_words(top-(positive ? 20 : 16),words)) std::terminate();
        const Word output = top-5;
        const std::array nested{0x1d9ee2u,output};
        for (Word row = 0; row < rows; ++row) {
            const std::byte value{std::uint8_t(row+1 == rows ? active : 0)};
            if (!window.store_words(top-28,nested) || !window.store(output,std::span(&value,1)))
                std::terminate();
        }
        s.gp = g;
        s.gp[4] = top;
        s.gp[6] = args.component;
        if (cluster) s.gp[5] = args.component;
        if (positive) {
            s.gp[1] = (s.gp[1] & 0xffffffu) | (active << 24);
            s.gp[2] = output;
            if (active) s.flags.minus(active,0,1);
            else s.flags.minus(rows,count,4);
        } else s.flags.logic(count,4);
        // AL is a boolean. EAX retains the output pointer's high bytes on
        // the active exit and the signed count's high bytes otherwise.
        s.gp[0] = ((active ? output : count) & 0xffffff00u) | Word(active != 0);
        s.fp.status = s.fp.word();
        owner.cursor = !positive ? 0x1d9f05u : active ? 0x1d9effu : 0x1d9ef8u;
        if (stats) {
            if (tick || direct_caller) ++stats->tick;
            else ++stats->cluster;
            stats->empty += !positive;
            stats->active += active != 0;
            stats->rows += rows;
            stats->stores += window.writes();
        }
        return Result::completed;
    }

    template<class Arguments>
    static bool enter(const void *context, State &s, const Registers &g, Word *cursor, Arguments args) {
        const auto &self = *static_cast<const Scope *>(context);
        auto *stats = metrics<Arguments>();
        if (stats) ++stats->calls;
        if (!self.admitted(s,cursor)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = self.deliver(s,g,args,stats);
        if (stats) {
            if (result == Result::completed) ++stats->direct;
            else if (result == Result::inputs) ++stats->inputs;
            else ++stats->writes;
        }
        return result == Result::completed;
    }
public:
    Scope(Owner owner, const Services &services, const void *world, Validate valid)
        : owner(owner), live(services), world(world), valid(valid) { Provider::current = &provider; }
    Scope(Owner owner, const Services &services, const void *world, Validate valid, Placement caller)
        : owner(owner), live(services), world(world), valid(valid), placement(caller),
          provider{this, nullptr, reference_frame() ? nullptr : enter<Frame>, nullptr, nullptr} {
        Provider::current = previous ? nullptr : &provider;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous; }
};
} // namespace halo2::native_frame_object_updates
