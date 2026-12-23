// Use the real private model adapter. Stop at the ray child, where the
// ordinary descendant receives the original World bank and services.
#include "native_tu15_motion_transfer_common.hpp"
#include "halo2/source_model_render_tu15.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "rendering/models/source_model_inline_cpu_bitmap_tu15.hpp"

namespace {
using namespace motion_transfer_test;
namespace ray = native_frame_collision_ray;
using Binding = private_cpu_bitmap::BitmapInstructions;
using Memory = SourcePhysicsContactMemory;
using State = ray::State;
constexpr Word sp = stack + 256;
enum class Mode { ordinary, fault, edited, trace, copy, replaced, unsealed, wrong_bank, stale,
                  unfinished, third_party, other_caller, total };
struct Run {
    Services services;
    SourceRuntimeMemory bank, foreign;
    Mode mode;
    Word site, pc{};
    bool trace{}, consumed{};
    ray::Arguments query{};
};
thread_local Run *current;
struct World {
    Run *run;
    void operator()(Memory &memory, const SourcePhysicsContactRuntimeCall &call, Abi &,
                    const Observer &) const {
        require(&memory == &run->bank && call.target == 0x16c620 && !call.tail, "wrong descendant");
    }
    static bool matches(const Services::RequiredOwner &fn, const void *p) noexcept {
        const auto *owner = fn.target<World>();
        return owner && owner->run == p;
    }
};
struct Live : State {
    using ray::State::State;
    ray::PreparedArguments::Slot primary_ray;
};
bool enter(State &s, const ray::Arguments &args) {
    auto &r = *current;
    require(&s.memory == &r.bank && &s.services == &r.services, "projection leaked to ray");
    return ray::deliver<Live>(s, args, [&](Live &v) {
        const auto *packet = v.primary_ray.take();
        require(packet && !v.primary_ray.take() && packet->value().mask == r.query.mask &&
                packet->value().entry_esp == sp, "wrong prepared packet");
        require(v.gp[1] == r.site && v.gp[4] == sp && !r.consumed, "wrong entry");
        r.consumed = true;
        v.gp[4] += 28;
        v.gp[0] = 0x76540001;
        v.fp.status ^= 0x4000;
        v.xmm[4] = _mm_castsi128_ps(_mm_set1_epi32(21));
        if (r.mode == Mode::fault) throw FormatError("interrupted descriptor");
    });
}
bool valid(const void *p, const ray::Owner &owner, const Services &services) noexcept {
    return current == p && &owner.bank == &current->bank && &services == &current->services &&
        current->mode != Mode::stale;
}
void check(Word site, Mode mode, unsigned sample) {
    Run run{};
    current = &run;
    run.site = site;
    run.mode = mode;
    run.bank.mount(stack, std::vector<std::byte>(4096), Access::ReadWrite, "model");
    const std::array<Word, 7> words{site + 5, 0x2480000f, sp + 128, sp + 192, 4, 5, sp + 256};
    run.bank.write(sp, std::as_bytes(std::span(words)));
    run.query = {sp, words[1], words[2], words[3], words[4], words[5], words[6]};
    auto &svc = run.services;
    svc.instruction = [&](Word pc) { run.pc = pc; };
    svc.instruction_cursor = {&run.pc, &run.trace, nullptr, literal_sites, std::this_thread::get_id(),
                              &svc.instruction.target_type(), true, true};
    svc.required_owner = World{&run};
    svc.required_owner_policy = {&svc.required_owner.target_type(), std::this_thread::get_id(), &run, World::matches};
    if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(svc);
    SourceRuntimeWriteSerial serial(run.bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    ray::Owner owner{run.bank, serial, &run, run.pc, stack, sp + 28};
    ray::Scope route(owner, &run, valid, enter, {&svc, Binding::routes_probe});
    Abi abi{};
    abi.gp[1] = site;
    abi.gp[4] = sp;
    abi.x87_status = sample;
    abi.eflags = 0x202;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x37f, 0x1f80};
    if (mode == Mode::edited) {
        const Word changed = sample + 99;
        run.bank.write(sp + 4 + sample % 6 * 4, std::as_bytes(std::span(&changed, 1)));
    }
    private_cpu_bitmap::run_model_3daf0_with_inline_cpu_bitmaps(
        mode == Mode::wrong_bank ? run.foreign : run.bank, abi, *abi.floating_point, svc, {},
        [](TagHandle, unsigned) -> unsigned { throw std::logic_error("unexpected resource query"); }, 0xd3d90);
    const bool expected = (mode == Mode::ordinary || mode == Mode::fault) && !ray::reference(site);
    require(run.consumed == expected, "wrong projected admission");
    current = nullptr;
}
}

namespace halo2 {
void source_run_model_render_tu15(SourcePhysicsContactMemory &projected, std::uint32_t entry,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &hooked, const SourcePhysicsContactRecordObserver &observer) {
    auto &r = *current;
    const auto *binding = Binding::for_model(projected, hooked, entry);
    require(bool(binding) == (r.mode != Mode::unsealed), "unexpected model binding");
    const auto &active = binding ? binding->routed() : hooked;
    if (r.mode == Mode::unfinished) binding->observe(0xd459d);
    if (r.mode == Mode::trace) r.trace = true;
    Services other = active;
    // This wrapper owns a mutable local table, exposed here by const
    // reference. Replace just its owner and preserve the table identity.
    if (r.mode == Mode::replaced) const_cast<Services&>(active).required_owner = World{&r};
    ray::State s{r.mode == Mode::third_party ? static_cast<Memory&>(r.foreign) : projected,
            observer, r.mode == Mode::copy ? other : active,
            SourcePhysicsContactImage::TitleUpdate15};
    s.load(abi);
    const auto before = s.save();
    bool accepted = false;
    try {
        accepted = ray::Scope::invoke(s, r.mode == Mode::other_caller ? ray::contact : r.site, r.query, false);
    } catch (const FormatError &e) {
        require(r.mode == Mode::fault && std::string_view(e.what()) == "interrupted descriptor", "wrong stop");
        accepted = true;
    }
    if (r.mode == Mode::replaced) const_cast<Services&>(active).required_owner.swap(other.required_owner);
    require(accepted == r.consumed, "lost ray result");
    if (accepted) {
        require(s.gp[0] == 0x76540001 && s.gp[4] == sp + 28 && (s.fp.status & 0x4000) &&
            _mm_cvtsi128_si32(_mm_castps_si128(s.xmm[4])) == 21, "missing ray exit state");
    } else {
        require(same(before, s.save()), "declined ray changed parent state");
        if (r.mode != Mode::wrong_bank && r.mode != Mode::third_party)
            active.required_owner(projected, {r.site, 0x16c620, false}, abi, observer);
    }
}
}

int main() try {
    unsigned cases = 0;
    for (auto site : {ray::probe, ray::secondary_probe})
        for (unsigned m = 0; m < unsigned(Mode::total); ++m)
            for (unsigned i = 0; i < 24; ++i) {
                check(site, Mode(m), i);
                ++cases;
            }
    std::cout << cases << " projected lightmap owner checks passed\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
