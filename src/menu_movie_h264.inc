// Included inside the movie worker's private namespace. MVD is a process-wide
// single decoder; all operations and lifetime changes run on this one worker.
class MvdMovieDecoder {
 MenuMovie::Impl* owner_=nullptr;unsigned last_=~0u;bool initialized_=false;
 unsigned char* input_=nullptr;unsigned inputCapacity_=0;std::uint16_t* output_=nullptr;
 MVDSTD_Config config_{};
 void clear(){
  if(initialized_)mvdstdExit();
  initialized_=false;owner_=nullptr;last_=~0u;
  if(input_)linearFree(input_);
  if(output_)linearFree(output_);
  input_=nullptr;output_=nullptr;inputCapacity_=0;
 }
 bool initialize(MenuMovie::Impl& s){
  clear();if(!available())return false;
  inputCapacity_=s.avc.maxAccessUnit+3;input_=static_cast<unsigned char*>(linearMemAlign(inputCapacity_,0x80));
  output_=static_cast<std::uint16_t*>(linearMemAlign(s.frameBytes,0x80));
  if(!input_||!output_){clear();return false;}
  const Result ret=mvdstdInit(MVDMODE_VIDEOPROCESSING,MVD_INPUT_H264,MVD_OUTPUT_RGB565,MVD_DEFAULT_WORKBUF_SIZE,nullptr);
  if(ret!=0){std::printf("MVD init failed %08lx\n",static_cast<unsigned long>(ret));clear();return false;}
  initialized_=true;owner_=&s;
  mvdstdGenerateDefaultConfig(&config_,s.width,s.height,s.width,s.height,nullptr,reinterpret_cast<std::uint32_t*>(output_),nullptr);
  return true;
 }
 bool render(){
  // Do not use the SDK's unbounded wait=true loop. A failed device stops only
  // this stream; the UI/main thread never blocks on decoder service calls.
  for(unsigned attempt=0;attempt<2000;++attempt){
   if(owner_&&owner_->closing.load())return false;
   const Result ret=mvdstdRenderVideoFrame(&config_,false);
   if(ret==MVD_STATUS_OK)return true;
   if(ret!=MVD_STATUS_BUSY)return false;
   svcSleepThread(1000000);
  }
  return false;
 }
public:
 static bool available(){
  // The emulator launcher sets this explicit policy outside the game asset
  // tree. Azahar also stubs IsServiceRegistered, so do not query any MVD or
  // New3DS API before honoring the requested all-video-off mode.
  if(FILE* disabled=std::fopen("sdmc:/rd-emulator-no-videos.flag","rb")){
   std::fclose(disabled);return false;
  }
  bool isNew=false,registered=false;
  // srvGetServiceHandle waits forever for an unregistered service. Azahar
  // advertises New3DS but does not provide MVD: check before mvdstdInit.
  return !R_FAILED(APT_CheckNew3DS(&isNew))&&isNew&&
         !R_FAILED(srvIsServiceRegistered(&registered,"mvd:STD"))&&registered;
 }
 ~MvdMovieDecoder(){clear();}
 void suspend(){clear();}
 void release(MenuMovie::Impl* owner){if(owner_==owner)clear();}
 bool decode(MenuMovie::Impl& s,unsigned wanted,unsigned first,unsigned end){
  if(s.closing.load()){release(&s);return false;}
  movieh264::Frame target;
  if(wanted==0&&s.firstAccessReady)target=s.firstAccess;
  else if(!movieh264::readFrame(s.file,s.avc,wanted,target,s.accessUnit)){release(&s);return false;}
  s.firstAccessReady=false;
  if(owner_!=&s&&!initialize(s))return false;
  // Every indexed IDR carries SPS/PPS and flushes references. Reuse the
  // decoder/work memory across loops and same-film seeks; only a new owner
  // needs service shutdown/reinitialization.
  if(last_!=~0u&&(wanted<last_||wanted-last_>=s.avc.keyInterval))last_=~0u;
  unsigned next=last_==~0u?target.key:last_+1;
  bool targetInBuffer=true;
  for(;next<=wanted;++next){
   if(s.closing.load()){clear();return false;}
   movieh264::Frame record=target;
   if(next!=wanted||!targetInBuffer){
    if(!movieh264::readFrame(s.file,s.avc,next,record,s.accessUnit)){clear();return false;}
    targetInBuffer=false;
   }
   if(last_==~0u&&record.key!=next){clear();return false;}
   const bool ok=movieh264::forEachNal(s.accessUnit,[&](const unsigned char* data,unsigned bytes,unsigned){
    if(s.closing.load()||bytes+3>inputCapacity_)return false;
    input_[0]=0;input_[1]=0;input_[2]=1;std::memcpy(input_+3,data,bytes);
    GSPGPU_FlushDataCache(input_,bytes+3);MVDSTD_ProcessNALUnitOut result{};
    const Result ret=mvdstdProcessVideoFrame(input_,bytes+3,0,&result);
    return MVD_CHECKNALUPROC_SUCCESS(ret);
   });
   if(!ok||!render()){clear();return false;}last_=next;
  }
  GSPGPU_InvalidateDataCache(output_,s.frameBytes);
  movieh264::tileRgb565(output_,reinterpret_cast<std::uint16_t*>(s.staging.data()),s.width,s.height,first,end);
  return true;
 }
};
