#pragma once
// Relative speech level control, 48 kHz, called once per eight samples.
// Histories contain level statistics only. No dry samples or voiceprints.
struct ConversationGain {
 static constexpr int ticks=60; // 10 ms
 static constexpr int blocks=30; // 6 s of accepted 200 ms blocks
 struct Level {float in=0,out=0;};
 Level history[blocks]{},anchor{};
 unsigned cursor=0,count=0,pause=0,part=0,accepted=0,counter=0;
 double input=0,output=0,energy=0,processed=0;
 float goal=0,request=0;
 bool active=false,learning=false;
 static float db(double e){return float(10*std::log10(std::max(1.e-15,e)));}
 // Sort fixed-size buffers at 5 Hz. Upper-middle level ignores most tails
 // and isolated peaks. Use a separate recent statistic to stop chasing
 // a change that has already ended.
 Level typical(int n)const{
  float a[blocks],b[blocks];
  for(int j=0;j<n;j++){
   const auto& q=history[(cursor+blocks-1-j)%blocks];a[j]=q.in;b[j]=q.out;
  }
  std::sort(a,a+n);std::sort(b,b+n);
  int k=(n*3)/5;return {a[k],b[k]};
 }
 void observe(const Params& p){
  if(accepted<9)return;
  Level now{db(energy/accepted),db(processed/accepted)};
  if(count==blocks&&(now.in<anchor.in-18.f||now.in>anchor.in+15.f))return;
  history[cursor]=now;cursor=(cursor+1)%blocks;
  if(count<blocks){
   if(++count==blocks)anchor=typical(blocks);
   return;
  }
  Level all=typical(blocks),recent=typical(10);
  float raw=anchor.in-all.in,delta=anchor.out-all.out;
  float change=0;
  if(std::abs(raw)>2.f&&raw*delta>0&&delta*(anchor.out-recent.out)>0){
   float magnitude=std::min({std::abs(raw),std::abs(delta),std::abs(anchor.out-recent.out)});
   change=std::copysign(.85f*std::max(0.f,magnitude-1.35f),delta);
  }
  // Never add gain to reach an absolute target. RMS is a ceiling for
  // upward corrections, including fixed makeup, trim and limiter drive.
  float room=std::max(0.f,p[192]-all.out);
  goal=std::clamp(change,-p[194],std::min(room,p[193]));
 }
 void update(float raw,float fixed,float evidence,float gate,const Params& p,float& gain){
  if(p[191]<.5f||p[1]>.5f){
   if(active)*this={};
   gain+=std::clamp(-gain,-.003f,.003f);
   return;
  }
  active=true;
  input+=raw;output+=raw*fixed*fixed;
  if(++counter==ticks){
   counter=0;
   double e=input/ticks;
   float speechFloor=p[204]>.5f?.40f:.27f;
   learning=evidence>speechFloor&&gate>-1.5f&&db(e)>=p[197];
   if(learning){
    pause=0;accepted++;energy+=e;
    processed+=output/ticks*amp(2*((p[184]>.5f?p[190]:0)+p[3]+(p[7]>.5f?p[203]:0)));
   }else if(pause<3001&&++pause==3000){
    count=cursor=0;goal=request=0;
   }
   input=output=0;
   if(++part==20){
    observe(p);part=accepted=0;energy=processed=0;
   }
   if(learning||pause>=3000)request=std::clamp(goal,-p[194],p[193]);
  }
  // Freeze the existing correction on pauses and reactions. Fade to
  // unity after prolonged inactivity or when the user disables Auto Gain.
  float limit=std::clamp(gain,-p[194],p[193]);
  if(gain!=limit)gain+=std::clamp(limit-gain,-.003f,.003f);
  else if(learning||pause>=3000){
   float delta=request-gain;
   float rate=1.f/(.85f+.001f*(delta>0?p[196]:p[195]));
   gain+=std::clamp(delta,-rate/6000.f,rate/6000.f);
  }
 }
};
