#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_attachment_update_systems.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct WidgetService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Widget = native_object_widgets::Widget;
    using WidgetType = native_object_widgets::WidgetType;
    struct Definition { Word group, tag; };
    static constexpr Word types = native_object_widgets::globals::widget_types;
    static constexpr Word widgets = native_object_widgets::globals::widgets;
    static constexpr Word first = offsetof(native_object_widgets::WidgetOwner, first_widget);
    static constexpr Word create = 0x18;
    static_assert(sizeof(Definition) == 8 && sizeof(Widget) == 12);

    bool find_type() {
        g[ebx] = flags.logic(0, 4);
        const Fields registry(s.memory, types, sizeof(WidgetType)*3);
        do {
            g[esi] = flags.product(signed_word(g[ebx]), sizeof(WidgetType));
            if (!flags.minus(f.field(0xd6eb7, registry, g[esi]), g[ecx], 4))
                return flags.minus(g[ebx], none, 2);
            g[ebx] = flags.increment(g[ebx], 4, false);
            flags.minus(g[ebx], 3, 2);
        } while (flags.sf != flags.of);
        return false;
    }

    void attach() {
        g[ecx] = f.read(0xd6ea0, g[ecx] + 0xa0);
        g[eax] = g[ecx] + g[eax]*Word(sizeof(Definition));
        g[ecx] = f.read(0xd6ea9, g[eax]);
        f.store(0xd6eab, g[esp] + 24, g[eax]);
        if (!find_type() || !flags.minus(f.read(0xd6ed5, g[eax] + offsetof(Definition, tag)), none, 4)) return;
        g[esi] = flags.plus(flags.product(signed_word(g[ebx]), sizeof(WidgetType)), types, 4);
        call(0xd6eeb, 0x16e6a0);
        g[ebp] = g[eax];
        if (!flags.minus(g[ebp], none, 4)) return;
        g[ecx] = f.read(0xd6ef7, g[edx] + 68);
        g[eax] = this->object_offset(g[eax]);
        g[edi] = g[ecx] + g[eax]*4;
        f.store(0xd6f05, g[edi] + offsetof(Widget, type), g[ebx], 2);
        g[esi] = f.read(0xd6f09, g[esi] + create);
        if (!flags.logic(g[esi], 4)) {
            g[eax] = f.read(0xd6f51, g[esp] + 16);
            g[ecx] = f.read(0xd6f55, g[eax] + first);
            f.store(0xd6f5b, g[edi] + offsetof(Widget, next), g[ecx]);
            f.store(0xd6f5e, g[eax] + first, g[ebp]);
            f.store(0xd6f64, g[edi] + offsetof(Widget, data), none);
            return;
        }
        {
            const Fields args(s.memory, g[esp] + 24, 16);
            g[edx] = f.field(0xd6f10, args, 12);
            g[eax] = f.field(0xd6f14, args, 0);
        }
        g[ecx] = f.read(0xd6f18, g[eax] + offsetof(Definition, tag));
        f.push(0xd6f1b, g[edx]);
        f.push(0xd6f1c, g[ecx]);
        const Word target = g[esi];
        f.push(0xd6f1d, 0xd6f1f);
        f.enter(target, [&](State &v) { this->route(v, target, 0xd6f1d); });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{0xd6f1f};
        flags.minus(g[eax], none, 4);
        f.store(0xd6f22, g[edi] + offsetof(Widget, data), g[eax]);
        if (flags.zf) {
            g[edx] = f.read(0xd6f42, widgets);
            g[eax] = g[ebp];
            call(0xd6f4a, 0x16e8a0);
        } else {
            g[eax] = f.read(0xd6f27, g[esp] + 16);
            g[edx] = f.read(0xd6f2b, g[eax] + first);
            f.store(0xd6f31, g[edi] + offsetof(Widget, next), g[edx]);
            g[edx] = f.read(0xd6f34, widgets);
            f.store(0xd6f3a, g[eax] + first, g[ebp]);
        }
    }

    Word run() {
        static_assert(Entry == 0xd6e40);
        g[esp] = flags.minus(g[esp], 16, 4);
        g[eax] = f.read(0xd6e43, g[esp] + 20);
        f.object_table(0xd6e47);
        g[eax] = this->object_offset(g[eax]);
        g[eax] = f.body(0xd6e58, g[edx], g[eax]);
        g[ecx] = f.read(0xd6e5c, g[eax]);
        g[edx] = f.read(0xd6e5e, 0x4f0414);
        g[ecx] = this->tag_offset(g[ecx]);
        g[ecx] = this->tag(0xd6e6d, g[edx], g[ecx]);
        f.store(0xd6e71, g[eax] + first, none);
        g[edx] = f.read(0xd6e7b, g[ecx] + 0x9c);
        f.store(0xd6e81, g[esp], g[eax]);
        g[eax] = flags.logic(0, 4);
        flags.minus(g[edx], g[eax], 4);
        f.store(0xd6e88, g[esp] + 12, g[ecx]);
        f.store(0xd6e8c, g[esp] + 4, g[eax]);
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = f.read(0xd6e96, widgets);
            f.push(0xd6e9c, g[ebx]); f.push(0xd6e9d, g[ebp]);
            f.push(0xd6e9e, g[esi]); f.push(0xd6e9f, g[edi]);
            do {
                attach();
                {
                    const Fields locals(s.memory, g[esp] + 20, 12);
                    g[eax] = f.field(0xd6f6b, locals, 0);
                    g[ecx] = f.field(0xd6f6f, locals, 8);
                }
                g[esi] = f.read(0xd6f73, g[ecx] + 0x9c);
                g[eax] = flags.increment(g[eax], 4, false);
                f.store(0xd6f7a, g[esp] + 20, g[eax]);
                g[eax] = signed_word(g[eax]);
                flags.minus(g[eax], g[esi], 4);
            } while (flags.sf != flags.of);
            const Fields saves(s.memory, g[esp], 16);
            g[edi] = f.pop(0xd6f89, saves); g[esi] = f.pop(0xd6f8a, saves);
            g[ebp] = f.pop(0xd6f8b, saves); g[ebx] = f.pop(0xd6f8c, saves);
        }
        return f.finish(0xd6f90, 16, 4, Fields(s.memory, g[esp] + 16, 4));
    }
};
} // namespace halo2::native_update_common::actions
