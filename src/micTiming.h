#pragma once
// Timed preparation and minimum durations, measured in 10 ms analysis hops.
struct MicTiming {
 static constexpr int hz=100, ready=2*hz, pause=2*hz;
 static constexpr int noise=10*hz, speech=8*hz, reaction=5*hz;
 static constexpr int minimumSpeech=3*hz;
 static constexpr int window(int mode){return mode==3?speech:mode<=2?noise:reaction;}
 static constexpr bool collecting(int phase){return phase==1||phase==3;}
};
// Only the producer touches the current write slot. The GUI empties the FIFO
// into memory as the take grows. Never allocate or wait on the audio thread.
struct MicFifo {
 struct Hop {unsigned session;short pcm[480];};
 static constexpr unsigned capacity=512;
 Hop hops[capacity]{};
 std::atomic<unsigned> head{0},tail{0};
 bool push(unsigned id,const float* raw){
  auto h=head.load(std::memory_order_relaxed);
  if(h-tail.load(std::memory_order_acquire)>=capacity)return false;
  Hop& frame=hops[h%capacity];frame.session=id;
  for(int i=0;i<480;i++){
   float a=std::isfinite(raw[i])?raw[i]:0.f;
   frame.pcm[i]=short(std::lrintf(std::clamp(a*32768.f,-32768.f,32767.f)));
  }
  head.store(h+1,std::memory_order_release);
  return true;
 }
 template<class Consumer> void drain(unsigned tag,Consumer copy){
  unsigned first=tail.load(std::memory_order_relaxed),last=head.load(std::memory_order_acquire);
  while(first!=last){
   auto& frame=hops[first%capacity];
   if(tag&&frame.session==tag)copy(frame.pcm);
   SecureZeroMemory(frame.pcm,sizeof frame.pcm);
   tail.store(++first,std::memory_order_release);
  }
 }
};
template<int Size> inline void copyMicHop(float* dst,const float (&src)[Size],long long end){
 int pos=int((end-480)&(Size-1));
 int first=std::min(480,Size-pos);
 std::copy_n(src+pos,first,dst);std::copy_n(src,480-first,dst+first);
}
