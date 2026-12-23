// Included with the collision ray fixture. The child consumes a packet
// once and modifies its first word, registers and floating-point status.
namespace roots {
namespace root = native_frame_particle_root;
using Abi = SourcePhysicsWorldRuntimeAbi;
enum class Kind {
    normal, exception, crossed, observed, guarded, anchored, missing, shortened, stale,
    unsealed, wrong_frame, wrong_owner, reference_only
};
struct Outcome {
    Result ray;
    Abi state{};
    std::uint64_t serial{};
    bool published{};
};
Outcome invoke(Kind kind, Word seed, bool fast) {
    Outcome sample;
    auto &out = sample.ray;
    SourceRuntimeMemory bank;
    using Access = SourceRuntimeMemory::Access;
    const Word sp = kind == Kind::crossed ? low + 4096 - 12 : low + 0x200;
    bank.mount(low, std::vector<std::byte>(kind == Kind::missing ? sp - low + 20 : high - low),
               Access::ReadWrite, "root ray");
    Services services;
    const auto thread = std::this_thread::get_id();
    services.instruction = [&](Word pc) { out.pc = pc; };
    services.instruction_cursor = {&out.pc, nullptr, nullptr, sites, thread,
                                   &services.instruction.target_type(), true, true};
    services.required_owner = World{&out, kind == Kind::exception ? Mode::fault : Mode::ordinary, root::entry, sp};
    services.required_owner_policy = {&services.required_owner.target_type(), thread, &out, World::matches};
    if (kind != Kind::unsealed) PhysicsLiveWorldTu15::seal(services);
    if (kind == Kind::wrong_owner) services.required_owner_policy.owner = &services;
    const auto watch = [&](Word at, std::size_t bytes) {
        out.events.push_back(at);
        out.events.push_back(Word(bytes));
        if (kind == Kind::guarded && at == sp + 4 * (seed % 7)) throw std::runtime_error("interrupted root packet");
    };
    if (kind == Kind::observed) source_runtime_register_write_observer(bank, &out, watch);
    if (kind == Kind::guarded) source_runtime_register_write_guard(bank, &out, watch);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const Word anchor = kind == Kind::anchored ? sp + seed % 28 : 0u;
    rays::Owner owner{bank, serial, &anchor, out.pc, low, kind == Kind::shortened ? sp + 27 : high,
        [](const void *p, Word at, std::size_t bytes) noexcept {
            return *static_cast<const Word *>(p) - at >= bytes;
        }};
    std::mt19937 rng(seed);
    const Arguments args{sp, Word(rng()), 0x60041400, 0x60041420, ~0u, ~0u, 0x60041500};
    const std::array words{0x60300000u, args.mask, args.origin, args.displacement, ~0u, ~0u, args.result};
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    auto &a = sample.state;
    for (auto &g : a.gp) g = rng();
    for (auto &lane : a.xmm) for (auto &v : lane) v = rng();
    a.gp[4] = sp;
    a.fs_base = rng();
    a.eflags = 2 | (rng() & 0x8d5);
    a.x87_status = seed & 63;
    const auto fp = SourcePhysicsFactoryFloatingPoint{0x27f, 0x1f80u | (seed & 63) | ((seed & 3) << 13)};
    a.floating_point = fp;
    const auto host = _mm_getcsr();
    try {
        sample.published = fast && root::prepare(owner, args);
        if (!sample.published)
            for (Word i = 0; i < words.size(); ++i) put(sp + i * 4, words[i]);
        if (kind == Kind::stale) put(sp + 4 * (seed % 6 + 1), words[seed % 6 + 1] ^ 0x100);
        if (kind == Kind::wrong_frame) a.gp[4] += 4;
        const auto through_live = [&](Live &s) {
            const auto *packet = s.primary_ray.take();
            check(packet && !s.primary_ray.take(), "root packet consumed twice");
            ++out.typed;
            child(s, packet->value());
        };
        if (!sample.published || !root::deliver<Live>(owner, services, a, fp, args, through_live)) {
            physics_step_detail::FpScope control(fp);
            const SourcePhysicsContactRecordObserver observer;
            Live s{bank, observer, services, Image::TitleUpdate15};
            s.load(a);
            const auto actual = s.gp[4];
            auto arg = [&](Word i) { return physics_step_detail::r(bank, actual + 4 * i); };
            try {
                child(s, Arguments{actual, arg(1), arg(2), arg(3), arg(4), arg(5), arg(6)});
            } catch (...) {
                a = s.save();
                throw;
            }
            a = s.save();
        }
    } catch (const std::exception &e) {
        out.error = e.what();
    }
    check(_mm_getcsr() == host, "root ray leaked hardware control");
    if (kind == Kind::observed) source_runtime_unregister_write_observer(bank, &out);
    if (kind == Kind::guarded) source_runtime_unregister_write_guard(bank, &out);
    sample.serial = serial.load();
    out.memory = bank.checkpoint();
    return sample;
}

void exercise() {
    const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_PARTICLE_ROOT") ||
                          std::getenv("HALO2_REFERENCE_FRAME_PARTICLE_RAY");
    check(disabled == root::reference(), "unexpected particle root control");
    unsigned pairs{}, admissions{}, resumptions{}, faults{};
    for (unsigned seed = 0; seed < 84; ++seed)
        for (unsigned i = 0; i < unsigned(Kind::reference_only); ++i) {
            const auto kind = Kind(i);
            const auto a = invoke(kind, seed, false);
            const auto b = invoke(kind, seed, true);
            const auto &x = a.ray;
            const auto &y = b.ray;
            const bool typed = !root::reference() && kind <= Kind::crossed;
            const bool stopped = kind == Kind::guarded || kind == Kind::missing;
            if (y.typed != unsigned(typed) || b.published != (!root::reference() &&
                    (kind <= Kind::crossed || kind >= Kind::stale)) ||
                x.children != unsigned(!stopped) || x.children != y.children ||
                x.packet != y.packet || x.events != y.events || x.pc != y.pc ||
                x.memory != y.memory || x.error != y.error || a.serial != b.serial ||
                !x.error.empty() != (stopped || kind == Kind::exception) ||
                !motion_transfer_test::same(a.state, b.state)) {
                std::cerr << "root kind=" << i << " seed=" << seed << " published=" << b.published
                          << " typed=" << y.typed << " events=" << x.events.size() << '/' << y.events.size()
                          << " serial=" << a.serial << '/' << b.serial << " child=" << y.children
                          << " error=" << x.error << '/' << y.error << '\n';
                throw std::logic_error("root ray mismatch");
            }
            ++pairs;
            admissions += y.typed;
            resumptions += b.published && !y.typed;
            faults += !y.error.empty();
        }
    std::cout << "particle root comparisons=" << pairs << " typed=" << admissions
              << " resumed=" << resumptions << " faults=" << faults << '\n';
}
} // namespace roots
