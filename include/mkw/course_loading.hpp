#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

#include <mkw/rd_course_loading_frames.inc>

namespace mkw::course_loading {
inline constexpr unsigned PlatformCount = sizeof(Animations) / sizeof(Animations[0]);
inline constexpr unsigned EvolutionOnly = PlatformCount;
inline constexpr unsigned FadeMs = 280;
inline constexpr unsigned FadeOutScanouts = 10;
inline constexpr unsigned HoldMs = 880;
inline constexpr unsigned MaxMaskPixels = MaxWidth * Height;

struct Pose {
    unsigned frame;
    bool returning;
    std::uint8_t opacity;
};

inline std::uint8_t easeOpacity(unsigned elapsed, unsigned duration) {
    if (elapsed >= duration) return 255;
    const unsigned t = (elapsed * 256 + duration / 2) / duration;
    return std::uint8_t((t * t * (768 - 2 * t) * 255ULL + (1u << 23)) >> 24);
}

inline Pose poseAt(std::uint64_t elapsedMs, unsigned platform) {
    if (elapsedMs < FadeMs) return {0, false, easeOpacity(unsigned(elapsedMs), FadeMs)};
    if (platform >= PlatformCount) return {0, false, 255};

    const auto& clip = Animations[platform];
    const unsigned travel = (clip.count - 1) * FrameMs;
    const unsigned retreat = (clip.returnCount - 1) * FrameMs;
    const unsigned returnStart = travel + HoldMs;
    const unsigned cycle = unsigned((elapsedMs - FadeMs) % (returnStart + retreat + HoldMs));
    if (cycle < travel) return {cycle / FrameMs, false, 255};
    if (cycle < returnStart) return {clip.count - 1, false, 255};
    if (cycle < returnStart + retreat) return {(cycle - returnStart) / FrameMs, true, 255};
    return {0, false, 255};
}

inline unsigned frameWidth(unsigned platform) {
    return platform < PlatformCount ? Animations[platform].width : Width;
}

inline unsigned frameOffset(unsigned platform, unsigned frame, bool returning) {
    if (platform >= PlatformCount) return FrameOffsets[0];
    const auto& animation = Animations[platform];
    const unsigned index = animation.first + (returning ? animation.count : 0) + frame;
    return FrameOffsets[index];
}

inline void decodeFrame(unsigned offset, unsigned frameWidth, std::uint8_t* mask) {
    const auto* encoded = FrameBytes + offset;
    auto* end = mask + frameWidth * Height;
    while (mask < end) {
        const unsigned command = *encoded++;
        const unsigned count = (command & 63) + 1;
        switch (command >> 6) {
        case 0: std::memset(mask, 0, count); break;
        case 1: std::memset(mask, 255, count); break;
        case 2: std::memset(mask, *encoded++, count); break;
        case 3: std::memcpy(mask, encoded, count); encoded += count; break;
        }
        mask += count;
    }
}

inline void paintFrame(const std::uint8_t* mask, std::uint8_t opacity, std::uint8_t* bgr,
                       unsigned lcdWidth, unsigned lcdHeight, unsigned frameWidth) {
    const unsigned left = (lcdWidth - frameWidth) / 2;
    const unsigned bottom = lcdHeight - (Top + Height);
    for (unsigned x = 0; x < frameWidth; ++x) {
        auto* column = bgr + 3 * ((left + x) * lcdHeight + bottom);
        for (unsigned y = 0; y < Height; ++y) {
            const auto shade = std::uint8_t((unsigned(*mask++) * opacity + 127) / 255);
            *column++ = shade;
            *column++ = shade;
            *column++ = shade;
        }
    }
}
}
