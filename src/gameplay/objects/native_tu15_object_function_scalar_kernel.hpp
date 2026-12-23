#pragma once

namespace halo2::native_object_function_scalar_detail {
enum class KeyRoute { constant_one, constant_zero, lookup };

// A missing name defaults to one. A named constant must match the active
// bank's compiled namespace at that exact instruction.
template<class Match> KeyRoute key_route(bool unnamed, Match match) {
    if (unnamed || match(0xbcbd9u, 0x30005a6u, 0xbcbdfu)) return KeyRoute::constant_one;
    if (match(0xbcbe5u, 0x40005a7u, 0xbcbebu)) return KeyRoute::constant_zero;
    return KeyRoute::lookup;
}

template<class Frame> void evaluate(Frame& frame) {
    frame.open();
    if (frame.has_cache() && frame.lookup_cache()) {
        frame.finish_cache();
        return;
    }
    switch (frame.select_key()) {
    case KeyRoute::constant_one:
        frame.finish_constant_one();
        return;
    case KeyRoute::constant_zero:
        frame.finish_constant_zero();
        return;
    case KeyRoute::lookup:
        break;
    }
    if (!frame.has_datum() || frame.lookup_type()) {
        frame.finish_handled();
        return;
    }
    frame.open_rows();
    if (frame.has_rows()) {
        frame.begin_rows();
        do {
            if (frame.row_matches()) frame.lookup_row();
        } while (frame.advance_row());
        if (frame.row_handled()) {
            frame.finish_handled();
            return;
        }
        frame.reload_body();
    }
    if (frame.find_inherited_datum()) {
        frame.lookup_inherited();
        frame.finish_inherited();
        return;
    }
    frame.finish_absent();
}
} // namespace halo2::native_object_function_scalar_detail
