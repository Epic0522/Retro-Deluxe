#pragma once

namespace mkw {

struct ChaseCameraHop {
    float offset = 0.f;
    bool followPlatformJump = false;

    float step(float hopHeight, bool platformJump, bool nativeHop) {
        if (platformJump) followPlatformJump = true;
        // A raised landing can end the action before its synthetic hop arc
        // reaches zero. Keep following the kart until that remainder is gone.
        else if (nativeHop || hopHeight <= 0.f) followPlatformJump = false;

        const float smoothedHeight = followPlatformJump ? 0.f : hopHeight;
        offset += .8f * (smoothedHeight - offset);
        return offset;
    }
};

}
