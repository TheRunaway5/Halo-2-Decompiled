#pragma once
#include "halo2/cache.hpp"

namespace halo2::test {
inline std::array<std::byte,160> sound_request_bytes(std::string_view hex) {
    std::array<std::byte,160> bytes{};
    if(hex.size()!=2*bytes.size())throw FormatError("Actual source request is incomplete");
    const auto nibble=[](char ch)->unsigned {
        if(ch>='0'&&ch<='9')return unsigned(ch-'0');
        if(ch>='a'&&ch<='f')return unsigned(ch-'a'+10);
        throw FormatError("Actual source request has invalid hex bytes");
    };
    for(unsigned n=0;n<bytes.size();++n)bytes[n]=std::byte(nibble(hex[n*2u])*16u+nibble(hex[n*2u+1u]));
    return bytes;
}
}
