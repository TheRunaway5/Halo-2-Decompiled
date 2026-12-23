#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
// 2F7A50 traverses a child-agent array in lockstep with the collision
// body's shape list. The child may replace the next agent or shape table.
struct UpdateChildren : Boundary<fp::WorldState> {
    void visit() {
        auto &[body, method, argument, count, stack, collection, item, agents] = gp;
        reserve(16);
        body = slot(0x2f7a53, 20);
        push(0x2f7a57, count);
        count = read(0x2f7a58, method + 16);
        push(0x2f7a5b, collection);
        collection = read(0x2f7a5c, body);
        push(0x2f7a5e, item);
        save(0x2f7a5f, 24, body);
        body = read(0x2f7a63, body + 8);
        item = flags.logic(0, 4);
        test(count);
        push(0x2f7a6a, agents);
        agents = read(0x2f7a6b, method + 12);
        save(0x2f7a6e, 24, body);
        if (positive()) do {
            method = read(0x2f7a74, collection + 12);
            argument = read(0x2f7a77, method + item * 8);
            save(0x2f7a7a, 16, argument);
            argument = slot(0x2f7a7e, 48);
            push(0x2f7a82, argument);
            argument = slot(0x2f7a83, 48);
            push(0x2f7a87, argument);
            argument = slot(0x2f7a88, 48);
            save(0x2f7a8c, 28, item);
            method = read(0x2f7a90, agents);
            body = read(0x2f7a92, method);
            push(0x2f7a94, argument);
            argument = stack + 28;
            push(0x2f7a99, argument);
            call(0x2f7a9a, read(0x2f7a9a, body + 16), 3);
            agents = plus(agents, 4);
            item = increment(item);
            equal(item, count);
        } while (less());
        agents = pop(0x2f7aa5);
        item = pop(0x2f7aa6);
        collection = pop(0x2f7aa7);
        count = pop(0x2f7aa8);
        release(16);
        finish(0x2f7aac, 16);
    }
};
} // namespace halo2::native_frame_callbacks
