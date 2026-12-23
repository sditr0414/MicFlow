#pragma once
#include "common.h"
#include "engine.h"
#include "limiter.h"
#include "dynamics.h"
#include "studioTone.h"
// Reserve the limiter lookahead for arbitrary host callback sizes.
struct Stream{
 StudioTone tone;
 Engine net;
 int latency=Delay;
 std::atomic<int> misses{0};
 std::atomic<unsigned> ringFull{0},errors{0},samplesRecovered{0};
 Dynamics dyn;
 Limiter limiter;
 float input[480]{},wet[16384]{},dry[16384]{},original[16384]{},confidence[16384]{},evidence[16384]{};
 float auxOut=0,aligned=0,trim=1,peakGain=1,limitCeiling=1,decay=0,blend=1,enabled=1;
 long long pos=0,written=0,available=0;
 void setup(const Params& cfg){
  dyn.setup(cfg);peakGain=amp(cfg[3]);limitCeiling=amp(cfg[2]);
  float ms=cfg[4]<.5f?65.f+170.f*(1-limiter.gain):cfg[4];
  decay=1.f-std::exp(-1.f/(48.f*std::max(30.f,ms)));
 }
 void start(bool){
  net.reset();pos=written=available=0;misses=0;errors=0;ringFull=0;samplesRecovered=0;
  tone=StudioTone{};dyn={};limiter={};
  std::fill_n(input,H,0);std::fill_n(dry,16384,0);std::fill_n(wet,16384,0);
  std::fill_n(original,16384,0);std::fill_n(confidence,16384,0);std::fill_n(evidence,16384,0);
 }
 void stop(){}
 void ingest(float v,const Params& cfg){
  auto n=written++;
  original[n&16383]=v;
  if(!(n&31))tone.update();
  input[n%H]=dry[n&16383]=tone.before(v);
  if(written%H==0){
#ifndef ABLATION
   net.highPassHz=float(tone.smooth[0]*tone.smooth[6]);
#endif
   float out[H];
#ifndef ABLATION
   float raw[H];
   int mode=net.meter?net.meter->local.status():0;
   if(mode>=1&&mode<=8){copyMicHop(raw,original,written);net.calibrationInput=raw;}
#endif
   net.run(input,out,cfg);
#ifndef ABLATION
   net.calibrationInput=nullptr;
#endif
   auto start=written-Delay;
   if(start>=0){
    for(int j=0;j<H;j++){
     int k=(start+j)&16383;wet[k]=std::isfinite(out[j])?out[j]:dry[k];
     if(!std::isfinite(out[j]))errors++;
     confidence[k]=net.voiceProbability;evidence[k]=net.levelEvidence;
    }
    available=start+H;
   }
  }
 }
 float next(const Params& cfg){
  auto n=pos++;aligned=original[(n-latency)&16383];
  auto source=n-latency+Ahead;int k=source&16383;
  if(n==0){trim=peakGain;blend=cfg[1]>.5f?0:1;enabled=cfg[9]>.5f?1:0;}
  if(source>=available){samplesRecovered++;if(source==available)misses++;}
  float y=source<available?wet[k]:dry[k];
  enabled+=std::clamp((cfg[9]>.5f?1.f:0.f)-enabled,-.003f,.003f);
  y=dry[k]+enabled*(y-dry[k]);
  trim+=std::clamp(peakGain-trim,-.003f,.003f);
  dyn.speech=evidence[k];
  float processed=tone.after(dyn.apply(y,cfg,confidence[k])*trim);
  processed=limiter.process(processed,cfg[7]>.5f,cfg[10]>.5f,limitCeiling,decay);
  blend+=std::clamp((cfg[1]>.5f?0.f:1.f)-blend,-.01f,.01f);
  if(!std::isfinite(processed)){errors++;return aligned;}
  return blend==1.f?processed:blend==0.f?aligned:aligned+blend*(processed-aligned);
 }
};
