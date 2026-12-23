// Each interval supplies Fixture, Result and an observed fallback mode.
// Validate live registers, stop prefix, bank bytes and ordered stores.
namespace {
bool same(const Result &a, const Result &b) {
    const auto &x = a.abi, &y = b.abi;
    return a.memory == b.memory && a.events == b.events && a.stores == b.stores &&
        a.children == b.children && a.stop == b.stop && a.fault == b.fault && a.serial == b.serial &&
        a.pc == b.pc && x.gp == y.gp && x.eflags == y.eflags && x.fs_base == y.fs_base &&
        x.xmm == y.xmm && x.x87_status == y.x87_status && x.x87_depth == y.x87_depth &&
        std::equal(x.x87.begin(), x.x87.begin()+x.x87_depth, y.x87.begin()) &&
        bool(x.active_mmx) == bool(y.active_mmx) &&
        (!x.active_mmx || (x.active_mmx->known_mask == y.active_mmx->known_mask &&
                           x.active_mmx->physical == y.active_mmx->physical)) &&
        x.floating_point->x87_control_word == y.floating_point->x87_control_word &&
        x.floating_point->mxcsr == y.floating_point->mxcsr;
}
std::size_t original(const Json &row, const Result &result) {
    const auto &a = result.abi;
    auto check = [&](const char *key, const Json &value) {
        if (row.at(key) != value) throw std::runtime_error("Original mismatch " + row.at("id").dump() +
            " " + key + " actual=" + value.dump() + " expected=" + row.at(key).dump() + " fault=" + result.fault);
    };
    check("stop", result.stop);
    check("final_gp", a.gp);
    check("final_eflags", a.eflags);
    check("final_xmm", a.xmm);
    check("final_fp", {a.floating_point->x87_control_word, a.x87_status, a.floating_point->mxcsr});
    SourceRuntimeMemory memory;
    memory.restore(result.memory);
    for (const auto &bank : row.at("banks")) {
        const auto after = decode(bank.at("after"));
        require(std::ranges::equal(memory.view(bank.at("address"), after.size()), after),
                "Physical memory mismatch " + row.at("id").dump());
    }
    std::vector<Store> stores;
    for (const auto &s : row.at("writes")) {
        const Word at = s.at("address");
        const auto pre = decode(s.at("before")), post = decode(s.at("written"));
        // The runtime observer records a MOVAPS as low and high halves.
        for (unsigned i = 0; i < pre.size(); i += 8) {
            const auto end = std::min<std::size_t>(i+8u, pre.size());
            stores.push_back({s.at("instruction"), at+i, {pre.begin()+i, pre.begin()+end},
                              {post.begin()+i, post.begin()+end}});
        }
    }
    const auto observed = Fixture(Mode::observed, 0).run(row, true);
    require(!observed.direct && observed.stores == stores && stores.size() == result.serial,
            "Store sequence mismatch " + row.at("id").dump() + " count=" + std::to_string(stores.size()) +
            " observed=" + std::to_string(observed.stores.size()) + " serial=" + std::to_string(result.serial));
    return stores.size();
}
}
