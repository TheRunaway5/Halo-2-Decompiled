#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_frame_agent_pair_entry.hpp"
#include "physics/runtime/native_tu15_frame_collection_entry.hpp"
#include "physics/runtime/native_tu15_collision_pair_2f88d0.hpp"
#include "physics/runtime/native_tu15_object_collision_pairs.hpp"
#include "physics/runtime/native_tu15_child_agents.hpp"
#include "physics/runtime/native_tu15_physics_capsule_sweep.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace halo2;
using namespace native_frame_pair_cache;
namespace pair = halo2::native_collision_pair_2f88d0_detail;

template<class T> void read(T &v) {
    if (!std::cin.read(reinterpret_cast<char *>(&v), sizeof(v)))
        throw std::runtime_error("missing pair input");
}
template<class T> void send(const T &v) { std::cout.write(reinterpret_cast<const char *>(&v), sizeof v); }

struct Unexpected {
    const void *owner;
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::runtime_error("unexpected call to the shared world dispatcher");
    }
    static bool matches(const Services::RequiredOwner &handler, const void *identity) noexcept {
        const auto *view = handler.target<Unexpected>();
        return view && view->owner == identity;
    }
};
// Stop at the first nested CALL. The port must expose the same pushed
// words and child ABI as the TU1.5 image before either callee executes.
namespace collect = halo2::native_frame_collection;
struct CollectionState : State {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
struct Stop { Word address; };
bool agent_entry(State &parent, const Owner &owner, const collect::Registers &gp,
                 const collect::Flags &flags, const Agent &args) {
    auto dispatch = [](State &, Word target, Word pc, bool tail) {
        if (tail || pc != 0x2f8932u) throw std::runtime_error("unexpected agent child");
        throw Stop{target};
    };
    auto denied = [](State &) { throw std::runtime_error("unexpected compound pair"); };
    return run_agent<State>(parent, owner, gp, flags, args, dispatch, denied);
}
bool collection_entry(State &parent, const Owner &owner, const collect::Registers &gp,
                      const collect::Flags &flags, const collect::Arguments &args) {
    auto dispatch = [](CollectionState &, Word, Word) { throw std::runtime_error("unexpected virtual"); };
    auto group = [](CollectionState &) { throw Stop{0x2e98d0u}; };
    auto filter = [](CollectionState &) { throw Stop{0x1f76a0u}; };
    auto denied = [](CollectionState &) { throw std::runtime_error("unexpected nested call"); };
    native_world_leaves_detail::ChildShapeChildren children{filter, denied, denied, dispatch};
    native_world_leaves_detail::AabbQueryChildren queries{denied, denied, denied, dispatch};
    return collect::run<CollectionState>(parent, owner, gp, flags, args, dispatch, group, children, queries);
}
namespace weld = halo2::native_frame_weld;
namespace world = halo2::native_world_leaves_detail;
struct Receipt {
    bool anchors(Word, std::size_t) const { return false; }
};
void run_weld(State &parent, const Owner &owner, Services &services, Word &pc) {
    CollectionState child{parent.memory, parent.observe, services, parent.image};
    native_frame_simplex::copy_pair_state(child, parent);
    Receipt receipt;
    using Policy = halo2::native_collection_exchange::Scope;
    Policy collection(owner.bank, owner.serial, services, receipt, Policy::Access::collection, Policy::TraversalCalls::world);
    weld::Scope authority(owner, &services,
        [](const void *live, const Owner &owner, const Services &current) noexcept {
            return live == &current && Unexpected::matches(current.required_owner, &owner.bank);
        });
    auto denied = [](auto &&...) { throw std::logic_error("unexpected predicate route"); };
    auto kernel = [&](world::Port<CollectionState> &port) {
        namespace logic = halo2::native_world_leaves::contact_weld;
        world::WeldAbi frame(port, denied, port.gp[4] + 12u, port.gp[5]);
        world::Memory memory{port, frame};
        const auto parameter = memory.load32(logic::Access::parameter_argument, port.gp[5] + 24u);
        const auto first = memory.load32(logic::Access::contact_argument, port.gp[5] + 8u);
        if (!frame.try_verdict(first, port.gp[7] + port.gp[6] + 0x50u, parameter).has_value())
            throw std::logic_error("predicate declined");
        port.publish(0x30418bu);
    };
    world::run_kernel(child, world::Publication{&pc, {}}, kernel);
    native_frame_simplex::copy_pair_state(parent, child);
}
int main() {
    while (std::cin.peek() != EOF) {
        Word pc, status, mxcsr;
        SourcePhysicsWorldRuntimeAbi abi{};
        read(pc); read(abi.gp); read(abi.eflags); read(abi.xmm);
        read(status); read(mxcsr);
        abi.x87_status = status;
        const auto site = pc;
        std::array<std::array<Word,2>,6> regions;
        read(regions);
        SourceRuntimeMemory bank;
        for (auto [address,size] : regions) {
            if (size != 4096u) return 2;
            std::vector<std::byte> data(size);
            if (!std::cin.read(reinterpret_cast<char *>(data.data()),size)) return 3;
            if (site == 0x304170u && address == 0x41d000u) {
                // The live threshold has a four-byte view and no direct page.
                const auto fragment = [&](unsigned from, unsigned to) {
                    bank.mount(address + from, std::vector<std::byte>(data.begin() + from, data.begin() + to),
                               SourceRuntimeMemory::Access::ReadOnly, "weld image");
                };
                fragment(0, 24);
                fragment(24, 28);
                fragment(28, size);
                if (bank.direct_page(address + 24, 4) || !bank.try_read_view(address + 24, 4)) return 6;
            } else bank.mount(address, std::move(data), SourceRuntimeMemory::Access::ReadWrite, "fixture");
        }
        Services services;
        bool trace = false;
        const std::array sites{0x38846eu,0x21f590u,0x33b595u};
        services.instruction = [&](Word at) { pc = at; };
        services.instruction_cursor = {&pc, &trace, nullptr, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Unexpected{&bank};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          &bank, Unexpected::matches};
        SourcePhysicsContactRecordObserver observer;
        State s(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(abi);
        SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
        Owner owner{bank, serial, &bank, pc, regions[0][0], regions[0][0] + regions[0][1],
                    [](const void *, Word, std::size_t) noexcept { return true; }};
        pair::ClockSamples clocks;
        auto denied = [](auto &&...) { throw std::runtime_error("unexpected ordinary pair route"); };
        pair::Pair caller(s, &pc, static_cast<native_object_tick_detail::Trace<State> *>(nullptr),
                          denied, denied, clocks);
        Scope active(owner, services, &bank,
            [](const void *world, const Owner &permit, const Services &live) noexcept {
                return &permit.bank == world && Unexpected::matches(live.required_owner, world);
            }, collection_entry, agent_entry);
        caller.load();
        _mm_setcsr(mxcsr);
        if (site == 0x2f8909u) caller.relative_transform();
        else if (site == 0x304170u) run_weld(s, owner, services, pc);
        else if (site == 0x2f899cu) caller.closest_points();
        else if (site == 0x2f89bau) caller.rotate_contact_normal();
        else if (site == 0x2f892eu) caller.shape_type();
        else if (site == 0x2f4ac5u || site == 0x2f4ae3u) {
            native_object_motion_tail::pairs::CollisionPairs<State, decltype(denied)> query(s, &pc, nullptr, denied);
            query.load();
            try {
                if (site == 0x2f4ac5u) query.filter();
                else query.fetch_shape();
                throw std::runtime_error("missing collection child");
            } catch (const Stop &call) {
                if (call.address != (site == 0x2f4ac5u ? 0x2e98d0u : 0x1f76a0u)) return 5;
            }
        } else if (site == 0x2f49e3u || site == 0x2f4a8cu || site == 0x2f4b05u) {
            native_object_motion_tail::pairs::CollisionPairs<State, decltype(denied)> query(s, &pc, nullptr, denied);
            query.load();
            if (site == 0x2f49e3u) query.relative_transform();
            else if (site == 0x2f4a8cu) query.shape_type<0x2f4a8cu>();
            else query.shape_type<0x2f4b05u>();
        } else if (site == 0x2f2222u) {
            namespace agents = native_child_agents_detail;
            agents::Adapter<State, decltype(denied)> agent(s, &pc, nullptr, denied);
            agent.load();
            agents::Kept kept{agent.gp[3]};
            try {
                agent.agent(agent.gp[0], agent.gp[2], agent.gp[1], kept);
                throw std::runtime_error("missing live agent child");
            } catch (const Stop &stop) {
                if (stop.address != 0x1cbe70u) return 7;
            }
        } else if (site == 0x2f2184u || site == 0x2f2205u) {
            namespace agents = native_child_agents_detail;
            agents::Adapter<State, decltype(denied)> agent(s, &pc, nullptr, denied);
            agent.load();
            agents::Kept kept{};
            if (site == 0x2f2184u) agent.typed(agent.read(site, agent.gp[2] + 0x14, 4), kept);
            else agent.wrapper_type(kept);
        } else if (site == 0x185256u || site == 0x185365u) {
            namespace sweep = native_physics_capsule_sweep_detail;
            sweep::Adapter<State, decltype(denied), decltype(denied)> capsule(s, &pc, nullptr, denied, denied);
            capsule.load();
            sweep::Kept kept{};
            const auto target = capsule.read(site, capsule.gp[site == 0x185256u ? 0 : 2] + 0x14, 4);
            capsule.vcall(site, target, kept);
        } else return 4;
        const Word final_mxcsr = _mm_getcsr();
        const auto output = s.save();
        send(Word(serial.load())); send(pc);
        send(output.gp); send(output.eflags); send(output.xmm);
        send(Word(output.x87_status)); send(final_mxcsr);
        for (auto [address,size] : regions) {
            std::array<std::byte, 4096> bytes;
            bank.read(address, bytes);
            send(bytes);
        }
    }
}
