#pragma once
#include "rnnoise/include/rnnoise.h"
extern "C" float lite_process(DenoiseState*,float*,const float*,void (*)(void*,const void*,const void*,void*,float),void*);
extern "C" int lite_pitch(const DenoiseState*);
inline float smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
inline float follow(float a,float b,float ms){return a+(b-a)*(1-std::exp(-10.f/std::max(1.f,ms)));}
#include "voiceKey.h"
struct Distilled {
 struct Weights {
  float a[80][99],ab[80],gi[240][80],gh[240][80],bi[240],bh[240],b[96][160],bb[96],c[80][96],cb[80];
 } w;
 static_assert(sizeof(Weights)==70096*4);
 struct State {float timbre[28]{},hist[13][33]{},hidden[80]{},out[80]{};unsigned tick=0;} s;
 static float sigmoid(float x){return 1.f/(1+expf(-std::clamp(x,-25.f,25.f)));}
 void infer(const float* p,const float* next){
  constexpr int edge[]={0,2,3,4,5,6,7,8,10,12,14,16,19,22,25,28,32,37,42,48,55,63,72,82,94,108,124,142,163,190,225,285,360,481};
  float x[99],h[160],i[240],r[240],b[96],sum=1e-12f;
  for(int j=0;j<=480;j++)sum+=p[j];
  float lev=logf(sum);
  for(int j=0;j<33;j++){
   float a=0,c=0;for(int k=edge[j];k<edge[j+1];k++){a+=p[k];c+=next[k];}
   s.hist[s.tick%13][j]=a;
   float m=0;for(auto& z:s.hist)m+=z[j];m/=std::min(13u,s.tick+1);
   float l=logf(a+1.e-12f);
   x[j]=.22f*std::clamp(l-lev,-20.f,0.f)+1.5f;
   x[33+j]=std::clamp(.22f*(logf(c+1e-12f)-l),-2.f,2.f);
   x[66+j]=std::clamp(.22f*(l-logf(m+1e-12f)),-2.f,2.f);
  }
  float totalLow=1.e-12f;
  for(int j=0;j<142;j++)totalLow+=p[j];
  float delta=(lev-logf(totalLow))*.22f;
  for(int j=0;j<28;j++)s.timbre[j]=std::max(-2.24f,x[j]+delta);
  ++s.tick;
  for(int j=0;j<80;j++)h[j]=std::max(0.f,StudioDot::dot(w.a[j],x,w.ab[j]));
  for(int j=0;j<240;j++){i[j]=StudioDot::dot(w.gi[j],h,w.bi[j]);r[j]=StudioDot::dot(w.gh[j],s.hidden,w.bh[j]);}
  for(int j=0;j<80;j++){
   float z=sigmoid(i[80+j]+r[80+j]),u=tanhf(i[160+j]+r[160+j]*sigmoid(i[j]+r[j]));
   h[80+j]=s.hidden[j]=u+z*(s.hidden[j]-u);
  }
  for(int j=0;j<96;j++)b[j]=std::max(0.f,StudioDot::dot(w.b[j],h,w.bb[j]));
  for(int j=0;j<80;j++)s.out[j]=sigmoid(StudioDot::dot(w.c[j],b,w.cb[j]));
 }
};
#include "near20.h"
#include "presence23.h"
#include "tracking24.h"
struct Engine {
 Verifier24 verifier;Motion24 motion;float highPassHz=0;
 struct Bin{float r,i;};
 struct Memory{
  float anchor[12]{},shape[12]{},level=0,pitch=0,turn=0,away=0,last=0,cut[64]{},env[Classes]{},hold[Classes]{};
  float voiced=0,foreground=0,reaction=0,brightness=0,brightRef=0,challenge=0;
  int accepted=0,silent=0,stale=0,age=0;bool focus=false;
 } m;
 DenoiseState* rn=nullptr;
#ifdef LITE_DIAG
 float* record=nullptr;int cap=0,nrec=0;
#endif
 const float* calibrationInput=nullptr;Meter* meter=nullptr;
 Presence23 presence;Distilled net;VoiceKey key;Near20 locator,rescue,rivalNet;
 Learn15 learn;
 VoiceKey::State enrollmentKey{};
 Enrollment24 enrollment{};
 unsigned enrolledVersion=0;
 bool resetPulse=false;
 void restoreSpeaker(const VoicePair24& saved){
  // Initialise every reference before the first live speaker can be learned.
  m.accepted=100;m.level=saved.normal.level;
  m.pitch=saved.normal.pitch;m.brightRef=saved.normal.brightness;
  std::copy_n(saved.normal.shape,12,m.anchor);
  std::copy_n(saved.normal.key,32,key.s.ref);key.s.used=100;
  verifier.registered=true;verifier.trusted=100;
  std::copy_n(saved.normal.key,32,verifier.anchor);
  std::copy_n(saved.soft.key,32,verifier.slow);
  auto& ns=locator.s;ns.count=240;
  ns.level=.75f*saved.normal.level+.25f*saved.soft.level;
  for(int j=0;j<40;j++)ns.ref[j]=.75f*saved.normal.spectrum[j]+.25f*saved.soft.spectrum[j];
 }
 void collectSpeaker(const RoomLink& link,const float* power,const float* bins,
                     float level,float vad,float speech,float wet,float hazard,float pitch,float bright){
  auto id=link.command.load();
  if((id&15)!=3||id!=learn.tag||!MicTiming::collecting(learn.phase)){
   if(enrollmentKey.num||enrollmentKey.quiet)enrollmentKey={};
   if((id&15)!=3||id!=learn.tag)enrollment={};
   return;
  }
  if(link.advance.load()==id&&learn.n>=MicTiming::speech)return;
  const bool usable=level> -8.8f&&level<10.6f&&vad>.50f&&(speech>.38f||wet>.32f)&&hazard<.45f;
  key.encode(enrollmentKey,net.s.timbre,usable?vad:0.f,0,true);
  if(!usable)return;
  float spectrum[40];
  for(int j=0;j<40;j++){
   float e=1.e-12f;
   for(int k=Near20::edge[j];k<Near20::edge[j+1];k++)e+=power[k];
   spectrum[j]=logf(e);
  }
  auto& stats=learn.phase==1?enrollment.soft:enrollment.normal;
  stats.add(enrollmentKey.fresh&&enrollmentKey.num>=20?enrollmentKey.vector:nullptr,
            bins,spectrum,level,pitch,bright);
 }
 Params cfg{};
 float voiceProbability=0,levelEvidence=0;
 ~Engine(){if(rn)rnnoise_destroy(rn);}
 void init(){
#ifndef MICFLOW_VST3
  wchar_t f[2048]{};GetModuleFileNameW(self,f,2048);
  std::wstring name=f;name.resize(name.find_last_of(L"\\/")+1);
  FILE* file=_wfopen((name+L"student.bin").c_str(),L"rb");if(!file)throw 1;
  bool ok=fread(&net.w,sizeof net.w,1,file)==1&&fread(&key.w,sizeof key.w,1,file)==1&&fread(&locator.w,sizeof locator.w,1,file)==1&&fread(&rescue.w,sizeof rescue.w,1,file)==1&&fread(&rivalNet.w,sizeof rivalNet.w,1,file)==1&&fread(&presence.w,sizeof presence.w,1,file)==1&&fgetc(file)==EOF;fclose(file);
#else
  auto resource=FindResourceW(self,MAKEINTRESOURCEW(102),RT_RCDATA);
  if(!resource)throw 1;
  size_t left=SizeofResource(self,resource);
  auto data=static_cast<const unsigned char*>(LockResource(LoadResource(self,resource)));
  if(!data)throw 1;
  auto load=[&](auto& weights){
   if(left<sizeof weights)return false;
   std::memcpy(&weights,data,sizeof weights);
   data+=sizeof weights;left-=sizeof weights;return true;
  };
  bool ok=load(net.w)&&load(key.w)&&load(locator.w)&&load(rescue.w)&&load(rivalNet.w)&&load(presence.w)&&!left;
#endif
  if(!ok||!(rn=rnnoise_create(nullptr)))throw 1;
 }
 void reset(){rnnoise_init(rn,nullptr);net.s={};key.s={};verifier={};motion={};locator.s={};rescue.s={};rivalNet.s={};presence.s={};learn={};m={};enrollmentKey={};enrollment={};enrolledVersion=0;resetPulse=false;voiceProbability=levelEvidence=0;}
 static int edge(int k){return k<=32?k:k<=48?32+4*(k-32):k<=56?96+16*(k-48):k==64?481:224+32*(k-56);}
 static void combine(void* ctx,const void* orig,const void* future,void* filtered,float vad){
  static_cast<Engine*>(ctx)->mask(orig,future,filtered,vad);
 }
 void run(const float* input,float* out,const Params& v){
  cfg=v;
  float x[480];
  for(int j=0;j<H;j++)x[j]=input[j]*32768.f;
  lite_process(rn,out,x,combine,this);
  for(int j=0;j<H;j++)out[j]*=1.f/32768;
 }
 void mask(const void* orig,const void* future,void* filtered,float vad){
  Bin raw[481],next[481],wet[481];
  memcpy(raw,orig,sizeof raw);memcpy(next,future,sizeof next);memcpy(wet,filtered,sizeof wet);
  float power[481],ahead[481],x[64],e[64],total=1.e-12f,after=0;
  constexpr float scale=(960.f/32768)*(960.f/32768);
  auto mag=[](Bin z){return (z.r*z.r+z.i*z.i)*scale;};
  for(int k=0;k<=480;k++){power[k]=mag(raw[k]);ahead[k]=mag(next[k]);after+=mag(wet[k]);}
  for(int j=0;j<64;j++){
   float u=1.e-12f;for(int k=edge(j);k<edge(j+1);k++)u+=power[k];
   e[j]=u;x[j]=logf(u);total+=u;
  }
  net.infer(power,ahead);
  const float* p=net.s.out;
  float level=logf(total),bins[12]{};
  Learn15::describe(x,level,bins);
  const auto& v=cfg;
  bool enabled=v[9]>.5f&&v[1]<.5f;
  bool focus=enabled&&v[5]>.5f&&v[idx(21)]>.5f;
  float rnShare=std::min(1.f,sqrtf(after/total));
  float human=std::min(1.f,p[66]+p[67]);
  float speech=std::max(vad,human*.72f);
  float reaction=std::min(1.f,p[76]+p[77]);
  float hazard=std::min(1.f,p[69]+p[70]+p[71]+p[74]);
  const int period=lite_pitch(rn);
  float pitch=period>0?logf(float(period)):0;
  float high=1.e-12f,mid=1.e-12f;
  for(int j=172;j<310;j++)high+=power[j];
  for(int j=36;j<118;j++)mid+=power[j];
  float bright=std::clamp(logf(high/mid),-13.f,0.f);
  if(meter){
   auto& link=meter->local;
   if(link.status()==3||enrollment.soft.count||enrollment.normal.count||enrollmentKey.num)
    collectSpeaker(link,power,bins,level,vad,human,rnShare,hazard,pitch,bright);
   learn.step(link,x,level,vad,human,rnShare,calibrationInput,&enrollment);
  }
  const Room15& room=learn.profile;
  // Acoustic calibration and explicit speaker lock are independent switches.
  const bool registered=focus&&v[11]>.5f&&room.registered.available();
  const bool clearSignal=v[12]>.5f;
  if(m.focus!=focus||resetPulse!=clearSignal||registered!=verifier.registered||
     (registered&&enrolledVersion!=learn.version)){
   m={};key.s={};verifier={};motion={};locator.s={};rescue.s={};rivalNet.s={};presence.s={};
   m.focus=focus;resetPulse=clearSignal;enrolledVersion=learn.version;
   if(registered)restoreSpeaker(room.registered);
  }
  bool fit=enabled&&room.enabled&&room.slots;
  float local[64]{},roomMatch=0,soft=0,reply=0;
  if(fit){
   for(int slot=0;slot<2;slot++)if(room.slots&(1u<<slot)){
    float dot=0,en=1.e-12f;
    for(int j=0;j<64;j++){float u=room.power[slot][j];en+=u;dot+=sqrtf(u*e[j]);}
    float hit=smooth((dot/sqrtf(total*en)-.44f)/.43f)*smooth((room.level[slot]+3.5f-level)/2.8f);
    float& sm=learn.affinity[slot];sm=follow(sm,hit,hit>sm?24.f:90.f);roomMatch=std::max(roomMatch,sm);
    for(int j=0;j<64;j++){float u=room.power[slot][j];local[j]=std::max(local[j],sm*u/(u+.32f*e[j]+1.e-12f));}
   }
   if(room.slots&4)soft=smooth((level-room.level[2]+4.f)/2.5f)*(1-smooth((level-room.level[2])/(room.level[3]-room.level[2]+.15f)));
   for(int a=0;a<5;a++)if(room.slots&(8u<<a)){
    float sim=0;for(int j=0;j<12;j++)sim+=sqrtf(bins[j]*room.signature[a][j]);
    reply=std::max(reply,smooth((sim-.70f)/.24f)*(1-smooth((fabsf(level-room.level[4+a])-.8f)/3.f)));
   }
   reply*=smooth((reaction+.25f*vad-.08f)/.46f)*(1-hazard)*(1-roomMatch);
  }
  // The observation window always follows the current turn.
  if(vad>.33f&&level>-8.f){
   if(m.silent>14){m.age=0;m.turn=level;}
   ++m.age;m.silent=0;
   m.turn=follow(m.turn,level,level>m.turn?60.f:470.f);
   for(int j=0;j<12;j++)m.shape[j]+=(bins[j]-m.shape[j])/std::min(m.age,28);
  }else ++m.silent;
  float color=0;
  for(int j=0;j<12;j++)color+=sqrtf(m.shape[j]*m.anchor[j]);
  if(registered){
   float quietColor=0;
   for(int j=0;j<12;j++)quietColor+=sqrtf(m.shape[j]*room.registered.soft.shape[j]);
   color=std::max(color,quietColor);
  }
  float match=smooth((color-.69f)/.26f);
  float pitchGap=(pitch&&m.pitch)?smooth((fabsf(pitch-m.pitch)-.15f)/.38f):0.f;
  float distance=smooth((m.level-m.turn-.54f)/2.3f);
  // Far speech and playback commonly lose high-band energy. Compare with
  // a moving microphone reference rather than a hard spectral cutoff.
  if(vad>.35f)m.brightness=follow(m.brightness,bright,m.age<3?9.f:85.f);
  float farBand=smooth((m.brightRef-m.brightness-1.25f)/3.5f);
  float ready=smooth((m.accepted-24.f)/60.f);
  float competitor=smooth((p[67]-.13f)/.56f);
  float unfamiliar=std::max(1-match,.64f*pitchGap);
  if(focus)key.feed(net.s.timbre,vad,p[66]*(1-hazard),(v[11]>.5f&&key.s.used>=15)||verifier.veto()||(verifier.ready()&&(verifier.idle>850)),registered?&room.registered:nullptr);
  float mismatch=key.s.confidence*smooth((.515f-key.s.similar)/.36f);
  float familiar=key.s.confidence*smooth((key.s.similar-.36f)/.33f);
  float other=std::max(competitor*.72f*(.28f+.72f*distance),distance*(.24f+.76f*unfamiliar));
  other*=1-.86f*familiar;
  other*=ready*smooth((m.age-3.f)/18.f)*(1-.80f*soft*match)*(1-.9f*reply);
  other=std::max(other,mismatch*(.57f+.43f*std::max(distance,competitor))*(1-.84f*reply));
  float clearRival=smooth((human-.60f)/.34f)*smooth((vad-.35f)/.5f);
  float doubt=std::max(mismatch*(.10f+.90f*distance),farBand*(.22f+.78f*distance));
  doubt*=smooth((m.age-6.f)/23.f);
  float confirmed=clearRival*ready*std::max(doubt,.67f*competitor*distance)*(1-.63f*reply);
  confirmed*=(1-.62f*soft*familiar);
  m.challenge=follow(m.challenge,confirmed,confirmed>m.challenge?36.f:110.f);
  if(m.silent>13){other=0;m.challenge=0;}
  m.away=follow(m.away,focus?other:0,other>m.away?31.f:45.f);
  bool locked=v[11]>.5f&&m.accepted>=75;
  if(focus&&!verifier.veto()&&vad>.74f&&level>-6.8f&&hazard<.35f&&(!ready||(other<.28f&&p[66]>.42f&&m.challenge<.22f))&&!locked){
   float rate=1.f/std::min(150,m.accepted+1);
   for(int j=0;j<12;j++)m.anchor[j]+=(bins[j]-m.anchor[j])*rate;
   m.level+=(level-m.level)*(level>m.level?std::max(rate,.021f):rate*.54f);
   m.brightRef+=(bright-m.brightRef)*(m.accepted==0?1.f:rate);
   if(pitch)m.pitch=m.pitch?m.pitch+(pitch-m.pitch)*rate:pitch;
   m.accepted=std::min(m.accepted+1,99999);m.stale=0;
  }else if(focus&&!locked&&!verifier.ready()&&++m.stale>3400){m.accepted=0;m.pitch=0;m.stale=0;}
  if(meter)meter->speaker=focus?(registered?5:locked?3:ready<1?1:m.away>.26f?4:2):0;
  float own=focus?1-m.away:1;
  m.voiced=follow(m.voiced,vad,vad>m.voiced?10.f:115.f);
  m.foreground=follow(m.foreground,human,human>m.foreground?24.f:102.f);
  m.reaction=follow(m.reaction,std::max(reply,reaction),36.f);
  float keep=std::max({smooth((m.voiced-.085f)/.64f),.8f*smooth((m.foreground-.20f)/.60f),m.reaction*(1-hazard)});
  voiceProbability=own*std::max(keep,speech);
  levelEvidence=own*vad*(1-hazard)*(1-reaction)*(1-.34f*soft);
  // Use the registered room only in bands where noise matches, and
  // suppress a competitor less if a quiet familiar voice was confirmed.
  float localVoice=fit?soft*familiar*keep*(1-hazard):0;
  float localReact=fit?reply*(1-m.away)*(1-hazard):0;
  if(fit){
   voiceProbability=std::max(voiceProbability,std::max(localVoice,localReact));
   levelEvidence*=1-.40f*localVoice;
  }
  float noVoice=1-keep;
  float cls[23]={p[76],p[77],0,0,0,0,0,0,0,0,p[70],p[69],0,0,p[71],p[75],0,p[73],0,0,p[74],m.away,p[72]};
  cls[2]=reply*.5f;cls[3]=speech*smooth((level-5)/2.f);
  cls[4]=p[77]*.55f;cls[5]=reaction*.25f;cls[6]=reaction*.25f;cls[7]=reaction*.25f;
  cls[8]=p[72]*.25f;cls[9]=p[70]*.22f;cls[12]=p[69]*.30f;cls[13]=p[71]*.5f;
  cls[16]=p[72]*.4f;cls[18]=p[73]*.23f;cls[19]=p[73]*.40f;
  float manual=0,shared=0,amount=0,weights=0;
  for(int k=0;k<Classes;k++){
   int i=idx(k);
   bool use=enabled&&v[i]>.5f&&(k!=21||focus);
   float q=std::clamp(cls[k]*(1+.38f*v[i+6]),0.f,1.f);
   float db=-v[i+1]+(v[i+1]-v[i+2])*keep;
   float base=-ctrl[i+1].initial+(ctrl[i+1].initial-ctrl[i+2].initial)*keep;
   float goal=use?db*smooth(q):0.f;
   if(goal>=m.env[k])m.hold[k]=v[i+4];else m.hold[k]=std::max(0.f,m.hold[k]-10);
   if(goal>=m.env[k]||m.hold[k]<=0)m.env[k]=follow(m.env[k],goal,goal>=m.env[k]?v[i+3]:v[i+5]);
   if(k<10||k==22)manual=std::max(manual,m.env[k]);
   if(k>=10&&k<=20){
    float w=q*q;weights+=w;float f=use?std::min(1.f,db/std::max(.1f,base)):0;
    shared+=f;amount+=w*f;
    if(use&&db>base)manual=std::max(manual,(db-base)*q);
   }
   if(meter){meter->confidence[k]=q;meter->cut[k]=1-amp(-m.env[k]);}
  }
  float depth=std::clamp((amount+.15f*shared/11.f)/(weights+.15f),0.f,1.f);
  float rival=focus?std::min(1.f,(-v[idx(21)+1])/18.f):0;
  float cutoff=std::max(0.f,-v[idx(21)+1]);
  float reject=focus?std::max(m.away*cutoff*(.71f+.44f*mismatch),m.env[21]*.32f):0;
  if(focus){
   float doubt=smooth((m.challenge-.13f+.07f*v[idx(21)+6])/.65f);
   reject=std::max(reject*(1-.78f*familiar)*.67f,cutoff*doubt*(.80f+.20f*distance));
   reject*=1-.54f*soft*familiar;
   levelEvidence*=1-doubt;voiceProbability*=1-.8f*doubt;
  }
  reject*=1-.65f*localVoice;
  float tail=std::clamp((v[8]-180.f)/400.f,-.35f,.5f);
  float body=smooth((m.voiced-.09f)/.48f);
  float nonvoice=(1-body)*(1-.50f*reply);
  float silence=std::max(noVoice*noVoice,.90f*nonvoice)*(1-.65f*reply)*(1-.40f*soft*speech);
  float weak=smooth((.34f-m.voiced)/.31f)*(1-.94f*reply);
  float quiet=amp(-std::max(0.f,34.f-12.f*tail)*std::max(silence,weak*(1-.65f*soft*human)));
  float clean=smooth((m.foreground-.54f)/.39f)*smooth((m.voiced-.22f)/.58f);
  float preserve=std::max(clean,reply*.9f)*(1-hazard);
  float dryShare=std::clamp(.085f+.38f*preserve+.12f*soft*body+.02f*v[6],.025f,.66f);

  auto& ns=locator.s;
  // Clear short-term RNN memory across pauses, keep the caller's rolling profile.
  if(level<-13.f)std::fill_n(ns.hidden,128,0.f);
  if(level<-13.f)std::fill_n(rescue.s.hidden,128,0.f);
  if(level<-13.f)std::fill_n(rivalNet.s.hidden,128,0.f);
  locator.process(power,ahead,level,&rescue,focus?&rivalNet:nullptr);
  const float* rivalPower=rivalNet.s.mask;
  const float* detail=rescue.s.mask;
  const float* q=ns.mask;
  if(focus)verifier.observe(key.s,locked&&verifier.ready(),p[66],hazard,q[80],q[81],level);
  if(!verifier.veto()&&vad>.72f&&level>-7.f&&!locked&&hazard<.4f&&(ns.count<240||((!focus||q[81]<.55f)&&q[82]<.2f&&level>ns.level-3.5f)))
   locator.adapt(level);
  // A new device, codec or input gain can invalidate the spectral reference.
  // Re-acquire it through the independent, lower-band voice key if the
  // earlier reference systematically rejects a familiar local speaker.
  float stableVoice=smooth((match-.8f)/.18f)*smooth((key.s.similar-.49f)/.16f)*key.s.confidence;
  // Ignore broad changes in level and range. Re-enrol only for a large
  // bandwidth discontinuity relative to the adjacent passband.
  float passband=0;
  for(int j=34;j<38;j++)passband+=(ns.observed[j]-ns.ref[j])*.25f;
  float bandwidthChange=smooth((ns.ref[39]-ns.observed[39]+passband-5.f)/4.f);
  float conflict=bandwidthChange*stableVoice*smooth((q[81]-.60f)/.34f)*smooth((human-.70f)/.25f)*vad;
  if(focus&&!locked&&ns.count>140){
   ns.conflict=follow(ns.conflict,conflict,conflict>ns.conflict?230.f:1500.f);
   if(ns.conflict>.56f&&ns.retry==0)ns.retry=160;
   if(ns.retry&&stableVoice>.45f&&vad>.56f&&hazard<.3f){
    float rate=1.f/std::max(4u,161u-ns.retry);
    for(int j=0;j<40;j++)ns.ref[j]+=rate*(ns.observed[j]-ns.ref[j]);
    ns.level+=rate*(level-ns.level);
    if(!--ns.retry)ns.conflict=0;
   }
  }
  float recheck=smooth((ns.conflict-.04f)/.27f)*smooth((match-.71f)/.27f)*std::max(.2f,smooth((key.s.similar-.40f)/.20f));
  float track=smooth((float(ns.count)-35.f)/100.f);
  float remote=focus?track*smooth((q[81]-.025f)/.49f):0;
  ns.interference=follow(ns.interference,remote,remote>ns.interference?16.f:90.f);
  float foreign=focus?std::max(remote*.9f,ns.interference):0;
  float fixedGain=std::max(0.f,v[3]+v[202]+(v[7]>.5f?v[203]:0)+(v[184]>.5f?v[190]:0));
  // Compare the short-term treble roll-off to the active microphone.
  float loss=0;
  for(int j=35;j<39;j++)loss+=std::clamp(.32f*(level-ns.level)-(ns.observed[j]-ns.ref[j]),-5.f,9.f)*.25f;
  float distant=smooth((loss-.45f)/2.7f);
  ns.air=follow(ns.air,distant,distant>ns.air?32.f:24.f);
  float absent=smooth((ns.air-.06f)/.59f);
  float confirmedRemote=foreign*smooth((q[81]-.57f)/.40f);
  float lone=focus?foreign*smooth((.65f-q[80])/.55f)*smooth((q[81]-.4f)/.43f)*rival:0;
  float isolate=lone*(.14f+.86f*absent)*(.38f+.62f*confirmedRemote);
  float clearOther=smooth((q[81]-.26f)/.52f)*smooth((vad-.36f)/.52f)*track;
  ns.collision=follow(ns.collision,clearOther,clearOther>ns.collision?56.f:58.f);
  float uncertain=1-smooth((q[81]-.38f)/.46f);
  float protectedVoice=std::max(uncertain,1-absent);
  ns.boostGuard=follow(ns.boostGuard,isolate,isolate>ns.boostGuard?11.f:37.f);
  reject=std::max(reject*(1-.75f*protectedVoice),(cutoff+fixedGain)*ns.boostGuard);
  levelEvidence*=1-foreign;voiceProbability*=1-isolate;
  float bass=(power[0]+power[1])/total;
  float overlap=std::clamp(-v[idx(21)+2]/9.f,0.f,1.f);
  float thud=smooth((bass-.045f)/.13f)*smooth((q[82]+.33f*hazard-.065f)/.20f);
  float impulse=std::max({thud,smooth((q[82]-.13f)/.42f),smooth((hazard-.20f)/.48f)*(1-rnShare)});
  float impactStrength=std::clamp(-(v[idx(10)+1]*(1-keep)/16.f+v[idx(10)+2]*keep/6.f),0.f,1.f);
  float strike=enabled&&v[idx(10)]>.5f?impulse*impactStrength:0;
  ns.thump=std::max(strike,ns.thump*.87f);
  float hit=ns.thump*(.28f+.72f*std::max(smooth((bass-.008f)/.044f),smooth((q[82]+.34f*hazard-.10f)/.26f)));
  float percussive=smooth((hazard+.5f*q[82]-.145f)/.32f)*(1-smooth((rnShare-.12f)/.46f));
  float edgeCut=enabled&&v[idx(10)]>.5f?percussive*impactStrength:0.f;
  float fidelity=smooth((rnShare-.62f)/.33f)*smooth((q[80]-.50f)/.4f)*(1-hazard)*(1-foreign);
  dryShare+=.28f*fidelity;
  float protectMain=smooth((q[80]-.38f)/.52f)*(1-smooth((q[81]-.38f)/.45f));
  reject*=1-.75f*protectMain;
  // Avoid heavy full-band loss when a competing voice is mixed with audible local speech.
  float certain=std::max(confirmedRemote,smooth((ns.interference-.55f)/.4f)*absent);
  float limit=1.6f+(cutoff+.12f*fixedGain)*certain;
  reject=std::min(limit,reject);
  // Sustained, confident playback should not receive downstream makeup.
  float boostRisk=focus?rival*fixedGain*smooth((ns.collision-.22f)/.6f)*(.35f+.65f*absent):0;
  // Apply makeup only in proportion to primary-voice evidence, including first syllables.
  boostRisk=std::max(boostRisk,focus?rival*fixedGain*.54f*smooth((ns.interference-.43f)/.45f):0.f);
  boostRisk=std::max(boostRisk,focus?rival*fixedGain*.44f*foreign*smooth((q[81]-.14f)/.44f):0.f);
  ns.risk=follow(ns.risk,boostRisk,boostRisk>ns.risk?22.f:76.f);
  reject=std::max(reject,ns.risk);
  float voicedRival=foreign*smooth((human+.3f*vad-.28f)/.66f);
  float blended=voicedRival*(.24f+.76f*std::max(smooth((q[81]-.03f)/.60f),ns.interference));
  reject*=1-recheck;
  blended*=1-recheck;
  voiceProbability=std::max(voiceProbability,recheck*vad);
  // Require evidence of remote speech before removing an entire band.
  float nearEvidence=detail[80];
  float farEvidence=detail[81];
  ns.primary=follow(ns.primary,nearEvidence,nearEvidence>ns.primary?12.f:80.f);
  ns.background=follow(ns.background,farEvidence,farEvidence>ns.background?20.f:48.f);
  float foreground=smooth((std::max(ns.primary,nearEvidence)-.13f)/.59f);
  float sustained=smooth((std::max(ns.background,farEvidence)-.15f)/.64f);
  float pureRival=smooth((q[81]-.54f)/.43f)*smooth((.47f-q[80])/.42f);
  float conflictGuard=foreground*(1-.88f*pureRival);
  float speakerDepth=focus?track*overlap*(1-recheck):0;
  // In a sustained background-only turn retain the existing gain guard.
  float corroborated=smooth((.63f-std::max(q[80],nearEvidence))/.42f)*smooth((ns.interference-.24f)/.61f);
  if(focus){
   reject*=1-.79f*conflictGuard*(1-corroborated);
   reject=std::max(reject,rival*fixedGain*corroborated*(1-recheck));
   voiceProbability=std::max(voiceProbability,conflictGuard*vad);
  }
  for(int c=0;c<40;c++){
   float unshared=smooth((detail[40+c]-detail[c]+.40f)/.99f);
   float presence=smooth((std::max(farEvidence,ns.background)-.04f)/.31f);
   float risk=unshared*presence;
   float& sm=ns.speakerCut[c];
   sm=follow(sm,risk,risk>sm?12.f:24.f);
  }
  // Estimate competing speech only when both heads find voiced interference.
  // Do not close a second wideband gate. Reuse the shared 10 ms hop and
  // hold a frequency-specific envelope across adjacent analysis frames.
  float support=std::min(farEvidence,rivalPower[81]);
  // Store short-term spectral shapes of trusted primary speech. The codebook
  // lives only in this stream and is cleared with the speaker reference.
  float shape[40]{},estimate[40]{},norm=0;
  for(int j=0;j<36;j++){
   float a=ns.history[(ns.pos-1)%12][j]/total;
   shape[j]=sqrtf(sqrtf(std::min(1.f,a)));norm+=shape[j]*shape[j];
  }
  norm=1.f/sqrtf(norm+1.e-12f);
  for(auto& z:shape)z*=norm;
  if(ns.retry>=159||!focus)ns.used=0;
  float confidence=0;
  if(focus&&ns.used>=24){
   float best[4]{},totalWeight=0;int which[4]{};
   for(int i=0;i<ns.used;i++){
    float sim=StudioDot::dot<0>(ns.library[i],shape,0.f);
    if(sim<=best[3])continue;
    int p=3;while(p>0&&sim>best[p-1]){best[p]=best[p-1];which[p]=which[p-1];--p;}
    best[p]=sim;which[p]=i;
   }
   for(int i=0;i<4;i++){
    float weight=std::exp(55.f*(best[i]-best[0]));
    for(int j=0;j<36;j++)estimate[j]+=ns.library[which[i]][j]*weight;
    totalWeight+=weight;
   }
   for(float& z:estimate)z/=totalWeight;
   confidence=smooth((best[0]-.69f)/.18f);
  }
  if(focus&&!verifier.veto()&&!locked&&vad>.8f&&hazard<.22f&&q[80]>.65f&&nearEvidence>.60f&&level>-6.f&&ns.pos%4==0){
   int at=ns.used<128?ns.used:((ns.pos*2654435761u)>>25);
   std::copy_n(shape,40,ns.library[at]);
   ns.used=std::min(128,ns.used+1);
  }
  float reliable=1-smooth((farEvidence-q[81]-.22f)/.32f);
  float keySupport=std::min(q[81]*1.30f,support+.08f*q[81]);
  float voicedMix=smooth((detail[80]+detail[81]-.55f)/.35f)*smooth((q[80]+q[81]-.40f)/.50f);
  float matchSpeech=smooth((rnShare-.31f)/.44f)*smooth((q[81]-.04f)/.15f)*voicedMix*smooth((vad-.24f)/.60f)*smooth((.44f-hazard)/.32f);
  float doubleTalk=focus?reliable*matchSpeech*track*smooth((keySupport-.03f)/.205f)*smooth((human-.39f)/.53f):0;
  ns.remoteSpeech=follow(ns.remoteSpeech,doubleTalk,doubleTalk>ns.remoteSpeech?8.f:54.f);
  for(int j=0;j<40;j++){
   float r=rivalPower[40+j],a=rivalPower[j];
   float affinity=std::clamp((r+.01f)/(a+r+.04f),0.f,1.f);
   float strength=smooth((affinity-.18f)/.66f)*smooth((r-.07f)/.39f);
   float excess=smooth((shape[j]-estimate[j]-.003f)/(.046f+.36f*estimate[j]));
   float dictionary=confidence*excess;
   float powerShare=ns.history[(ns.pos-1)%12][j]/total;
   float prominent=smooth((powerShare-.006f)/.051f);
   float goal=ns.remoteSpeech*(.59f*strength+.41f*dictionary)*(.25f+.75f*prominent);
   ns.direct[j]=follow(ns.direct[j],goal,goal>ns.direct[j]?6.f:20.f);
  }
  // The new selective mask takes over some of the common reduction in
  // overlaps. Preserve the speaker's natural envelope when both heads
  // report close speech. Leave the makeup guard alone on background turns.
  float localSupport=smooth((std::min(nearEvidence,q[80])-.18f)/.37f)*smooth((vad-.15f)/.63f);
  float relief=std::max(localSupport,foreground*.78f)*(1-corroborated)*(1-pureRival);
  reject*=1-.86f*relief;
  // Track short resonant tails; require bass energy and a coincident onset.
  float lowShare=bass+(.36f*(power[2]+power[3]+power[4]))/total;
  float subImpulse=smooth((lowShare-.072f)/.18f)*smooth((bass-.005f)/.055f);
  float rumble=smooth((lowShare-.07f)/.24f)*smooth((q[82]+hazard*.32f-.10f)/.26f);
  float growth=0;
  if(ns.pos>4){
   float pastBass=1.e-9f;
   for(int t=2;t<=4;t++)for(int j=0;j<5;j++)pastBass+=ns.history[(ns.pos-1-t)%12][j];
   growth=smooth((logf(3.f*(total*bass+1.e-10f)/pastBass)-.65f)/1.75f);
  }
  float onset=smooth((bass-.036f)/.114f)*growth;
  float excite=enabled&&v[idx(10)]>.5f?onset*impactStrength*std::max(rumble,hit):0;
  float burstStrength=enabled&&v[idx(10)]>.5f?subImpulse*growth*impactStrength:0;
  ns.hitEnvelope=std::max(excite,ns.hitEnvelope*.88f);
  float cues[48]={vad,human,rnShare,hazard,reaction,match,key.s.similar,key.s.confidence,ready,
    q[80],q[81],detail[80],detail[81],rivalPower[80],rivalPower[81],absent,
    std::min(reject/22.f,1.f),quiet,hit,edgeCut,m.voiced,m.foreground,
    std::clamp((level-ns.level)*.15f,-1.5f,1.5f),ns.remoteSpeech};
  constexpr int limits[]={0,2,4,6,10,15,23,36,59,100,170,260,360};
  for(int c=0;c<12;c++){
   float mass=1.e-12f,peak=0;
   for(int k=limits[c];k<limits[c+1];k++){mass+=power[k];peak=std::max(peak,power[k]);}
   cues[24+c]=std::clamp(.18f*(logf(mass)-level)+1.f,-2.2f,1.f);
   cues[36+c]=peak/mass;
  }
  // Smooth evidence for nearby continuous speech and short reactions.
  // An isolated spike in generic VAD should not open all makeup gain.
  presence.infer(cues);
  auto& ps=presence.s;
  float center=0;
  for(int k=2;k<=13;k++)center+=power[k];
  float vowel=smooth((center/total-.06f)/.26f);
  float conf=.6f*ps.out[0]+.4f*ps.out[1];
  float react=smooth((std::max(reply,reaction)-.14f)/.41f)*(1-hazard);
  float directCue=std::max(nearEvidence,q[80]);
  float good=std::max(smooth((directCue-.52f)/.34f),smooth((conf-.71f)/.26f));
  float voiced=vowel*smooth((vad-.32f)/.53f)*smooth((rnShare-.39f)/.49f);
  float evidence=std::max(react,voiced*good);
  ps.main=follow(ps.main,evidence,evidence>ps.main?8.f:165.f);
  if(level<-12.f)ps.main*=.9f;
  float recent=smooth((ps.main-.055f)/.30f);
  float lowBody=1-vowel;
  float click=lowBody*smooth((.72f-match)/.5f)*smooth((.78f-nearEvidence)/.28f);
  float diffuse=lowBody*smooth((.68f-rnShare)/.32f)*smooth((.65f-ps.out[2])/.39f);
  float lowConfidence=smooth((.72f-conf)/.32f)*smooth((.75f-rnShare)/.43f);
  float unvoicedRisk=std::max(diffuse,lowConfidence)*(1-recent);
  float risk=std::max(click*(1-.65f*recent),unvoicedRisk);
  // Reaction estimates occasionally spike on metal clicks. Protection
  // requires nearby voice structure when the onset itself is inharmonic.
  float highOnly=smooth((.29f-center/total)/.19f)*smooth((.57f-match)/.43f);
  float percussiveRisk=highOnly*smooth((.65f-nearEvidence)/.23f);
  float confidenceOfBody=voiced*smooth((std::max(nearEvidence,ps.out[2])-.41f)/.37f);
  ps.quality=follow(ps.quality,confidenceOfBody,confidenceOfBody>ps.quality?15.f:137.f);
  if(level<-10.f)ps.quality*=.75f;
  float chatter=smooth((.94f-human)/.36f)*smooth((.79f-q[80])/.37f);
  ps.bed=follow(ps.bed,chatter,chatter>ps.bed?45.f:155.f);
  float mixed=focus?track*rival*smooth((ps.bed-.30f)/.49f)*smooth((.80f-q[80])/.34f)*(1-recent):0;
  float noBody=1-smooth((ps.quality-.03f)/.27f);
  float spike=percussiveRisk*noBody*(1-.55f*reply)*smooth((.87f-ps.out[2])/.31f);
  float lowSupport=smooth((.62f-ps.out[2])/.40f)*smooth((.86f-human)/.34f);
  float offMic=focus?track*rival*smooth((absent-.46f)/.41f)*smooth((.52f-key.s.similar)/.25f)*lowSupport:0;
  // Let the established separation path handle speech with a strong matched
  // harmonic component. Reserve stronger attenuation for non-speech.
  float guardRisk=std::max({spike,offMic,mixed*(1-.86f*react),risk*(1-.85f*react)});
  float goal=enabled?depth*guardRisk:0;
  ps.trim=follow(ps.trim,goal,goal>ps.trim?3.f:9.f);
  float discount=ps.trim*(13.f+.80f*std::min(16.f,fixedGain));
  levelEvidence*=1-ps.trim;
  float anchored=smooth((conf-.65f)/.30f)*vowel*smooth((human-.54f)/.32f)*smooth((rnShare-.46f)/.43f);
  float keepGain=anchored*(1-absent)*(1-corroborated)*smooth((match-.63f)/.29f);
  reject*=1-.52f*keepGain;
  reject+=discount;
  if(focus)verifier.update(vad,std::max(q[81],farEvidence),directCue,absent,hazard,react);
  float secondary=focus?rival*verifier.away*(1-recheck)*smooth((.43f-foreground)/.39f):0;
  float sustainedRival=smooth((verifier.disagreement-.36f)/.32f)*(1-react)*(registered?1.f:smooth((float(verifier.idle)-340.f)/240.f));
  secondary=std::max(secondary,rival*sustainedRival*(1-recheck));
  reject=reject*(1-.38f*verifier.localMatch*overlap)+secondary*(.80f*cutoff+.78f*fixedGain);
  levelEvidence*=1-secondary;
  voiceProbability*=1-secondary;
  float car=enabled&&v[idx(19)]>.5f?std::clamp(-(v[idx(19)+1]*(1-keep)/20.f+v[idx(19)+2]*keep/10.f),0.f,1.f):0;
  float pastSub=1.e-9f;
  for(int t=2;t<=5;t++)for(int j=0;j<2;j++)pastSub+=.25f*ns.history[(ns.pos+11-t)%12][j];
  float rise=smooth((total*bass/pastSub-1.6f)/6.f);
  float thump=smooth((bass-.0028f)/.019f)*smooth((lowShare-.043f)/.075f)*smooth((m.voiced-.39f)/.45f)*smooth((vad-.42f)/.47f);
  // A deep or close voice can dominate the low bins. Defer to the trained
  // heads if both the near-voice and the periodic component remain strong.
  float toneSafe=smooth((rnShare-.65f)/.25f)*smooth((directCue-.48f)/.33f)*smooth((human-.60f)/.28f);
  float strikeCue=smooth((q[82]+.31f*hazard-.023f)/.10f);
  // At 50 Hz the front-end high-pass removes most of the fundamental.
  // With the high-pass out, require positive transient evidence to avoid
  // classifying a low voice as a new thump.
  float subLoss=smooth((highPassHz-35.f)/80.f);
  float rawImpact=smooth((q[82]-.096f)/.21f)*smooth((bass-.010f)/.040f);
  thump*=(1-.90f*toneSafe*(1-strikeCue))*(subLoss+(1-subLoss)*rawImpact);
  motion.update(power,total,thump*std::max(rise,smooth((bass-.024f)/.07f)),enabled&&v[idx(10)]>.5f?impactStrength:0);
  float motor=motion.motor*car*smooth((m.voiced-.15f)/.49f)*(1-.96f*toneSafe);
  float uncertainty=smooth((.79f-directCue)/.40f)*smooth((.97f-rnShare)/.16f);
  motor*=subLoss+(1-subLoss)*uncertainty;
  float roadCue=smooth((motor-.10f)/.31f)*smooth((m.voiced-.37f)/.50f)*smooth((rnShare-.18f)/.39f)*smooth((match-.54f)/.33f);
  motion.engineVoice=follow(motion.engineVoice,roadCue,roadCue>motion.engineVoice?16.f:105.f);
  float rescueVoice=motion.engineVoice*car*(1-pureRival)*smooth((m.voiced-.18f)/.48f);
  reject*=1-.96f*rescueVoice;
  float roadMix=rescueVoice*depth*smooth((vad-.26f)/.56f)*smooth((m.foreground-.29f)/.38f)*(1-.85f*hit)*(1-secondary)*(1-motion.shock*.33f);
  float roadLevel=amp(-manual)*quiet;
  float vol=amp(-manual-reject);

  constexpr int edges[]={0,2,3,4,5,6,7,8,10,12,14,16,19,22,25,28,32,37,42,48,55,63,72,82,94,108,124,142,163,190,225,285,360,481};
#ifdef LITE_DIAG
  if(record&&nrec<cap){
   float row[]={level,vad,human,p[66],p[67],p[68],rnShare,hazard,reply,ready,distance,match,key.s.confidence,key.s.similar,mismatch,other,m.away,reject,soft,m.level,q[80],q[81],detail[80],detail[81]};
   memcpy(record+nrec++*24,row,sizeof row);
  }
#endif
  float decays[64];
  float safe=std::max({smooth((m.voiced-.08f)/.56f)*own,localVoice,localReact});
  float ambience=fit?std::max(learn.affinity[0],learn.affinity[1]):0;
  for(int z=0;z<64;z++){
   float& held=learn.focus.cut[z];
   held=follow(held,local[z],local[z]>held?16.f:110.f);
   float match=std::max(local[z],held);
   float weight=(1-.98f*safe)*(1-.61f*rnShare*human);
   decays[z]=fit?amp(-weight*(15.f*match+6.f*ambience)):1.f;
  }
  int band=0,j=0,region=0;
  for(int k=0;k<=480;k++){
   while(k>=edges[band+1])++band;while(k>=edge(j+1))++j;
   float prob=p[band];
   float nearGain=p[33+band];
   float selected=prob+rival*(nearGain-prob)*.8f;
   float restore=std::max(.38f*preserve,reply*(1-hazard));
   float pass=selected+restore*(1-selected);
   float mask=v[0]>.5f?pass+.10f*keep*pass*(1-pass):pass;
   float decay=decays[j];
   float protection=std::max(localVoice,localReact)*(1-local[j]);
   float wetMix=k>=400?0.f:1-std::min(.79f,dryShare+.19f*protection);
   float retained=sqrtf(std::min(1.f,mag(wet[k])/(power[k]+1.e-10f)));
   mask*=.16f+.84f*smooth(retained*3.3f);
   if(k>=400)mask=pass*keep;
   if(k<400&&keep>.4f)mask+=.24f*keep*(1-hazard)*retained*(1-mask);
   mask+=.54f*protection*(1-mask);
   if(focus)mask*=1-.44f*m.away*(1-selected);
   float active=vol*(quiet+.58f*protection*(1-quiet))*decay;
   if(focus)active*=1-.45f*m.away*(1-nearGain);
   float surge=smooth((hazard-.26f)/.56f)*(1-.91f*keep);
   float w=depth*wetMix*active*(1-.82f*hazard*(1-pass))*(1-.64f*surge);
   float dry=(1-depth)*vol+depth*(1-wetMix)*active*mask*(1-.64f*surge);
   while(k>=Near20::edge[region+1])++region;
   float both=q[40+region];
   float originalRatio=std::clamp(q[region]/(both+.02f),0.f,1.f);
   float legacyCut=blended*(1-smooth((originalRatio-.22f)/.70f));
   float selective=.97f*ns.speakerCut[region]*(1-.15f*foreground);
   float agreement=std::max({corroborated,pureRival*sustained,pureRival*(1-detail[region])});
   float distantCut=legacyCut*(.23f+.77f*agreement)*(1-.36f*foreground);
   float spk=1-speakerDepth*std::max(distantCut,selective);
   float knock=1-hit*(1-both*both*both*(k<6?.08f:.60f));
   knock*=1-edgeCut*.996f;
   if(k<6)knock*=1-.88f*hit;
   if(k>7)knock+=.86f*(1-knock)*both*both*rnShare*(1-thud);
   float probability=ns.direct[region];
   float protect=smooth((std::max(detail[region],q[region])-.33f)/.46f);
   float extra=speakerDepth*probability*(1-.23f*protect);
   spk*=1-.99f*smooth(1.84f*extra)*(k<21?1.f:k<48?.57f:.03f);
   float ring=std::max(ns.hitEnvelope,edgeCut*smooth((1-rnShare)*1.35f)*smooth((q[82]+hazard-.145f)/.25f))*(1.f-.95f*protect*rnShare);
   float bassCut=(k<=5?.998f:k<=15?.90f:.73f);
   float transientHold=smooth((.41f-rnShare)/.34f)*smooth((hit+edgeCut-.29f)/.52f)*smooth((hazard+q[82]+edgeCut-.13f)/.41f);
   knock*=(1-bassCut*ring)*(1-.95f*transientHold);
   // Reopen the ends of voiced sounds if neither energy estimator sees an impact.
   // With a strong ongoing syllable, use preceding band energy to
   // distinguish new low-frequency transients from sustained harmonics.
   if(k<50&&ns.pos>4&&impactStrength>0&&enabled&&v[idx(10)]>.5f){
    float before=0;
    for(int t=2;t<=4;t++)before=std::max(before,ns.history[(ns.pos-1-t)%12][region]);
    float now=ns.history[(ns.pos-1)%12][region]+1.e-10f;
    float prior=std::min(1.f,sqrtf(before/now));
    float periodic=smooth((before/total-.002f)/.064f)*smooth((prior-.42f)/.51f)*smooth((m.voiced-.52f)/.36f);
    float attack=std::max(burstStrength,ns.hitEnvelope);
    knock*=1-.95f*attack*(1-prior);
    knock+=.58f*periodic*(1-knock)*(1-attack*.66f)*smooth((rnShare-.25f)/.56f);
   }
   float reliableVoice=smooth((std::min(detail[region],q[region])-.48f)/.42f)*smooth((rnShare-.55f)/.37f);
   knock+=.56f*reliableVoice*(1-knock)*(1-smooth((q[82]+hazard-.05f)/.26f))*(1-onset);
   // Attenuate newly arrived energy; retain the harmonics already present
   // on either side of this hop. The future frame is RNNoise's own lookahead.
   if(motion.shock>.01f&&ns.pos>5&&k<72&&enabled&&v[idx(10)]>.5f){
    float history=0;
    for(int t=2;t<=5;t++)history+=.25f*ns.history[(ns.pos-1-t)%12][region];
    float now=ns.history[(ns.pos-1)%12][region]+1.e-10f;
    float prior=std::min(1.f,history/now);
    float continuity=smooth((prior-.09f)/.70f)*smooth(ahead[k]/(power[k]+1.e-10f)*1.6f)*body;
    float growthCut=smooth((.85f-prior)/.78f);
    knock+=motion.shock*.73f*continuity*(1-knock)*rnShare*smooth((human-.55f)/.31f);
    knock*=1-motion.shock*(k<2?.99f:k<6?.94f:.71f)*std::max(growthCut,k<2?1.f:k<5?.58f:.024f);
   }
   if(motor+rescueVoice>.001f){
    float restore=rescueVoice*(k<5?.24f:.80f);
    spk+=restore*(1-spk);
    knock+=restore*(1-knock)*(1-motion.shock);
    knock*=1-motor*motion.reduce(k,power[k]);
   }
   float mult=1-depth*(1-spk*knock);
   w*=mult;dry*=mult;
   float confidence=focus?detail[region]:std::max(detail[region],detail[40+region]);
   float cleanSpeech=smooth((confidence-.44f)/.43f)*smooth((m.voiced-.19f)/.65f);
   float recover=cleanSpeech*(1-hazard)*(1-hit)*(1-.8f*local[j])*(1-.77f*selective);
   float intact=smooth((detail[region]-.31f)/.50f)*smooth((q[region]-.2f)/.65f)*(1-hazard)*(1-hit)*(1-ns.hitEnvelope)*smooth((m.voiced-.19f)/.55f);
   float lift=depth*(fidelity*.22f+.31f*recover+.21f*intact)*mult*active;
   w*=1-lift;dry+=lift*std::max(0.f,1.f-dry);
   if(roadMix>.001f&&k>=6&&k<=140){
    float mix=roadMix*(k<10?.25f:.68f);
    dry+=mix*(roadLevel-dry);w*=1-mix;
   }
   wet[k].r=w*wet[k].r+dry*raw[k].r;wet[k].i=w*wet[k].i+dry*raw[k].i;
  }
  memcpy(filtered,wet,sizeof wet);
 }
};
