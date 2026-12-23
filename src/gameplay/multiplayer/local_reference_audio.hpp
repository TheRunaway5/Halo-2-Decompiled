#pragma once

#include "halo2/cache.hpp"
#include "halo2/menu_music.hpp"
#include "halo2/multiplayer_audio.hpp"
#include <openssl/evp.h>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace halo2 {

// Finite local reference captures only. Fix the host clock operands for
// 146240/1462B0 and use the real manual SDL mixer. The normal desktop CRT,
// gameplay and visual auxiliary streams are never replaced by this clock.
class LocalReferenceAudio {
    std::uint32_t start_{},crt_=1,remainder_{};
    std::uint64_t frames_{};
public:
    explicit LocalReferenceAudio(std::string_view seconds) {
        const auto end=seconds.data()+seconds.size();
        const auto parsed=std::from_chars(seconds.data(),end,start_);
        if(parsed.ec!=std::errc{} || parsed.ptr!=end)
            throw FormatError("Local reference audio needs an unsigned Unix time");
    }
    std::uint32_t fresh_seed() {
        return source_secondary_random_seed(start_+std::uint32_t(frames_/48000),
            std::uint32_t(frames_/48),source_crt_random(crt_));
    }
    unsigned interval(unsigned samples) {
        if(!samples || samples>9)throw FormatError("Local audio lost its reference sample count");
        // The device advances 48 kHz at the same fractions of the 30 Hz
        // command. Carry indivisible samples to the next display.
        remainder_+=48000u/30u;
        const auto count=remainder_/samples;
        remainder_%=samples;
        frames_+=count;
        return count;
    }
    void mix(MultiplayerAudio& audio,unsigned samples) {
        const auto pcm=audio.render(interval(samples));
        if(pcm.empty() || audio.mixed_frames()!=frames_)
            throw FormatError("Local reference audio lost its mixer frame");
        std::array<unsigned char,32> digest{};
        unsigned size{};
        if(EVP_Digest(pcm.data(),pcm.size()*sizeof(float),digest.data(),&size,EVP_sha256(),nullptr)!=1 ||
           size!=digest.size())throw FormatError("Cannot seal local audio samples");
        constexpr char hex[]="0123456789abcdef";
        char result[65]{};
        for(unsigned i=0;i<size;++i) {
            result[2*i]=hex[digest[i]>>4];
            result[2*i+1]=hex[digest[i]&15];
        }
        std::fprintf(stderr,"Local audio frames=%llu sha256=%s\n",
            static_cast<unsigned long long>(frames_),result);
    }
};
} // namespace halo2
