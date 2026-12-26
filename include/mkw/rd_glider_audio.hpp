#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <3ds.h>
#include <mkw/asset_pack.hpp>
#include <mkw/rd_glider_flight.hpp>

namespace mkw::rd_glider {

class Audio {
public:
    ~Audio(){if(output_)linearFree(output_);}

    bool load(){
        constexpr const char* paths[]={
            "textures/mk7_glider_open.bin",
            "textures/mk7_glider_wind.bin",
            "textures/mk7_glider_flutter.bin",
            "textures/mk7_glider_flutter_2.bin",
            "textures/mk7_glider_flutter_3.bin",
            "textures/mk7_glider_close.bin",
        };
        for(unsigned i=0;i<clips_.size();++i){
            auto& clip=clips_[i];
            std::vector<uint8_t> bytes;
            if(!pack::read(paths[i],bytes)||bytes.size()<16||std::memcmp(bytes.data(),"UGL1",4))
                return false;
            uint32_t header[3];
            std::memcpy(header,bytes.data()+4,sizeof header);
            const auto [rate,count,loop]=header;
            if(rate<8000||rate>48000||!count||count>48000||
               bytes.size()!=16u+2u*count||(i==Wind?loop>=count:loop!=NoLoop))return false;
            clip.samples.resize(count);
            std::memcpy(clip.samples.data(),bytes.data()+16,2u*count);
            clip.rate=rate;clip.loop=loop;
        }
        output_=static_cast<s16*>(linearMemAlign(BufferSamples*waves_.size()*sizeof(s16),32));
        return output_!=nullptr;
    }

    bool ready() const {return output_!=nullptr;}
    void begin(){
        open_={Open,0};
        wind_={Wind,0};
        flutter_={};
        close_={};
        closing_=false;
        waves_={};
        cursor_=0;
        flutterDelay_=0;
    }

    void close(){
        open_=wind_=flutter_={};
        close_={Close,0};
        closing_=true;
    }
    bool finished() const{
        if(!closing_||close_.clip!=Silent)return false;
        return std::none_of(waves_.begin(),waves_.end(),[](const auto& wave){
            return wave.status==NDSP_WBUF_QUEUED||wave.status==NDSP_WBUF_PLAYING;
        });
    }

    void step(int channel,float speed,const Flight* flight){
        if(channel<0||!ready())return;
        const float windGain=.31f*std::clamp(speed,.3f,1.f);
        const float amplitude=flight?flight->flutterAmplitude:.2f;
        const float gainInput=std::clamp((amplitude-.15f)/.1f,0.f,1.f);
        const float flutterGain=.50f*(.4f+.3f*gainInput);
        const float effectiveAmplitude=amplitude*(1.f+(flight?flight->flutterBias:0.f));
        const float pitchInput=std::clamp((effectiveAmplitude-.15f)/.45f,0.f,1.f);
        const float flutterPitch=1.10f-.30f*pitchInput;
        const float tempo=flight?.47f+.63f*std::clamp((flight->flutterDegrees-40.f)/50.f,0.f,1.f):1.f;

        // Mix the overlapping MK7 voices into the HUD's single reserved
        // hardware channel. Keep at most two ~21 ms buffers queued.
        for(unsigned i=0;i<waves_.size();++i){
            if(closing_&&close_.clip==Silent)break;
            auto& wave=waves_[cursor_];
            if(wave.status==NDSP_WBUF_QUEUED||wave.status==NDSP_WBUF_PLAYING)break;
            auto* pcm=output_+cursor_*BufferSamples;
            for(unsigned j=0;j<BufferSamples;++j){
                if(!closing_&&speed>=.2f){
                    if(flutterDelay_)--flutterDelay_;
                    if(!flutterDelay_&&flutter_.clip==Silent){
                        random_=1664525u*random_+1013904223u;
                        const unsigned variant=FirstFlutter+(random_>>16)%3;
                        flutter_={variant,0};
                        const auto& clip=clips_[variant];
                        flutterDelay_=unsigned(clip.samples.size()*float(OutputRate)/(tempo*clip.rate));
                    }
                }else flutter_={};
                const float v=.48f*next(open_,1.f)+windGain*next(wind_,1.f)+
                              flutterGain*next(flutter_,flutterPitch)+.48f*next(close_,1.f);
                pcm[j]=s16(std::clamp(v,-32768.f,32767.f));
            }
            DSP_FlushDataCache(pcm,BufferSamples*sizeof(s16));
            wave={};
            wave.data_pcm16=pcm;
            wave.nsamples=BufferSamples;
            ndspChnWaveBufAdd(channel,&wave);
            cursor_=(cursor_+1)%waves_.size();
        }
    }

    static void configureChannel(int channel){
        ndspChnWaveBufClear(channel);
        ndspChnReset(channel);
        ndspChnSetInterp(channel,NDSP_INTERP_POLYPHASE);
        ndspChnSetRate(channel,OutputRate);
        ndspChnSetFormat(channel,NDSP_FORMAT_MONO_PCM16);
        float mix[12]={1.f,1.f};
        ndspChnSetMix(channel,mix);
    }

private:
    static constexpr unsigned Open=0,Wind=1,FirstFlutter=2,Close=5,Silent=6,NoLoop=0xffffffffu;
    static constexpr unsigned OutputRate=32000,BufferSamples=672;
    struct Clip {std::vector<s16> samples;unsigned rate=0,loop=NoLoop;};
    struct Voice {unsigned clip=Silent;float cursor=0;};
    std::array<Clip,Silent> clips_;
    std::array<ndspWaveBuf,2> waves_{};
    Voice open_,wind_,flutter_,close_;
    bool closing_=false;
    s16* output_=nullptr;
    unsigned cursor_=0,flutterDelay_=0;
    uint32_t random_=0x7d;

    float next(Voice& voice,float pitch){
        if(voice.clip==Silent)return 0;
        const auto& clip=clips_[voice.clip];
        const unsigned i=unsigned(voice.cursor);
        const unsigned second=i+1<clip.samples.size()?i+1:clip.loop;
        const float a=clip.samples[i];
        const float b=second==NoLoop?0.f:float(clip.samples[second]);
        const float value=a+(b-a)*(voice.cursor-i);
        voice.cursor+=pitch*float(clip.rate)/OutputRate;
        if(voice.cursor>=clip.samples.size()){
            if(clip.loop==NoLoop)voice={};
            else voice.cursor+=float(clip.loop)-float(clip.samples.size());
        }
        return value;
    }
};
}
