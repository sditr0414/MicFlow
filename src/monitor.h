// Audio thread writes only a bounded lock-free history when an editor is open.
// Aligned input and actual output are published as one 64-bit value per sample.
struct Monitor52 {
 static constexpr unsigned cap=16384,hop=384,history=640;
 // Keep peak pairs separately from the short FFT buffer. A frozen editor
 // can resume with all four seconds of history, even if the GUI was idle.
 std::atomic<uint64_t> peaks[history]{};
 float peakIn=0,peakOut=0;
 static_assert(std::atomic<uint64_t>::is_always_lock_free);
 std::atomic<uint64_t> audio[cap]{};
 std::atomic<unsigned> users{0};
 std::atomic<uint64_t> head{0};
 void publish(uint64_t pos,float a,float b){
  float pair[]={a,b};uint64_t raw;memcpy(&raw,pair,8);
  audio[pos%cap].store(raw,std::memory_order_relaxed);
  peakIn=std::max(peakIn,std::abs(a));peakOut=std::max(peakOut,std::abs(b));
  if((pos+1)%hop==0){
   float peak[]={peakIn,peakOut};memcpy(&raw,peak,8);
   peaks[(pos/hop)%history].store(raw,std::memory_order_relaxed);
   peakIn=peakOut=0;
  }
 }
};
struct Spectrum52 {
 static constexpr int size=4096,count=276;
 kiss_fft_cfg plan=kiss_fft_alloc(size,0,nullptr,nullptr);
 kiss_fft_cpx src[size]{},dst[size]{};
 float window[size],curves[2][count]{};
 uint64_t previous=0,first=0,lastFFT=0;
 static constexpr int length=500;
 float envelope[2][length]{};
 float series[2][size]{};
 int bin[count]{};bool paused=false;
 static float freq(float f){return 36.f*std::pow(20000.f/36.f,f);}
 static float location(float hz){return std::log(hz/36.f)/std::log(20000.f/36.f);}
 Spectrum52(){
  for(int i=0;i<size;i++)window[i]=float(.5-.5*std::cos(6.283185307179586*i/size));
  for(int i=0;i<count;i++)bin[i]=std::clamp(int(std::round(freq(i/float(count-1))*size/48000)),1,size/2-1);
  for(auto& ch:envelope)std::fill_n(ch,length,-96.f);
  for(auto& ch:curves)std::fill_n(ch,count,-96.f);
 }
 ~Spectrum52(){free(plan);}
 void opened(const Monitor52& m){
  first=previous=m.head.load(std::memory_order_acquire);
  lastFFT=0;
 }
 bool update(Monitor52& m,bool waveform,bool force=false){
  if(paused)return false;
  auto end=m.head.load(std::memory_order_acquire);
  bool redraw=false;
  auto to=end/m.hop;
  if(to>previous/m.hop){
   auto begin=std::max((first+m.hop-1)/m.hop,to>length?to-length:0);
   auto from=std::max(previous/m.hop,begin);
   if(from<to){
    int n=int(to-from);
    for(auto& row:envelope)memmove(row,row+n,(length-n)*sizeof(float));
    for(auto j=from;j<to;j++){
     float pair[2];auto raw=m.peaks[j%m.history].load(std::memory_order_relaxed);
     memcpy(pair,&raw,8);
     for(int ch=0;ch<2;ch++)envelope[ch][length-int(to-j)]=std::clamp(20.f*std::log10(pair[ch]+1.e-12f),-96.f,0.f);
    }
    redraw=true;
   }
  }
  previous=end;
  // FFT runs only for a visible spectrum or a snapshot taken on freeze.
  if((waveform&&!force)||!plan||end==lastFFT)return redraw;
  for(int j=0;j<size;j++){
   float pair[2]{};
   if(end-first>=uint64_t(size-j)){
    auto raw=m.audio[(end-size+j)%m.cap].load(std::memory_order_relaxed);
    memcpy(pair,&raw,8);
   }
   for(int ch=0;ch<2;ch++)series[ch][j]=std::isfinite(pair[ch])?pair[ch]:0.f;
  }
  if(m.head.load(std::memory_order_acquire)-end>m.cap-size)return redraw;
  float decay=lastFFT?std::min(96.f,(end-lastFFT)*.0016f):96.f;
  lastFFT=end;
  for(int ch=0;ch<2;ch++){
   for(int j=0;j<size;j++)src[j]={series[ch][j]*window[j],0.f};
   kiss_fft(plan,src,dst);
   for(int i=0;i<count;i++){
    int lo=i?((bin[i-1]+bin[i]+1)/2):bin[i];
    int hi=i==count-1?bin[i]:(bin[i]+bin[i+1])/2;
    float peak=0;
    for(int k=lo;k<=hi;k++)peak=std::max(peak,dst[k].r*dst[k].r+dst[k].i*dst[k].i);
    float level=std::clamp(10.f*std::log10(peak*(16.f/(size*size))+1.e-12f),-96.f,0.f);
    curves[ch][i]=std::max(level,curves[ch][i]-decay);
   }
  }
  return true;
 }
};
