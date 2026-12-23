// Independent TU1.5 17EB70 to 17EB7B comparisons with the linked BCB70
// type, curve, inheritance and row owners. Install the optional mutation
// only after the first genuine type return inside this marker.
struct TrailAction {
    Word stop{}, before{};
    bool remount{}, replace{}, unsealed{};
    Pages pages{};
};
thread_local TrailAction trail_action;

void after_trail_type(WorldState &s) {
    after_type = nullptr;
    auto &f = *s.services.required_owner.target<Fixture::Required>()->self;
    if (trail_action.remount) f.bank.restore(f.bank.checkpoint());
    if (trail_action.replace) {
        f.put(s.gp[4] + 24, 0x61320000u);
        f.put(s.gp[4] + 28, 0x11223344u);
    }
    if (trail_action.stop) {
        source_runtime_register_write_guard(f.bank, &f, [&f](Word at, std::size_t bytes) {
            f.events.insert(f.events.end(), {f.pc, at, Word(bytes)});
            if (f.pc == trail_action.stop) throw std::runtime_error("post-type stop");
        });
        f.guarded = true;
    }
}

int check_contrail(const Json &rows, bool enabled) {
    auto *stats = transfer::authored_metrics(transfer::Unit::contrails);
    require(stats, "Missing contrail continuation statistics");
    unsigned comparisons{}, physical{}, stores{}, stopped{}, prefixes{}, changes{}, direct{}, guarded_pages{};
    const auto compare = [&](const Json &row, Test test, bool eligible, bool original, TrailAction action = {}) {
        trail_action = action;
        const auto run = [&](Route route) {
            after_type = action.remount || action.replace || action.stop ? after_trail_type : nullptr;
            Fixture f(row, test, route, action.pages);
            if (!action.unsealed) PhysicsLiveWorldTu15::seal(f.services);
            if (action.before) {
                source_runtime_register_write_guard(f.bank, &f, [&f](Word at, std::size_t bytes) {
                    f.events.insert(f.events.end(), {f.pc, at, Word(bytes)});
                    if (f.events.size() == 3 * trail_action.before) throw std::runtime_error("stopped store");
                });
                f.guarded = true;
            }
            const auto result = f.run(1, authored_child);
            require(!after_type, "Type service not reached");
            return result;
        };
        const auto checked = run(Route::ordinary);
        const auto start = stats->direct;
        const auto result = run(Route::transfer);
        const unsigned accepted = stats->direct - start;
        if (accepted != unsigned(eligible && enabled) || checked.external != result.external + accepted ||
            !same(checked.abi, result.abi) || checked.cursor != result.cursor || checked.memory != result.memory ||
            checked.events != result.events || checked.observed != result.observed || checked.fault != result.fault ||
            checked.activity != result.activity || checked.writes != result.writes) {
            std::cerr << row.at("name") << " test=" << unsigned(test) << " pages=" << unsigned(action.pages)
                      << " grant=" << accepted << '/' << (eligible && enabled) << " fault=" << result.fault << '/'
                      << checked.fault << " pc=" << std::hex << result.cursor << '/' << checked.cursor
                      << " abi=" << same(checked.abi, result.abi) << " memory=" << (checked.memory == result.memory)
                      << " writes=" << result.writes << '/' << checked.writes << '\n';
            throw std::runtime_error("Contrail marker mismatch");
        }
        if (original) {
            const auto retained = run(Route::original);
            require(retained.fault.empty() && result.fault.empty() && same(result.abi, retained.abi) &&
                    result.memory == retained.memory, "Different translated contrail path");
            auto expected = retained.abi;
            expected.gp = row.at("final_gp");
            expected.xmm = row.at("final_xmm");
            expected.eflags = row.at("final_eflags");
            floating(expected, row.at("final_fp"));
            require(same(result.abi, expected), "Contrail register mismatch against original TU1.5");
            SourceRuntimeMemory memory;
            memory.restore(result.memory);
            for (const auto &bank : row.at("banks")) {
                const auto bytes = decode(bank.at("after"));
                require(std::ranges::equal(bytes, memory.view(bank.at("address"), bytes.size())),
                        "Contrail bytes mismatch against original TU1.5");
            }
            Fixture logged(row, Test::observer, Route::transfer);
            PhysicsLiveWorldTu15::seal(logged.services);
            const auto traced = logged.run(1, authored_child);
            std::vector<Store> ordered;
            for (const auto &event : row.at("writes"))
                ordered.push_back({event.at("instruction"), event.at("address"),
                                   decode(event.at("before")), decode(event.at("written"))});
            require(traced.fault.empty() && ordered == traced.observed && ordered.size() == result.writes,
                    "Contrail write order or preimage changed");
            stores += ordered.size();
            ++physical;
        }
        if (action.before) {
            require(result.fault == "stopped store" && result.writes + 1 == action.before, "Changed write prefix");
            ++prefixes;
        }
        if (action.stop) {
            require(result.cursor == action.stop && result.fault == "post-type stop", "Missed post-query guard");
            ++stopped;
            if (action.stop == 0xbcc64u) {
                // Only the first row matches the new name and the original
                // object's handle differs from the newly pushed argument.
                require(result.abi.gp[0] == 0x61320000u && !result.abi.gp[3], "Stale object or name");
                ++changes;
            }
        }
        ++comparisons;
        guarded_pages += action.pages != Pages::ordinary;
        direct += accepted;
    };
    for (const auto &row : rows) compare(row, Test::clean, row.at("direct"), true);
    const auto &match = rows[4];
    for (auto test : {Test::observer, Test::trace, Test::wrong_cursor, Test::wrong_services, Test::wrong_receipts,
                      Test::wrong_stack, Test::absent_credential, Test::stale_policy, Test::replaced_owner,
                      Test::wrong_executor, Test::wrong_unit, Test::anchored, Test::additional_serial,
                      Test::register_observer, Test::guard, Test::reject_initial, Test::missing_header,
                      Test::missing_body, Test::split_flags, Test::alias_stack, Test::stack_reservation,
                      Test::readonly_output, Test::alias_lookup, Test::alias_access, Test::alias_output,
                      Test::nested_scope, Test::wrong_frame, Test::truncated_root, Test::bad_interval,
                      Test::trail_stack_alias})
        compare(match, test, false, false);
    compare(match, Test::clean, false, false, {.unsealed = true});
    for (auto pages : {Pages::writable, Pages::straddle, Pages::deny_head, Pages::deny_tail, Pages::deny_second,
                       Pages::all_ranges, Pages::busy}) {
        const bool allow = pages == Pages::writable || pages == Pages::straddle || pages == Pages::deny_second;
        compare(match, Test::clean, allow, false, {.pages = pages});
    }
    for (bool remount : {false, true}) {
        compare(match, Test::clean, true, false, {.remount = remount, .replace = true});
        for (Word stop : {0xbcc43u, 0xbcc63u, 0xbcc64u, 0xbcc67u, 0xbc8f6u, 0xbcc6cu})
            compare(match, Test::clean, true, false, {.stop = stop, .remount = remount, .replace = true});
    }
    for (Word i = 1; i <= match.at("writes").size(); ++i)
        compare(match, Test::clean, false, false, {.before = i});
    require(stats->direct == direct && stats->calls == direct + stats->declined &&
            stats->stores == 11*direct && stats->inputs == 3*direct, "Contrail counters mismatch");
    std::cout << Json{{"physical", physical}, {"comparisons", comparisons}, {"ordered", stores},
                      {"prefixes", prefixes}, {"changes", changes}, {"stopped", stopped},
                      {"guarded_pages", guarded_pages}, {"calls", stats->calls}, {"direct", direct},
                      {"declined", stats->declined}, {"inputs", stats->inputs}, {"stores", stats->stores}} << '\n';
    return 0;
}

int contrail_cpu(const Json &rows) {
    constexpr unsigned iterations = 12000;
    Json times;
    for (auto pages : {Pages::ordinary, Pages::writable}) {
        for (const auto &row : rows) {
            if (row.at("mode") != 19 && row.at("mode") != 20) continue;
            if (row.at("id").get<unsigned>() > 20) break;
            Fixture f(row, Test::clean, Route::transfer, pages);
            PhysicsLiveWorldTu15::seal(f.services);
            const auto begin = std::chrono::steady_clock::now();
            const auto result = f.run(iterations, authored_child);
            const auto elapsed = std::chrono::steady_clock::now() - begin;
            const bool reference = transfer::reference_contrail();
            require(result.fault.empty() && result.external == (reference ? iterations : 0u) &&
                    result.writes == iterations * row.at("writes").size() && result.activity == iterations,
                    "Contrail timing path or activity changed");
            times.push_back(Json{{"rows", row.at("mode").get<unsigned>() - 14u}, {"physical", pages == Pages::writable},
                                 {"reference", reference}, {"iterations", iterations}, {"external", result.external},
                                 {"writes", result.writes},
                                 {"ns", std::chrono::duration<double,std::nano>(elapsed).count()/iterations}});
        }
    }
    std::cout << times << '\n';
    return 0;
}
