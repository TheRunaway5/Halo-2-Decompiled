#pragma once

#include "physics/runtime/native_tu15_frame_motion_vector.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_crt_angle.hpp"
#ifdef HALO2_NATIVE_FRAME_MOTION_CENTER
#include "physics/runtime/native_tu15_rotated_vector.hpp"
#endif
#include <cstdio>

namespace halo2::native_frame_motion_vector {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, target{}, source{}, refused{};
    unsigned long long place_linear{}, place_angular{}, object_linear{}, object_angular{};
    unsigned long long center_calls{}, center_direct{}, center_policy{}, center_source{}, center_refused{};
    unsigned long long angle_calls{}, angle_direct{}, angle_policy{}, angle_source{}, angle_refused{};
    ~Counts() {
        if (calls || center_calls || angle_calls)
            std::fprintf(stderr,"Native motion vectors: calls=%llu direct=%llu policy=%llu target=%llu source=%llu "
                "refused=%llu place_linear=%llu place_angular=%llu object_linear=%llu object_angular=%llu "
                "inputs=%llu stores=%llu center_calls=%llu center_direct=%llu center_policy=%llu center_source=%llu "
                "center_refused=%llu center_inputs=%llu center_stores=%llu "
                "angle_calls=%llu angle_direct=%llu angle_policy=%llu angle_source=%llu angle_refused=%llu "
                "angle_stores=%llu\n", calls,direct,policy,target,source,refused,
                place_linear,place_angular,object_linear,object_angular,direct,4*direct,
                center_calls,center_direct,center_policy,center_source,center_refused,2*center_direct,15*center_direct,
                angle_calls,angle_direct,angle_policy,angle_source,angle_refused,6*angle_direct);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts result;
    return &result;
}

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_MOTION_VECTOR", "HALO2_REFERENCE_BODY_PLACE_2E58F0",
                "HALO2_REFERENCE_ITEM_LIGHT_PLACE", "HALO2_VERIFY_ITEM_LIGHT_PLACE",
                "HALO2_REFERENCE_ITEM_LIGHT_AIM", "HALO2_VERIFY_ITEM_LIGHT_AIM",
                "HALO2_REFERENCE_VEHICLE_CONTACT_UPDATES", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_PHANTOM_REMAP", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

#if defined(__x86_64__) && !defined(_MSC_VER)
enum class Result { direct, policy, target, source, refused };
struct Site {
    Word table_load, local;
    bool angular;
};
inline Site describe(Word site) {
    switch (site) {
    case 0x2e596d: return {0x2e5966,0x40,false};
    case 0x2e5a46: return {0x2e5a3f,0x20,true};
    case 0x1d90f3: return {0x1d90ec,0x10,false};
    case 0x1d9181: return {0x1d917a,0x10,true};
    default: return {};
    }
}

inline bool aliases(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return before(a.data(),b.data()+b.size()) && before(b.data(),a.data()+a.size());
}

#ifdef HALO2_NATIVE_FRAME_MOTION_CENTER
// The two arguments identify the vector and quaternion. 2E5810 also
// publishes the intermediate product to the destination before loading
// the quaternion again. Only retain inputs when none alias those stores.
struct Center {
    State &s;
    SourceRuntimeNativeWriteWindow &writes;
    Word &cursor;
    Word one;
    decltype(State::gp) &gp = s.gp;
    std::array<Word,4> quaternion{};
    Word rounded{};

    void at(Word pc) { cursor = pc; }
    void store(Word pc, Word address, Word value) {
        at(pc);
        if (!writes.store(address,std::as_bytes(std::span(&value,1)))) std::terminate();
    }
    void store_vector(Word pc, Word address, __m128 value) {
        at(pc);
        const auto bytes = std::as_bytes(std::span(&value,1));
        if (!writes.store(address,bytes.first(8)) || !writes.store(address+8,bytes.last(8))) std::terminate();
    }
    void save(Word pc, Word offset, Word value) {
        quaternion[3] = value;
        store(pc,gp[4]+offset,value);
    }
    void write_scalar(Word pc, Word address, __m128 value) {
        rounded = std::bit_cast<Word>(_mm_cvtss_f32(value));
        store(pc,address,rounded);
    }
    void save_fp(Word pc, Word offset) {
        rounded = std::bit_cast<Word>(physics_step_detail::spill(s.fp.st(0)));
        store(pc,gp[4]+offset,rounded);
    }
    Word load(Word, Word) const { return one; }
    __m128 read_vector(Word, Word) const { return std::bit_cast<__m128>(quaternion); }
    __m128 scalar(Word, Word) const { return _mm_set_ss(std::bit_cast<float>(rounded)); }
    void extend(Word pc, Word) {
        s.fp.push(physics_step_detail::ext(std::bit_cast<float>(pc == 0x2e5822 ? quaternion[3] : rounded)));
    }
};

inline Result center(State &s, const Owner &owner, Word vector, Word quaternion) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    using namespace native_object_tick_detail::boundary;
    auto &gp = s.gp;
    const Word sp = gp[esp];
    if (sp < 48 || sp-48 < owner.low || std::uint64_t(sp)+64 > owner.high ||
        ((sp | vector | quaternion) & 15u) || vector < gp[edi] ||
        vector != gp[edi]+0x20 || vector != gp[eax] || quaternion != gp[ebx]) return Result::source;
    std::array<Word,4> vbits, qbits;
    Word one;
    {
        const auto frame = owner.bank.try_read_view(sp-48,112);
        if (!frame) return Result::source;
        const native_frame_inputs::Inputs inputs{owner.bank,*frame};
        const auto constant = inputs.view(0x46a0d0,4);
        const auto v = inputs.view(vector,16);
        const auto q = inputs.view(quaternion,16);
        const auto cursor = std::as_bytes(std::span(&owner.cursor,1));
        if (constant.empty() || v.empty() || q.empty() || aliases(*frame,cursor) ||
            aliases(constant,cursor) || aliases(v,cursor) || aliases(q,cursor)) return Result::source;
        one = load<Word>(constant);
        std::memcpy(vbits.data(),v.data(),16);
        std::memcpy(qbits.data(),q.data(),16);
    }
    if (!owner.unwatched(owner.receipts,sp-36,36) || !owner.unwatched(owner.receipts,sp+48,16))
        return Result::refused;
    const std::array ranges{Range{sp-36,36},Range{sp+48,16}};
    Window writes(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!writes) return Result::refused;
    Center frame_call{s,writes,owner.cursor,one,gp,qbits};
    frame_call.store(0x2e5908,sp-4,vector);
    frame_call.store(0x2e5909,sp-8,quaternion);
    gp[ecx] = sp+48;
    frame_call.store(0x2e590e,sp-12,0x2e5913);
    frame_call.store(0x2e5810,sp-16,gp[ebp]);
    gp[esp] = s.flags.minus(s.flags.logic(sp-16,4),0x20,4);
    s.xmm[1] = std::bit_cast<__m128>(vbits);
    gp[eax] = quaternion;
    native_object_motion_tail::transform::rotate_components(frame_call);
    gp[esp] = sp;
    owner.cursor = 0x2e58e2;
    s.fp.status = s.fp.word();
    return Result::direct;
}
#endif

// 2E59C4 reloads the absolute single from the caller's spill. For finite
// [0,1) and CW=027F neither the domain error nor the precision handler can
// run. 32CCF5 still overlays the low half of the saved EDX with FNSTCW.
inline Result angle(State &s, const Owner &owner, Word magnitude) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    using namespace native_object_tick_detail::boundary;
    if (native_motion_transfer::controls().x87_control_word != 0x27fu) return Result::policy;
    if (magnitude >= 0x3f800000u) return Result::source;
    auto &gp = s.gp;
    const Word sp = gp[esp];
    if (sp < 24 || sp-24 < owner.low || std::uint64_t(sp)+32 > owner.high || (sp & 15u))
        return Result::source;
    Word policy;
    {
        const auto frame = owner.bank.try_read_view(sp-24,56);
        if (!frame) return Result::source;
        const auto values = native_motion_transfer::constants<0x48d4f4>(owner.bank,*frame,&owner.cursor);
        if (!values) return Result::source;
        policy = values->front();
    }
    if (!owner.unwatched(owner.receipts,sp-24,16) || !owner.unwatched(owner.receipts,sp-4,4))
        return Result::refused;
    const std::array ranges{Range{sp-24,16},Range{sp-4,4}};
    Window writes(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!writes) return Result::refused;
    const auto store = [&](Word pc, Word address, auto value) {
        owner.cursor = pc;
        if (!writes.store(address,std::as_bytes(std::span(&value,1)))) std::terminate();
    };
    s.fp.push(physics_step_detail::ext(std::bit_cast<float>(magnitude)));
    store(0x2e59c8,sp-4,0x2e59cdu);
    const auto bits = native_tu15_x87::double_spill(s.fp.st(0),s.fp.status);
    store(0x32ccdb,sp-16,bits);
    store(0x32ccde,sp-20,0x32cce3u);
    gp[eax] = static_cast<Word>(bits >> 32) & 0x7ff00000u;
    store(0x32cce3,sp-20,0x32cce8u);
    store(0x32ccf5,sp-24,gp[edx]);
    asm volatile("fwait" ::: "memory");
    store(0x32ccf7,sp-24,std::uint16_t{0x27f});
    native_tu15_crt_angle::interior<false>(s.fp,[&](Word pc){ owner.cursor = pc; });
    if (!policy) {
        gp[ecx] = 0x46e514u;
        gp[eax] |= 0x27fu;
    }
    gp[edx] = (gp[edx] & 0xffff0000u) | 0x27fu;
    s.flags.plus(sp-16,0xc,4);
    owner.cursor = 0x32cceb;
    s.fp.status = s.fp.word();
    return Result::direct;
}

// The caller owns an exact write window and a checked setter. The two
// pushes and the two MOVAPS halves remain separate ordered stores.
inline void commit(State &s, const Owner &owner, const Request &call, SourceRuntimeNativeWriteWindow &window,
                   Word target, Word output, std::span<const std::byte,16> value) {
    const Word sp = call.stack;
    const auto push = [&](Word pc, Word address, Word word) {
        owner.cursor = pc;
        if (!window.store(address,std::as_bytes(std::span(&word,1)))) std::terminate();
    };
    push(call.site-1,sp-4,call.vector);
    push(call.site,sp-8,call.site+3);
    std::memcpy(&s.xmm[0],value.data(),16);
    owner.cursor = target+7;
    if (!window.store(output,Bytes{value}.first(8)) || !window.store(output+8,Bytes{value}.last(8)))
        std::terminate();
    owner.cursor = target+11;
    s.fp.status = s.fp.word();
}

inline void count_direct(Counts &stats, Word site) {
    ++stats.direct;
    switch (site) {
    case 0x2e596d: ++stats.place_linear; break;
    case 0x2e5a46: ++stats.place_angular; break;
    case 0x1d90f3: ++stats.object_linear; break;
    case 0x1d9181: ++stats.object_angular; break;
    }
}

// 3239F0 and 323A00 load a whole aligned vector before the original
// split 64-bit stores. Issue neither PUSH until every access is ordinary
// and the slot lookup cannot see a deferred PUSH or a cursor write.
inline Result transfer(State &s, const Owner &owner, const Request &call, Site site) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    const Word sp = call.stack;
    const Word slot = site.angular ? 0x54u : 0x50u;
    const Word offset = site.angular ? 0x50u : 0x40u;
    const Word target = site.angular ? 0x323a00u : 0x3239f0u;
    const Word output = call.motion + offset;
    if (sp < 8 || sp-8 < owner.low || std::uint64_t(sp)+site.local+16 > owner.high ||
        call.vector != sp+site.local || ((call.vector | output) & 15u) ||
        output < call.motion || call.table+slot < call.table) return Result::source;
    std::array<std::byte,16> value;
    {
        const auto pending = owner.bank.try_read_view(sp-8,8);
        if (!pending) return Result::source;
        const auto cursor = std::as_bytes(std::span(&owner.cursor,1));
        const native_frame_inputs::Inputs fields{owner.bank,*pending};
        const auto method = fields.view(call.table+slot,4);
        if (method.empty() || aliases(*pending,cursor) || aliases(method,cursor)) return Result::source;
        if (load<Word>(method) != target) return Result::target;
        const auto source = fields.view(call.vector,16);
        const auto destination = fields.view(output,16);
        if (source.empty() || destination.empty() || aliases(source,cursor) || aliases(destination,cursor) ||
            aliases(source,destination) || aliases(method,source) || aliases(method,destination))
            return Result::source;
        std::memcpy(value.data(),source.data(),16);
    }
    if (!owner.unwatched(owner.receipts,sp-8,8) || !owner.unwatched(owner.receipts,output,16))
        return Result::refused;
    const std::array ranges{Range{sp-8,8},Range{output,16}};
    Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
    if (!window) return Result::refused;
    commit(s,owner,call,window,target,output,std::span(value));
    return Result::direct;
}
#endif

template<class World>
class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    inline static thread_local const Scope *active_{};
    const Scope *previous_scope_ = active_;
    static auto center_callback() -> decltype(Provider::center) {
#if defined(HALO2_NATIVE_FRAME_MOTION_CENTER) && defined(__x86_64__) && !defined(_MSC_VER)
        static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_MOTION_CENTER") != nullptr;
        if (!disabled)
            return [](const void *ctx, State &s, const Word *cursor, Word v, Word q) {
                return static_cast<const Scope *>(ctx)->rotate(s,cursor,v,q);
            };
#endif
        return nullptr;
    }
    static auto angle_callback() -> decltype(Provider::angle) {
#if defined(__x86_64__) && !defined(_MSC_VER)
        static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_MOTION_ANGLE") ||
            std::getenv("HALO2_REFERENCE_TINY_LEAVES") || std::getenv("HALO2_VERIFY_TINY_LEAVES");
        if (!disabled)
            return [](const void *ctx, State &s, const Word *cursor, Word value) {
                return static_cast<const Scope *>(ctx)->measure(s,cursor,value);
            };
#endif
        return nullptr;
    }
    const Provider binding_{this, [](const void *self, State &s, const Word *cursor, const Request &call) {
        return static_cast<const Scope *>(self)->invoke(s,cursor,call);
    },center_callback(),angle_callback()};

#if defined(__x86_64__) && !defined(_MSC_VER)
    bool admitted(const State &s, const Word *cursor, Word pc) const {
        return cursor == &owner_.cursor && *cursor == pc &&
            !s.fp.top && !(s.fp.status & 0x8080u) && !(s.other_flags & 0x400u) &&
            !world_.body_pose_publication_active &&
            native_motion_transfer::admit(world_,owner_,services_,s,&owner_.cursor);
    }
    bool measure(State &s, const Word *cursor, Word value) const {
        const Result result = admitted(s,cursor,0x2e59c4) ? angle(s,owner_,value) : Result::policy;
        if (auto *stats = counts()) {
            ++stats->angle_calls;
            switch (result) {
            case Result::direct: ++stats->angle_direct; break;
            case Result::policy: ++stats->angle_policy; break;
            case Result::source: ++stats->angle_source; break;
            case Result::refused: ++stats->angle_refused; break;
            case Result::target: std::terminate();
            }
        }
        return result == Result::direct;
    }
#ifdef HALO2_NATIVE_FRAME_MOTION_CENTER
    bool rotate(State &s, const Word *cursor, Word v, Word q) const {
        const Result result = admitted(s,cursor,0x2e5902) ? center(s,owner_,v,q) : Result::policy;
        if (auto *stats = counts()) {
            ++stats->center_calls;
            switch (result) {
            case Result::direct: ++stats->center_direct; break;
            case Result::policy: ++stats->center_policy; break;
            case Result::source: ++stats->center_source; break;
            case Result::refused: ++stats->center_refused; break;
            case Result::target: std::terminate();
            }
        }
        return result == Result::direct;
    }
#endif
#endif

    bool invoke(State &s, const Word *cursor, const Request &call) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        const Site site = describe(call.site);
        Result result = Result::policy;
        if (site.table_load && admitted(s,cursor,site.table_load))
            result = transfer(s,owner_,call,site);
        if (stats) {
            switch (result) {
            case Result::direct:
                count_direct(*stats,call.site);
                break;
            case Result::policy: ++stats->policy; break;
            case Result::target: ++stats->target; break;
            case Result::source: ++stats->source; break;
            case Result::refused: ++stats->refused; break;
            }
        }
        return result == Result::direct;
#else
        return false;
#endif
    }
public:
    // An acceleration call shares our setter only under this exact live
    // frame. Reject a copied provider or a nested, displaced World.
    static bool covers(const Owner &o, const Services &services, const World &world) {
        const auto *p = active_;
        if (!p || p->previous_ || p->previous_scope_ || Provider::current != &p->binding_ ||
            &services != &p->services_ || &world != &p->world_) return false;
        const auto &v = p->owner_;
        return &v.bank == &o.bank && &v.serial == &o.serial && v.receipts == o.receipts &&
            &v.cursor == &o.cursor && v.low == o.low && v.high == o.high && v.unwatched == o.unwatched;
    }
    Scope(const Owner &owner, const Services &services, const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        active_ = this;
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &binding_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; active_ = previous_scope_; }
};
} // namespace halo2::native_frame_motion_vector
