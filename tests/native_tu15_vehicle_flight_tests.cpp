#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/native_tu15_vehicle_flight.hpp"
#include <iostream>
#include <set>

namespace {
using namespace frame_misc_harness;
using namespace halo2::physics_vehicle_motion_detail;
using Word = std::uint32_t;
using Site = PhysicsInstructionRemapTu15::Binding;
using Run = void (*)(MotionState &);
constexpr Word stack=0x60080300, input=0x11000300, current=0x12000300, output=0x13000300;
constexpr Word table=0x14000300, unit=0x15000300, def=0x16000300, timer=0x17000300;
constexpr Word handle=0xdead0003, tag=0x12340004;
struct Pair { Word entry; Run original, candidate; };
unsigned accepted{}, refused{}, resumed{};
std::set<Word> resumed_sites;
enum class Mode { normal, pages, rebind, resume, trace, stale, interrupt, child_fault, composed, remap };

struct Bank : Memory {
    SourceDirectPageIndex index{};
    Mode mode;
    unsigned stop{};
    mutable std::vector<std::array<Word,3>> events;
    explicit Bank(const Memory &m, Mode test, unsigned cut) : Memory(m.clone()), mode(test), stop(cut) {
        if (mode == Mode::pages || mode == Mode::rebind || mode == Mode::composed) {
            direct_pages_ = &index;
            for (const auto &[key, _] : pages) bind(key);
        }
    }
    void bind(Word key) {
        auto &slot = index.blocks[key >> 10];
        if (!slot) slot = std::make_unique<SourceDirectPageIndex::Block>();
        (*slot)[key & 1023] = {pages.at(key)->data(), false};
    }
    void observe(Word at, Word bytes, Word write) const {
        events.push_back({at, bytes, write});
        if (mode == Mode::interrupt && events.size() == stop)
            throw std::runtime_error("flight access rejected");
    }
    void read(Word at, std::span<std::byte> bytes) const override {
        observe(at, Word(bytes.size()), 0);
        Memory::read(at, bytes);
    }
    void write(Word at, std::span<const std::byte> bytes) override {
        observe(at, Word(bytes.size()), 1);
        Memory::write(at, bytes);
        if (mode == Mode::rebind) {
            // Even a different owner can be rebound by a backing write.
            for (Word key : {at >> 12, input >> 12, unit >> 12}) {
                auto &data = pages.at(key);
                data = std::make_shared<std::array<std::byte,4096>>(*data);
                bind(key);
            }
        }
    }
};

struct ChildPolicy {
    Mode mode{};
    unsigned index{}, count{};
    bool trace{};
    bool candidate{};
    std::span<Site> remap{};
};
ChildPolicy children;
Word normalize_result;
void child(MotionState &s, Word target) {
    auto &g = s.gp;
    const auto resume = s.pop();
    g[4] -= 4;
    auto entry = mix(entry_hash(s, target), resume);
    for (unsigned i = 0; i < s.fp.count; ++i) {
        std::array<unsigned char,sizeof(long double)> data{};
        std::memcpy(data.data(), &s.fp.lanes[i], 10);
        for (unsigned j = 0; j < 10; ++j) entry = mix(entry, data[j]);
    }
    log_call(entry);
    if (++children.count == children.index) {
        if (children.mode == Mode::resume) {
            children.trace = true;
            resumed_sites.insert(resume);
        }
        if (children.mode == Mode::remap) {
            const Word next = resume - 0xf20;
            for (auto &row : children.remap) if (row.key == next) row.value ^= 0x80000000u;
        }
        if (children.mode == Mode::child_fault) throw std::runtime_error("flight child rejected");
    }
    Word args=0, result=target ^ 0x5522;
    switch (target) {
    case 0xf68c0: result = policy % 4; break;
    case 0xb3350: args = 8; break;
    case 0xf6a00: result = policy % 2; args = 8; break;
    case 0xd3750: s.xmm[0] = _mm_set_ss(policy % 2 ? .45f : -.75f); break;
    case 0xbc200: args = 4; break;
    case 0xf38e0: args = 12; break;
    case 0xf6850: result = policy % 3 != 2; break;
    case 0x1459b0: result = g[0]; break;
    case 0x144a60: result = g[3]; break;
    case 0x20d9a0: args = 20; break;
    case 0xf67b0:
        s.xmm[0] = _mm_set_ss(policy % 7 == 0 ? 0.f : .5f);
        break;
    case 0x30bd0:
        s.xmm[0] = _mm_set_ss(f(normalize_result));
        break;
    default: throw std::runtime_error("unexpected flight child");
    }
    g[4] += 4 + args;
    g[0] = result;
    g[1] += policy;
    g[2] -= resume;
    s.flags.logic(target, 4);
}
void dispatch(MotionState &s, Word target, Word, bool tail) {
    if (tail) throw std::runtime_error("unexpected flight tail");
    child(s, target);
}
void nested(MotionState &s, Word target);
void run_f5890(MotionState &s) { nested(s, 0xf67b0); }
void run_30bd0(MotionState &s) { child(s, 0x30bd0); }
void run_f29c0(MotionState &s) { nested(s, 0xf38e0); }
void run_f5ae0(MotionState &s) { nested(s, 0xf6a00); }
void run_144620(MotionState &s) { nested(s, 0x1459b0); }
void run_1436d0(MotionState &s) { nested(s, 0x144a60); }
void run_2090a0(MotionState &s) { child(s, 0x20d9a0); }
#include "vehicle_flight.inc"
void nested(MotionState &s, Word target) {
    if (children.mode != Mode::composed) return child(s, target);
    log_call(entry_hash(s, target));
    if (target == 0x1459b0) return rotation_product(s);
    for (const auto &pair : pairs)
        if (selected(pair.entry, s.image) == target)
            return (children.candidate ? pair.candidate : pair.original)(s);
    throw std::logic_error("unknown nested flight target");
}

Case fixture(Word entry, Word n) {
    _mm_setcsr(0x1f80);
    std::mt19937 rand(7331 + n);
    std::mt19937_64 floats(39739 + n);
    Case c;
    const Word sp = stack + n % 16;
    random_abi(rand, c, sp);
    c.policy = n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const auto bits = [&]() -> Word {
        if (n >= 32 && n%3 == 1) return special_float(floats);
        if (n >= 32 && n%3 == 2) return rand();
        return u(float(int(rand() % 501)-250)/90.0f);
    };
    for (Word i=0; i<0x300; i+=4) {
        m.put(sp - 0x200 + i, rand());
        m.put(input + i, bits()); m.put(current + i, bits());
        m.put(output + i, bits());
        m.put(unit + 0x80 + i, bits()); m.put(def + i, bits());
    }
    constants(m);
    m.put(0x4ecbd0, table); m.put(table+0x44, table+256);
    m.put(table+264+12*(handle & 0xffff), unit); m.put(unit, tag);
    m.put(0x4f0414, table+0x500); m.put(table+0x508+16*(tag & 0xffff), def);
    m.put(0x51df54, timer); m.put(timer+2, 30, 2); m.put(timer+4, u(1.f/30.f));
    m.put(unit+0x350, 1 + n%4, 1); m.put(unit+0x351, n%80, 1);
    m.put(0x474d08, input+80); m.put(0x474d10, input+64);
    m.put(sp + 4, u(.125f)); m.put(sp + 8, u(1.5f)); m.put(sp + 12, u(1.f/30.f));
    switch (entry) {
    case 0xf29c0:
        g[0] = n%11 == 1 ? input : n%11 == 2 ? current+4 : n%11 == 3 ? sp+4 : output;
        g[1] = input; g[2] = current;
        if (n%11 == 4) m.put(sp+12,0);
        if (n%11 == 5) m.put(sp+8, u(8000.f));
        break;
    case 0x1436d0:
        g[1] = input;
        g[3] = n%11 == 1 ? input+8 : n%11 == 2 ? sp-4 : output;
        break;
    case 0xf5890:
        g[0] = handle;
        if (n%8 == 3) m.put(timer+4,bits());
        break;
    case 0xf5ae0:
        g[0] = handle; g[1] = current;
        m.put(sp + 4,input); m.put(sp + 8,n%8 == 3 ? current+4 : output);
        normalize_result = n%4 == 1 ? 0 : u(1.f);
        break;
    case 0xf5e40:
        if (n < 64) {
            c.abi.x87_depth %= 4;
            c.abi.eflags &= ~0x400u;
        }
        m.put(sp+4, handle); m.put(sp+8, input);
        m.put(input+4, output); m.put(output+0x3c, n%4);
        m.put(0x52be68, current+0x80);
        m.put(0x556554, u(3.14159265f)); m.put(0x556558, u(6.28318531f));
        m.put(unit+0x134, n%3 ? 2 : 0);
        m.put(unit+0x248, n%4 ? 0xffffffffu : handle);
        m.put(unit+0x12c, n%5 ? 0xffffffffu : tag);
        m.put(unit+0x348, (n%4)*8, 2);
        m.put(unit+0x351, n%3 ? 254 : 2, 1);
        m.put(unit+0x354, n%3 ? bits() : 0);
        m.put(unit+0x358, n%3 ? 0 : bits());
        m.put(unit+0x70, bits()); m.put(unit+0x74, bits()); m.put(unit+0x78, bits());
        normalize_result = n%4 == 1 ? 0 : u(1.f);
        break;
    }
    return c;
}

struct Trial {
    Bank memory;
    Result result;
    unsigned called{};
    Trial(const Case &c, const Pair &pair, bool candidate, Mode mode, unsigned stop)
        : memory(c.memory, mode, stop) {
        children = {mode,stop,0,mode == Mode::trace,candidate};
        policy = c.policy;
        SourcePhysicsContactRecordObserver observe=[&](const auto &store) { result.stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices outer, services;
        outer.instruction = [&](Word pc) {
            result.cursor = pc;
            if (children.trace) result.instructions.push_back(pc);
        };
        constexpr Word regular[]{0x38846e,0x21f590,0x33b595};
        outer.instruction_cursor = {&result.cursor, &children.trace, nullptr, regular,
                                    std::this_thread::get_id(), &outer.instruction.target_type(), true, true};
        if (mode == Mode::stale) outer.instruction_cursor.executor = {};
        std::vector<Site> replaced;
        if (mode == Mode::remap) {
            replaced.assign(std::begin(mapping), std::end(mapping));
            children.remap = replaced;
            services.instruction = PhysicsInstructionRemapTu15{&outer, replaced};
        } else services.instruction = PhysicsInstructionRemapTu15{&outer, mapping};
        std::uint16_t saved{};
        asm volatile("fnstcw %0":"=m"(saved));
        const auto before = _mm_getcsr();
        call_log = &result.calls;
        MotionState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(c.abi);
        _mm_setcsr(c.mxcsr);
        try {
            if (candidate) pair.candidate(state);
            else pair.original(state);
        } catch (const std::exception &error) { result.fault=error.what(); }
        called = children.count;
        call_log = nullptr;
        result.mxcsr = _mm_getcsr();
        result.abi = state.save();
        asm volatile("fnclex\n\tfldcw %0"::"m"(saved));
        _mm_setcsr(before);
    }
};

unsigned trials{}, interrupted{}, faults{}, rebinding{}, composed{}, remapped{};
void compare(const Pair &pair, Word seed, Mode mode=Mode::normal, unsigned stop=0) {
    const auto c = fixture(pair.entry, seed);
    const Trial original(c, pair, false, mode, stop);
    const auto &a=original.result;
    const unsigned hits=accepted, declines=refused, returns=resumed;
    const Trial native(c, pair, true, mode, stop);
    const auto &b=native.result;
    const bool reads = mode == Mode::pages || mode == Mode::rebind ||
                       original.memory.events == native.memory.events;
    if (!reads || a.stores != b.stores || a.calls != b.calls || a.fault != b.fault ||
        !original.memory.same(native.memory) || !same_abi(a.abi,b.abi) ||
        a.cursor != b.cursor || a.instructions != b.instructions || a.mxcsr != b.mxcsr) {
        std::cerr << std::hex << "entry=" << pair.entry << " pcs=" << b.cursor << '/' << a.cursor
                  << " flags=" << b.abi.eflags << '/' << a.abi.eflags << " mxcsr=" << b.mxcsr << '/' << a.mxcsr
                  << std::dec << " seed=" << seed << " mode=" << unsigned(mode) << " stop=" << stop
                  << " same-events=" << reads << " stores=" << (a.stores == b.stores)
                  << " calls=" << (a.calls == b.calls) << " errors=" << b.fault << '/' << a.fault
                  << " abi=" << same_abi(a.abi,b.abi);
        for (unsigned i=0;i<8;++i)
            if (a.abi.gp[i]!=b.abi.gp[i]) std::cerr << std::hex << " gp" << i << '=' << b.abi.gp[i] << '/' << a.abi.gp[i];
        for (std::size_t i=0;i<a.stores.size() && i<b.stores.size();++i)
            if (a.stores[i]!=b.stores[i]) {
                auto bits = [](const auto &e) {
                    Word value{};
                    std::memcpy(&value, e.written.data(), std::min(e.written.size(),sizeof(value)));
                    return value;
                };
                std::cerr << std::hex << " store@" << a.stores[i].instruction << '='
                          << bits(b.stores[i]) << '/' << bits(a.stores[i]);
                break;
            }
        std::cerr << '\n';
        throw std::logic_error("vehicle flight comparison failed");
    }
    ++trials;
    if (mode == Mode::rebind) ++rebinding;
    if (mode == Mode::composed && b.fault.empty()) {
        if (!native_vehicle_flight::reference() && accepted - hits < 5) throw std::logic_error("missing nested flight owner");
        ++composed;
    }
    if (mode == Mode::interrupt || mode == Mode::child_fault) {
        if (b.fault.empty()) throw std::logic_error("interruption was not reached");
        ++interrupted;
    }
    if (!b.fault.empty()) ++faults;
    if ((mode == Mode::resume || mode == Mode::remap) && !native_vehicle_flight::reference()) {
        if (resumed == returns || (mode == Mode::resume && b.instructions.empty()))
            throw std::logic_error("missing flight continuation");
        if (mode == Mode::remap) ++remapped;
    } else if (native_vehicle_flight::reference() || mode == Mode::trace || mode == Mode::stale) {
        if (refused == declines) throw std::logic_error("flight observer admission");
    } else if (b.fault.empty() && accepted == hits) throw std::logic_error("missing flight owner");
    if (mode == Mode::normal && seed < 10 && !native_vehicle_flight::reference()) {
        if (!a.fault.empty()) {
            std::cerr << std::hex << "entry=" << pair.entry << " pc=" << a.cursor << std::dec << " seed=" << seed << '\n';
            throw std::logic_error(a.fault);
        }
        for (unsigned cut=1; cut<=original.memory.events.size(); ++cut) compare(pair, seed, Mode::interrupt, cut);
        for (unsigned i=1; i<=original.called; ++i) {
            compare(pair, seed, Mode::child_fault, i);
            compare(pair, seed, Mode::resume, i);
            compare(pair, seed, Mode::remap, i);
        }
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    if (std::string(argv[2]) == "reference") setenv("HALO2_REFERENCE_VEHICLE_FLIGHT", "1", 1);
    for (const auto &pair : pairs) {
        for (Word i=0; i<std::stoul(argv[1]); ++i) {
            compare(pair, i);
            if (pair.entry == 0xf5e40) compare(pair, i, Mode::composed);
            if (i < 32) {
                compare(pair, i, Mode::rebind);
                compare(pair, i, Mode::trace);
                compare(pair, i, Mode::stale);
            } else compare(pair, i, Mode::pages);
        }
    }
    if (!native_vehicle_flight::reference() && resumed_sites.size() != 17)
        throw std::logic_error("not all post-child continuations were exercised");
    if (composed < 10) throw std::logic_error("no nested flight comparison");
    std::cout << "{\"comparisons\":" << trials << ",\"accepted\":" << accepted << ",\"refused\":" << refused
              << ",\"resumed_sites\":" << resumed_sites.size() << ",\"composed\":" << composed
              << ",\"remapped\":" << remapped
              << ",\"resumptions\":" << resumed << ",\"faults\":" << faults << ",\"interrupted\":" << interrupted
              << ",\"rebound\":" << rebinding << "}\n";
}
