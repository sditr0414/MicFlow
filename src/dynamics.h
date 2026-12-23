#pragma once
// All detector histories belong to one mono stream. The HPF is sidechain only.
// Controls change at host block boundaries. Envelopes are interpolated to 48 kHz.
#ifdef MICFLOW_STUDIO
#include "conversationGain.h"
#endif
struct Dynamics {
#ifdef MICFLOW_STUDIO
 float speech=0,boostConfidence=1;
 ConversationGain conversation;
#endif
 struct Coefficients{
  float pre,drive,hp,open,shut,hold,gateOpen,gateClose,rms,attack,release,down,up,floor;
 } c{};
 static constexpr int interval=8;
 static float alpha(float ms){return 1-std::exp(-interval/(48.f*ms));}
 static float db2(float x){return 10.f*std::log10(std::max(1.e-15f,x));}
 float low=0,power=0,peak=0,gatePower=0,compPower=0,autoPower=0,openLeft=0;
 float gateDb=0,compDb=0,levelDb=0,make=0,input=1,drive=1,mix=0;
 float gain=1,step=0;int clock=0,valid=0;bool opened=false,first=true;
 void setup(const Params& p){
  c={amp(p[202]),p[7]>.5f?amp(p[203]):1.f,
     1-std::exp(-.000130899694f*p[201]),amp(2*p[178]),amp(2*(p[178]-p[198])),p[182]*48.f,
     alpha(p[181]),alpha(p[183]),p[200]>0?alpha(p[200]):1.f,
     alpha(p[188]),alpha(p[189]),alpha(p[195]),alpha(p[196]),amp(2*p[197])};
  if(first){input=c.pre;drive=c.drive;mix=p[184]>.5f?p[199]*.01f:0;make=p[184]>.5f?p[190]:0;first=false;}
 }
 float apply(float raw,const Params& p,float voice){
  input+=.008f*(c.pre-input);drive+=.008f*(c.drive-drive);
  float x=raw*input;
  low+=c.hp*(x-low);
  float sense=c.hp>0?x-low:x;
  peak=std::max(peak,sense*sense);power+=sense*sense;
  if(++clock==interval){
   clock=0;
   gatePower+=.067f*(power/interval-gatePower);
   compPower+=c.rms*((p[200]>0?power/interval:peak)-compPower);
   // Hysteresis affects the closing threshold only. Hold starts below it.
   bool link=p[204]>.5f&&p[9]>.5f;
   float relief=link?std::clamp((voice-.22f)/.51f,0.f,1.f):0;
   // Up to 12 dB earlier opening on an aligned, confident syllable.
   float gateSense=gatePower*(1+14.85f*relief*relief);
   if(gateSense>=c.open){opened=true;openLeft=c.hold;}
   else if(opened&&gateSense>=c.shut)openLeft=c.hold;
   else if(opened&&(openLeft-=interval)<=0)opened=false;
   float gateTarget=0;
   if(!opened&&p[177]>.5f){
    float below=std::max(0.f,p[178]-db2(gateSense));
    gateTarget=-std::min(p[180],(p[179]-1)*below);
   }
   gateDb+=(gateTarget-gateDb)*(gateTarget>gateDb?c.gateOpen:c.gateClose);
   float over=db2(compPower)+gateDb-p[185],knee=p[187];
   float excess=std::max(0.f,over);
   if(knee>.0001f&&std::abs(over)<knee*.5f){
    float a=over+knee*.5f;excess=.5f*a*a/knee;
   }
   float target=-excess*(1-1/p[186]);
   compDb+=(target-compDb)*(target<compDb?c.attack:c.release);
   mix+=.049f*((p[184]>.5f?p[199]*.01f:0.f)-mix);
   make+=.049f*((p[184]>.5f?p[190]:0.f)-make);
   float compression=1+mix*(amp(compDb)-1);
   float fixed=amp(gateDb)*compression;
#ifdef MICFLOW_STUDIO
   conversation.update(power/interval,fixed,speech,gateDb,p,levelDb);
#else
   // The leveler sees the signal before makeup. Do not learn from silence.
   float detector=gatePower*fixed*fixed;
   bool eligible=detector>=c.floor&&gateDb>-.8f&&(!link||voice>.26f);
   if(eligible){
    if(!valid)autoPower=detector;
    autoPower+=.00111f*(detector-autoPower);
    valid=810;
   }else if(valid)valid--;
   if(p[191]<.5f)levelDb+=.049f*(0-levelDb);
   else if(eligible){
    float want=std::clamp(p[192]-db2(autoPower),-p[194],p[193]);
    levelDb+=(want-levelDb)*(want<levelDb?c.down:c.up);
   }else if(!valid)levelDb+=.00043f*(0-levelDb);
#endif
   float applied=levelDb;
#ifdef MICFLOW_STUDIO
   // Retain the long-term estimate. Positive correction is audible only on
   // trusted near-end speech, with a short transition at speaker changes.
   float trusted=(p[5]>.5f&&p[9]>.5f&&p[idx(21)]>.5f)?smooth((speech-.25f)/.45f):1.f;
   boostConfidence+=(trusted-boostConfidence)*(trusted>boostConfidence?.003f:.008f);
   if(applied>0)applied*=boostConfidence;
#endif
   float dest=fixed*amp(make+applied);
   step=(dest-gain)/interval;peak=power=0;
  }
  gain+=step;
  return x*gain*drive;
 }
};
