#pragma once
#include <mkw/item_button.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace mkw {
inline constexpr bool shadowStartupProtected(int ticksUntilGo, std::string_view course) {
    constexpr int StartupTicks = 10 * 60;
    return ticksUntilGo > -StartupTicks && course != "rd_dx_120_0" &&
        course != "rd_dx_124_0" && course != "rd_dx_125_1";
}

// Smoothed presented-frame intervals, independent of the fixed 60 Hz simulation.
class AdaptiveRaceShadow {
public:
    void reset(unsigned requested) {
        requested_ = std::min(requested, 3u);
        adaptiveMode_ = mode_ = target_ = extendedOnly() ? 0u : requested_;
        impact_ = impactAirborne_ = impactReturn_ = impactTiming_ = staticFallback_ = false;
        impactSerial_=0;
        launchHeight_=peakHeight_=0.f;
        opacity_ = lightWeight_ = mode_ ? 1.f : 0.f;
        slowSections_={};sectionSamples_={};progressReady_=false;
        clearWindow();
    }
    // Native launches and flips are actions 2–8. Key the flight to the
    // accepted action serial so a bounce cannot rearm the same impact.
    void impact(unsigned serial,int action,float previousHeight,float height,float verticalSpeed,
                bool grounded,bool racing) {
        const bool launch=action>=2&&action<=8;
        const bool newImpact=serial!=impactSerial_&&launch;
        impactSerial_=serial;
        if(newImpact&&requested_&&racing){
            impact_=true;
            impactAirborne_=false;
            impactReturn_=false;
            launchHeight_=previousHeight;
            peakHeight_=std::max(previousHeight,height);
        }
        if(impact_){
            peakHeight_=std::max(peakHeight_,height);
            impactAirborne_|=!grounded;
            const bool secondHalf=!newImpact&&!grounded&&verticalSpeed<0.f&&
                height<=launchHeight_+(peakHeight_-launchHeight_)*.5f;
            if(!racing||secondHalf||(grounded&&(impactAirborne_||!launch))){
                impact_=false;
                impactReturn_=!adaptiveMode_;
            }
        }
        updateTarget();
    }
    void setStaticFallback(bool active) {
        if (staticFallback_ == active) return;
        staticFallback_ = active;
        clearWindow();
        updateTarget();
    }
    unsigned mode() const { return mode_; }
    bool extendedOnly() const { return requested_ == 3; }
    bool eventOnly() const { return extendedOnly() || (requested_ == 2 && mode_ != 2); }
    bool transitioning() const {
        return target_ ? opacity_ < 1.f || lightWeight_ < 1.f : opacity_ > 0.f;
    }
    float opacity() const {
        const float t = std::clamp(opacity_, 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }
    float primaryLightWeight() const {
        const float t=std::clamp(lightWeight_,0.f,1.f);
        return t*t*(3.f-2.f*t);
    }
    bool canLearn() const { return requested_&&!extendedOnly()&&!staticFallback_&&!impact_; }
    bool performanceDynamic() const { return adaptiveMode_!=0; }
    void preempt() {
        if(!canLearn())return;
        highSeconds_=0;
        if(adaptiveMode_){adaptiveMode_=0;updateTarget();}
    }
    void interrupt() { clearWindow(); }
    void unavailable() { reset(0); }
    void advance(double seconds) {
        if(!transitioning()){
            if(!impact_)impactTiming_=impactReturn_=false;
            return;
        }
        float remaining=float(std::clamp(seconds,0.0,.1));
        auto approach=[&](float& weight,float limit,float duration) {
            const float time=std::fabs(weight-limit)*duration;
            if(remaining+1e-6f>=time){
                weight=limit;remaining=std::max(0.f,remaining-time);
            }else{
                weight+=(weight<limit?1.f:-1.f)*remaining/duration;
                remaining=0.f;
            }
        };
        const float fadeSeconds=impactTiming_?.1f:.2f;
        const float lightSeconds=impactTiming_?.3f:.6f;
        if(target_){
            approach(opacity_,1.f,fadeSeconds);
            approach(lightWeight_,1.f,lightSeconds);
        }else{
            const float elapsed=remaining;
            approach(lightWeight_,0.f,lightSeconds);
            // During the latter half of a hit, stop the dynamic pass as
            // soon as the short crossfade ends, even before ground contact.
            if(impactReturn_)remaining=elapsed;
            approach(opacity_,0.f,fadeSeconds);
            if(opacity_==0.f){mode_=0;lightWeight_=0.f;}
        }
        if(!transitioning()){
            if(!impact_)impactTiming_=impactReturn_=false;
            clearWindow();
        }
    }
    void present(double now, bool racing, double completion=-1, float previousGpuMs=0,
                 bool startupProtected=false) {
        // Extended only keeps the native volume between impacts at any frame rate.
        if (extendedOnly()) return;
        if (!racing || staticFallback_ || transitioning() || !requested_ || !std::isfinite(now)) {
            clearWindow();
            return;
        }
        if (lastPresent_ < 0 || now <= lastPresent_) {
            clearWindow();
            lastPresent_ = now;
            return;
        }
        const double elapsed = now - lastPresent_;
        lastPresent_ = now;
        const double sixthInterval = intervals_[intervalIndex_];
        intervals_[intervalIndex_] = elapsed;
        intervalIndex_ = (intervalIndex_ + 1) % intervals_.size();
        intervalCount_ = std::min(intervalCount_ + 1, unsigned(intervals_.size()));
        if (intervalCount_ < intervals_.size()) return;
        auto sorted = intervals_;
        std::sort(sorted.begin(), sorted.end());
        const double median = sorted[sorted.size() / 2];
        // Median rejects isolated stalls. The exponential mean follows sustained
        // end-to-end presentation cost with a one-second time constant.
        const double weight = -std::expm1(-median);
        meanInterval_ = meanInterval_ > 0 ? meanInterval_ + weight * (median - meanInterval_) : median;
        const double fps = 1.0 / meanInterval_;
        // The already-published GPU duration can reveal lost headroom
        // before VBlank quantizes it into a long presented-frame interval.
        gpuPressureSeconds_ = adaptiveMode_&&previousGpuMs>=34.f&&previousGpuMs<100.f
            ? gpuPressureSeconds_+std::min(elapsed,.05) : 0;
        constexpr double ComfortInterval=1.0/27+.000001;
        const double previous=intervals_[(intervalIndex_+intervals_.size()-2)%intervals_.size()];
        // Two already-slow samples that grow further can reveal a real
        // descent before it reaches the median. Equal VBlank misses do not.
        const bool descending=previous>ComfortInterval&&elapsed>previous+.00025;
        const bool nearFloor=median>ComfortInterval||descending;
        const bool ahead=adaptiveMode_&&predictSlowdown(median,elapsed,completion,nearFloor,descending);
        if(!adaptiveMode_)progressReady_=false;
        if (adaptiveMode_) {
            highSeconds_ = 0;
            lowSeconds_ = fps < 25.0 - .000001 ? lowSeconds_ + elapsed : 0;
            // Keep the median's spike filter. An even six-frame window
            // also handles 24 FPS exactly on a 60 Hz screen (2/3 refreshes).
            const double criticalInterval = 1.0/24 + .000001;
            double recentTime = sixthInterval;
            for (double interval : intervals_) recentTime += interval;
            const bool criticalDrop = sixthInterval > 0 && median > criticalInterval &&
                recentTime > criticalInterval * (intervals_.size() + 1);
            if (criticalDrop || (!startupProtected && (lowSeconds_ >= 3.0 || ahead))) {
                adaptiveMode_=0;
                updateTarget();
            }
        } else {
            lowSeconds_ = 0;
            highSeconds_ = fps > 35.0 + .000001 ? highSeconds_ + elapsed : 0;
            if (highSeconds_ >= 3.0) {adaptiveMode_=requested_;updateTarget();}
        }
    }

private:
    void clearWindow() {
        lastPresent_ = -1;
        meanInterval_ = 0;
        intervalCount_ = intervalIndex_ = 0;
        intervals_ = {};
        highSeconds_ = lowSeconds_ = 0;
        fastInterval_=slowInterval_=predictionSeconds_=progressRate_=gpuPressureSeconds_=0;
        progressReady_=false;
    }

    bool predictSlowdown(double median,double elapsed,double completion,bool nearFloor,bool descending){
        // Constant-size history: fast/slow trends, plus64 authored lap sectors.
        // No geometry query, timing probe, allocation or persistent file write.
        const double fastWeight=std::min(1.0,median/.12);
        const double slowWeight=std::min(1.0,median/1.2);
        fastInterval_=fastInterval_>0?fastInterval_+fastWeight*(median-fastInterval_):median;
        slowInterval_=slowInterval_>0?slowInterval_+slowWeight*(median-slowInterval_):median;
        constexpr double FallbackInterval=1.0/25;
        constexpr double LookAhead=1.5;
        const double rise=std::max(0.0,(fastInterval_-slowInterval_)/1.08);
        const double forecast=fastInterval_+rise*LookAhead;
        // Act while there is room for the shadow transition. A median already
        // over budget also covers a sudden load increase without a ramp.
        const bool quickDrop=median>FallbackInterval&&median>slowInterval_+.004;
        // A change of cadence within 27–30 FPS is common. Resume live
        // prediction once the presented median approaches the 25 FPS floor.
        const bool livePressure=nearFloor&&(quickDrop||(rise>.0015&&forecast>FallbackInterval));
        bool pressure=livePressure;
        if(std::isfinite(completion)&&completion>=0){
            const unsigned sector=unsigned((completion-std::floor(completion))*slowSections_.size())%slowSections_.size();
            auto& samples=sectionSamples_[sector];
            if(median>FallbackInterval+.000001){
                if(samples<255)++samples;
            }else if(samples)--samples;
            auto& observed=slowSections_[sector];
            observed=observed>0?observed+float(std::min(1.0,median/.25))*(float(median)-observed):float(median);
            if(progressReady_){
                const double change=completion-lastCompletion_;
                // Rescue, reversal and checkpoint jumps never forecast across the lap.
                if(change>=0&&change<.05){
                    const double rate=change/std::max(elapsed,.001);
                    progressRate_+=.2*(rate-progressRate_);
                    const unsigned steps=std::min(8u,unsigned(std::max(0.0,progressRate_*LookAhead*slowSections_.size()))+1);
                    if(progressRate_>.0001)for(unsigned step=1;step<=steps;++step){
                        const unsigned next=(sector+step)%slowSections_.size();
                        pressure|=sectionSamples_[next]>=3&&slowSections_[next]>1.f/25;
                    }
                }else progressRate_=0;
            }
            lastCompletion_=completion;progressReady_=true;
        }else progressReady_=false;
        predictionSeconds_=pressure?predictionSeconds_+std::min(elapsed,.1):0;
        // GPU time confirms a live slowdown. On its own it can be high
        // during a steady frame cadence and must not kick out shadows.
        const double confirmation=livePressure&&gpuPressureSeconds_>=.10?(descending?.05:.08):.12;
        return predictionSeconds_>=confirmation;
    }

    void updateTarget() {
        if(impact_&&!adaptiveMode_)impactTiming_=true;
        const unsigned next=staticFallback_ ? 0u : (adaptiveMode_ ? adaptiveMode_ : impact_ ? 1u : 0u);
        if (target_==next)return;
        target_=next;
        // Keep the dynamic capture alive until the static crossfade completes.
        // Reversals continue from the current light and fade weights.
        if (target_ || opacity_==0.f)mode_=target_;
        clearWindow();
    }
    unsigned requested_ = 0, adaptiveMode_ = 0, mode_ = 0, target_ = 0;
    float opacity_ = 1, lightWeight_ = 1;
    bool impact_ = false, impactAirborne_ = false, impactReturn_ = false, impactTiming_ = false;
    bool staticFallback_ = false;
    unsigned impactSerial_ = 0;
    float launchHeight_ = 0.f, peakHeight_ = 0.f;
    double lastPresent_ = -1, meanInterval_ = 0, highSeconds_ = 0, lowSeconds_ = 0;
    double fastInterval_=0,slowInterval_=0,predictionSeconds_=0,gpuPressureSeconds_=0;
    double lastCompletion_=0,progressRate_=0;bool progressReady_=false;
    std::array<float,64> slowSections_{};
    std::array<unsigned char,64> sectionSamples_{};
    std::array<double, 5> intervals_{};
    unsigned intervalCount_ = 0, intervalIndex_ = 0;
};

// ZL generates an immediate press, then another every six simulation ticks.
class HeldItemRepeat {
public:
    void reset() { ticks_ = 0; }
    bool step(bool held) {
        if (!held) { reset(); return false; }
        const bool press = ticks_ == 0;
        ticks_ = (ticks_ + 1) % 6;
        return press;
    }
private:
    unsigned ticks_ = 0;
};

class ItemShoulderInput {
public:
    void reset() {
        l_.reset();
        repeat_.reset();
        zlHeld_ = zlBlocked_ = false;
    }
    // Sample once per HID poll. All catch-up simulation ticks share this sample.
    void sample(std::uint64_t nowMs,bool l,bool zl) {
        l_.sample(nowMs,l);
        zlHeld_ = zl;
        if (!zl) zlBlocked_ = false;
        else if (l_.held()) zlBlocked_ = true;
    }
    bool step() {
        const bool pulse = repeat_.step(zlHeld_ && !zlBlocked_ && !l_.held());
        return l_.held() || pulse;
    }
private:
    ItemButton l_;
    HeldItemRepeat repeat_;
    bool zlHeld_ = false, zlBlocked_ = false;
};

class AutoRaceAdvance {
public:
    void reset() { phase_ = ~0u; ticks_ = 0; }
    bool step(unsigned phase, bool waiting) {
        if (phase != phase_) { phase_ = phase; ticks_ = 0; }
        if (!waiting) return false;
        if (ticks_ < 120) ++ticks_;
        return ticks_ >= 120;
    }
private:
    unsigned phase_ = ~0u, ticks_ = 0;
};
}
