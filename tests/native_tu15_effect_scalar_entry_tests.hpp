// Extra mode of the ordinary scalar comparison. The extracted LiveSupport
// type and cache children run their original instructions. A matched row
// stops on BC8F0 entry, after both arguments and the return were written.
void authored_child(transfer::Parent &parent, const transfer::Prepared &input) {
    transfer::deliver_authored<WorldState>(parent, input, native_object_function_scalar_owner_detail::Children{
        run_10fb70, run_10de40, run_bc8f0, bound::run_bcb70});
}

struct Action {
    Word stop{};
    bool remount{}, overwrite{}, unseal{};
};
thread_local Action action;
void after_authored_type(WorldState &s) {
    auto &f = *s.services.required_owner.target<Fixture::Required>()->self;
    if (action.remount) f.bank.restore(f.bank.checkpoint());
    if (action.overwrite) {
        f.put(s.gp[4] + 24u, 0x61320077u);
        f.put(s.gp[4] + 28u, 0x11223344u);
    }
    if (action.stop) {
        // A write policy installed by a real child must work immediately.
        source_runtime_register_write_guard(f.bank, &f, [&f](Word at, std::size_t n) {
            f.events.insert(f.events.end(), {f.pc, at, Word(n)});
            if (action.stop == f.pc) throw std::runtime_error("post-type guard");
        });
        f.guarded = true;
    }
}

int check_authored(const Json &rows, bool enabled) {
    const auto *stats = transfer::authored_metrics();
    require(stats, "Missing authored transfer counters");
    unsigned admitted{}, compared{}, interrupted{}, changed{}, physical{}, ordered{};
    const auto compare = [&](const Json &row, Test test, Pages pages, bool grant, bool original, Action hook = {}) {
        action = hook;
        after_type = hook.remount || hook.overwrite || hook.stop ? after_authored_type : nullptr;
        const auto run = [&](Route route) {
            Fixture fixture(row, test, route, pages);
            if (!hook.unseal) PhysicsLiveWorldTu15::seal(fixture.services);
            return fixture.run(1, authored_child);
        };
        const auto expected = run(Route::ordinary);
        const auto before = stats->direct;
        const auto result = run(Route::transfer);
        const auto accepted = stats->direct - before;
        if (!same(result.abi, expected.abi) || result.memory != expected.memory ||
            result.events != expected.events || result.writes != expected.writes ||
            result.cursor != expected.cursor || result.observed != expected.observed ||
            result.fault != expected.fault || result.activity != expected.activity ||
            accepted != (enabled && grant)) {
            std::cerr << "authored mismatch " << row.at("name") << " test=" << unsigned(test)
                      << " pages=" << unsigned(pages) << " accepted=" << accepted
                      << " expected=" << (enabled && grant) << " stop=" << hook.stop << " registers="
                      << same(result.abi, expected.abi) << " gp=" << Json{result.abi.gp} << '/' << Json{expected.abi.gp}
                      << " memory=" << (result.memory == expected.memory)
                      << " fault=" << result.fault << '/' << expected.fault << " pc=" << std::hex
                      << result.cursor << '/' << expected.cursor << '\n';
            throw std::runtime_error("Different effect-object transfer");
        }
        if (original) {
            const auto retained = run(Route::original);
            require(same(result.abi, retained.abi) && result.memory == retained.memory &&
                    result.fault == retained.fault, "Different retained effect-object route");
            auto wanted = retained.abi;
            wanted.gp = row.at("final_gp");
            wanted.xmm = row.at("final_xmm");
            wanted.eflags = row.at("final_eflags");
            floating(wanted, row.at("final_fp"));
            if (!same(wanted, result.abi)) {
                std::cerr << "physical error " << row.at("name") << " gp=" << Json{wanted.gp}
                          << '/' << Json{result.abi.gp} << " flags=" << wanted.eflags << '/' << result.abi.eflags
                          << " fault=" << result.fault << '\n';
                throw std::runtime_error("Physical register mismatch");
            }
            SourceRuntimeMemory bank;
            bank.restore(result.memory);
            for (const auto &region : row.at("banks")) {
                const auto after = decode(region.at("after"));
                require(std::ranges::equal(bank.view(region.at("address"), after.size()), after),
                        "Physical memory mismatch");
            }
            const auto logged = Fixture(row, Test::observer, Route::transfer).run(1, authored_child);
            std::vector<Store> stores;
            for (const auto &event : row.at("writes"))
                stores.push_back({event.at("instruction"), event.at("address"),
                                  decode(event.at("before")), decode(event.at("written"))});
            require(stores == logged.observed && stores.size() == result.writes,
                    "Changed store effects or order");
            require(result.fault.empty() == (row.at("stop_before_entries")[0] == 0x17c49cu),
                    "Different physical boundary");
            ++physical;
            ordered += stores.size();
        }
        if (hook.stop) {
            require(result.cursor == hook.stop && result.fault == "post-type guard", "Lost new policy");
            ++interrupted;
        }
        if (hook.overwrite && !hook.stop) {
            require(result.cursor == 0xbcc67u && result.fault == "Unexpected authored row",
                    "Missing live row name");
            SourceRuntimeMemory bank;
            bank.restore(result.memory);
            require(physics_step_detail::r(bank, result.abi.gp[4] + 4u) == 0x61320077u,
                    "Missing live object handle");
            ++changed;
        }
        ++compared;
        admitted += accepted;
    };
    for (const auto &row : rows)
        compare(row, Test::clean, Pages::ordinary, row.at("direct"), true);
    for (auto test : {Test::observer, Test::trace, Test::wrong_cursor, Test::wrong_services, Test::wrong_receipts,
                      Test::wrong_stack, Test::absent_credential, Test::stale_policy, Test::replaced_owner,
                      Test::wrong_executor, Test::wrong_unit, Test::anchored, Test::additional_serial,
                      Test::register_observer, Test::guard, Test::reject_return, Test::reject_initial,
                      Test::missing_header, Test::missing_body, Test::alias_owner, Test::alias_output,
                      Test::alias_lookup, Test::alias_access, Test::alias_stack, Test::readonly_output,
                      Test::live_local, Test::output_in_stack, Test::missing_owner, Test::stack_reservation})
        compare(rows[0], test, Pages::ordinary, false, false);
    compare(rows[0], Test::clean, Pages::ordinary, false, false, {.unseal=true});
    for (auto page : {Pages::writable, Pages::straddle, Pages::deny_head, Pages::deny_tail, Pages::deny_second,
                      Pages::all_ranges, Pages::busy}) {
        const bool allowed = page == Pages::writable || page == Pages::straddle || page == Pages::deny_second;
        compare(rows[0], Test::clean, page, allowed, false);
    }
    for (bool remount : {false, true}) {
        compare(rows[2], Test::clean, Pages::ordinary, true, false, {0, remount, true});
        for (auto stop : {0xbcc43u, 0xbcc63u, 0xbcc64u, 0xbcc67u})
            compare(rows[2], Test::clean, Pages::ordinary, true, false, {stop, remount, true});
        compare(rows[0], Test::clean, Pages::ordinary, true, false, {0xbccb1u, remount});
    }
    require(stats->direct == admitted && stats->calls == stats->direct + stats->declined &&
            stats->stores == 11 * admitted && stats->inputs == 3 * admitted,
            "Authored transfer statistics mismatch");
    std::cout << Json{{"physical", physical}, {"compared", compared}, {"direct", admitted},
                      {"ordered", ordered}, {"changed", changed}, {"interrupted", interrupted}} << '\n';
    return 0;
}
