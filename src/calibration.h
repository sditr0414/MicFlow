#define MICFLOW_SAVED_VOICE 1
#pragma once
#include <cmath>
#include <algorithm>
#include <atomic>
#include <cstring>
#include "language.h"
#include "speakerProfile.h"
#include "micTiming.h"
// Two noise spectra, two speech levels and five short reaction signatures.
 // Audio is separate from the calibration file. Only the GUI may export a take.
struct Room15 {
 unsigned magic=0x3258464d, slots=0, enabled=0;
 float level[9]{}, power[2][64]{}, signature[5][12]{};
 VoicePair24 registered;
 void remove(int i){
  slots&=~(1u<<i);if(!slots)enabled=0;
  if(i<2)memset(power[i],0,sizeof power[i]);
  if(i==2){level[3]=0;registered={};}
  if(i>=3)memset(signature[i-3],0,sizeof signature[0]);
  level[i<3?i:i+1]=0;
 }
 bool valid()const{
  if(registered.marker&&(!(slots&4)||!registered.valid()))return false;
  if(magic!=0x3258464d||slots>=256||enabled>1||(!slots&&enabled))return false;
  for(float v:level)if(!std::isfinite(v)||v < -24||v>17)return false;
  for(auto& a:signature)for(float v:a)if(!std::isfinite(v)||v<0||v>1.1f)return false;
  for(auto& a:power)for(float v:a)if(!std::isfinite(v)||v<0||v>1.e7f)return false;
  return true;
 }
 static std::wstring file(){
  auto d=prefsDir();return d.empty()?d:d+L"\\Lite24.room";
 }
 bool load(){
  auto n=file();if(n.empty())return false;
  FILE* f=_wfopen(n.c_str(),L"rb");
#ifdef NO_GUI
  // An offline comparison may run before the first normal application start.
  if(!f&&GetFileAttributesW(n.c_str())==INVALID_FILE_ATTRIBUTES)
   f=_wfopen((prefsDir()+L"\\Studio18.room").c_str(),L"rb");
#endif
  if(!f)return false;
  Room15 r;
  bool ok=fread(&r,offsetof(Room15,registered),1,f)==1&&r.valid();
  if(ok&&(!r.registered.restore(f)||!(r.slots&4)))r.registered={};
  fclose(f);if(ok)*this=r;return ok;
 }
 bool save()const{
  auto n=file();if(n.empty()||!valid())return false;
  if(!slots)return DeleteFileW(n.c_str())||GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND;
  CreateDirectoryW(prefsDir().c_str(),nullptr);
  auto tmp=n+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetCurrentThreadId())+L".tmp";
  FILE* f=_wfopen(tmp.c_str(),L"wb");if(!f)return false;
  bool ok=fwrite(this,offsetof(Room15,registered),1,f)==1;
  if(ok&&registered.available())ok=registered.store(f);
  ok=(fclose(f)==0)&&ok;
  if(ok&&MoveFileExW(tmp.c_str(),n.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
  DeleteFileW(tmp.c_str());return false;
 }
};
static_assert(offsetof(Room15,registered)==800 && sizeof(Room15)%sizeof(unsigned)==0 && std::atomic<unsigned>::is_always_lock_free);
struct RoomLink {
 static constexpr size_t wordCount=sizeof(Room15)/sizeof(unsigned);
 Room15 ui,answer;
 MicFifo audio;
 std::atomic<unsigned> progress{0},advance{0};
 bool readyToFinish(int mode)const{
  auto p=progress.load();
  return mode>=1&&mode<=8&&MicTiming::collecting(p&3)&&int(p>>2)>=MicTiming::window(mode);
 }
 void finishStep(){
  auto c=command.load();
  if(readyToFinish(c&15))advance.store(c);
 }
 std::atomic<unsigned> words[wordCount]{},serial{0},command{0};
 enum { Done=9, Silent=10, NotVoice=11, Speech=12, TooLoud=13, Mismatch=14, CaptureError=15 };
 void publish(const Room15& v){
  unsigned block[wordCount];memcpy(block,&v,sizeof v);ui=v;
  serial.fetch_add(1);
  for(int i=0;i<wordCount;i++)words[i].store(block[i]);
  serial.fetch_add(1);
 }
 void receive(unsigned& old,Room15& live)const{
  unsigned s=serial.load();if(s==old||(s&1))return;
  unsigned block[wordCount];for(int i=0;i<wordCount;i++)block[i]=words[i].load();
  if(s==serial.load()){memcpy(&live,block,sizeof live);old=s;}
 }
 void start(int mode){
  advance=0;progress=0;command=((command.load()&~15u)+16u)|unsigned(mode);
 }
 int status()const{return command.load()&15;}
};
struct Learn15{
 unsigned tag=0,version=0;
 Room15 profile;
 struct FocusMemory { float keep=0,cut[64]{}; } focus;
 int phase=0,n=0,voiced=0,usable=0,high=0,levels[80]{};
 float total[64]{};
 float affinity[2]{},before=0,counts[12]{},strength=0,like=0;
 int firstResult=0;
 void clearStats(){
  voiced=usable=high=0;strength=0;
  memset(levels,0,sizeof levels);memset(total,0,sizeof total);memset(counts,0,sizeof counts);
 }
 static void describe(const float* x,float level,float* out){
  for(int j=0;j<64;j++){
   int b=j<16?j/4:j<32?4+(j-16)/8:j<48?6+(j-32)/8:8+(j-48)/4;
   out[b]+=std::exp(x[j]-level);
  }
 }
 int measure(float& l,int mode)const{
  bool voice=mode==3;
  int count=voice?voiced:usable;
  int target=std::max(1,count*3/10),bin=79;
  while(bin>0&&(target-=levels[bin])>0)--bin;
  l=(bin+.5f)/3.f-11;
  if(usable<(mode<=2?MicTiming::noise*3/100:12))return RoomLink::Silent;
  if(high>n/50)return RoomLink::TooLoud;
  if(voice&&voiced<MicTiming::minimumSpeech)return RoomLink::NotVoice;
  return RoomLink::Done;
 }
 void step(RoomLink& link,const float* x,float level,float vad,float speech,float wet,const float* raw=nullptr,const Enrollment24* enrollment=nullptr){
  unsigned previous=version;link.receive(version,profile);
  if(previous!=version){focus={};memset(affinity,0,sizeof affinity);like=0;}
  unsigned id=link.command.load();int mode=id&15;
  if(!mode||mode>8)return;
  if(id!=tag){tag=id;n=phase=firstResult=0;before=0;clearStats();}
  const bool voice=mode==3;
  if(!MicTiming::collecting(phase)){
   if(++n>=(phase==0?MicTiming::ready:MicTiming::pause)){++phase;n=0;}
   link.progress=(unsigned(n)<<2)|phase;
   return;
  }
  if(n>=MicTiming::window(mode)&&link.advance.load()==id){
   link.advance=0;
   if(voice&&phase==1){
    firstResult=measure(before,mode);clearStats();n=0;phase=2;link.progress=2;
    return;
   }
   finish(link,id,mode,voice,enrollment);
   return;
  }
  if(raw&&!link.audio.push(id,raw)){
   link.command.compare_exchange_strong(id,(tag&~15u)|RoomLink::CaptureError);
   return;
  }
  link.progress=(unsigned(++n)<<2)|phase;
  // Never incorporate a detected word into either room spectrum.
  bool word=level>-8.8f&&vad>.50f&&(speech>.38f||wet>.32f);
  voiced+=word;
  if(mode>2||!word){
   if(mode<=2)for(int j=0;j<64;j++)total[j]+=std::exp(x[j]);
   if(level>-8.8f){
    usable++;
    if(!voice||word)levels[std::clamp(int((level+11)*3),0,79)]++;
    if(level>10.6f)high++;
    if(mode>3){
     float bins[12]{};describe(x,level,bins);
     float weight=std::exp(.45f*std::clamp(level,-9.f,11.f));
     for(int k=0;k<12;k++)counts[k]+=weight*bins[k];
     strength+=weight;
    }
   }
  }
 }
 void finish(RoomLink& link,unsigned id,int mode,bool voice,const Enrollment24* enrollment){
  float l=0;int result=measure(l,mode);
  if(voice&&firstResult!=RoomLink::Done)result=firstResult;
  if(voice&&result==RoomLink::Done&&l<before+.46f)result=RoomLink::Mismatch;
  if(mode<=2&&voiced>n*.18)result=RoomLink::Speech;
  VoicePair24 registered;
  if(voice&&result==RoomLink::Done&&(!enrollment||!enrollment->finish(registered)))result=RoomLink::NotVoice;
  if(result==RoomLink::Done){
   Room15 r=profile;int slot=mode-1;r.slots|=1u<<slot;
   if(mode<=2){
    r.level[slot]=l;
    for(int j=0;j<64;j++)r.power[slot][j]=total[j]/(n-voiced);
   }else if(voice){r.registered=registered;r.level[2]=before;r.level[3]=l;}
   else{
    r.level[mode]=l;
    for(int j=0;j<12;j++)r.signature[mode-4][j]=counts[j]/std::max(.00001f,strength);
   }
   link.answer=r;
  }
  link.command.compare_exchange_strong(id,(tag&~15u)|unsigned(result));
 }
 void reset(){focus={};tag=0;like=0;memset(affinity,0,sizeof affinity);}
};
