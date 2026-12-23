#include "controls.h"
#include "monitor.h"
struct Plugin final:IComponent,IAudioProcessor,IEditController {
 std::atomic<uint32> refs{1};Stream* stream=nullptr;bool offline=false,inlineBlocks=false;int latency=Delay+Ahead;
 SpeakerArrangement bus=SpeakerArr::kStereo;std::atomic<double> values[Count]{};
 IComponentHandler* handler=nullptr;
 std::array<double,Count> other{};int slot=0;
 Monitor52 monitor;Meter meter;bool listenActive=false;
#ifdef MICFLOW_STUDIO
 std::atomic<double> noiseScale{.5};
 double otherScale=.5;
 std::array<std::atomic<double>,ToneCount> toneValues{};
 ToneValues altTone=originalTone();
 void setTone(const ToneValues& t){
  for(int j=0;j<ToneCount;j++)toneValues[j]=t[j];
 }
 ToneValues getTone()const{
  ToneValues t{};
  for(int j=0;j<ToneCount;j++)t[j]=toneValues[j].load(std::memory_order_relaxed);
  return t;
 }
 void applyMacro(Params& cfg)const{
  const float factor=2.f*float(noiseScale.load(std::memory_order_relaxed));
  if(factor==1)return;
  // Scale the two target depths, never the event switches or voice/reaction parameters.
  for(int k=10;k<=20;k++)for(int j=1;j<=2;j++){
   int i=idx(k)+j;
   cfg.v[i]=std::clamp(cfg.v[i]*factor,float(ctrl[i].lo),0.f);
  }
 }
#endif
 Plugin(){
#ifdef MICFLOW_STUDIO
 setTone(originalTone());
#endif
 Room15 r;if(r.load())meter.local.publish(r);for(int i=0;i<Count;i++)other[i]=values[i]=ctrl[i].norm(ctrl[i].initial);}
 ~Plugin(){setComponentHandler(nullptr);delete stream;}
 uint32 addRef() override{return ++refs;}
 uint32 release() override{auto r=--refs;if(!r)delete this;return r;}
 tresult queryInterface(const TUID id,void** p) override{
  *p=nullptr;
  if(!memcmp(id,IComponent_iid,16)||!memcmp(id,FUnknown_iid,16)||!memcmp(id,IPluginBase_iid,16))*p=(IComponent*)this;
  if(!memcmp(id,IAudioProcessor_iid,16))*p=(IAudioProcessor*)this;
  if(!memcmp(id,IEditController_iid,16))*p=(IEditController*)this;
  if(!*p)return kNoInterface;addRef();return kResultOk;
 }
 tresult initialize(FUnknown*) override{return kResultOk;}
 tresult terminate() override{setComponentHandler(nullptr);delete stream;stream=nullptr;return kResultOk;}
 tresult getControllerClassId(TUID) override{return kResultFalse;}
 tresult setIoMode(IoMode) override{return kResultOk;}
 int32 getBusCount(MediaType t,BusDirection dir) override{return t==kAudio?1:0;}
 tresult getBusInfo(MediaType t,BusDirection dir,int32 i,BusInfo& b) override{
  if(t!=kAudio||i<0||i>=1)return kInvalidArgument;b={};b.mediaType=t;b.direction=dir;
  b.channelCount=bus==SpeakerArr::kMono?1:2;b.busType=kMain;b.flags=BusInfo::kDefaultActive;
  if(i==1){b.busType=kAux;b.flags=0;memcpy(b.name,u"Removed",16);}else if(dir==kInput)memcpy(b.name,u"Input",12);else memcpy(b.name,u"Output",14);return 0;
 }
 tresult getRoutingInfo(RoutingInfo&,RoutingInfo&) override{return kNotImplemented;}
 tresult activateBus(MediaType type,BusDirection direction,int32 i,TBool active) override{
  if(type!=kAudio||i<0||i>=getBusCount(type,direction))return kInvalidArgument;
  if(i==1){listenActive=active;meter.aux=active;}return 0;
 }
 tresult setActive(TBool active) override{
  if(active){try{if(!stream){stream=new Stream;stream->net.init();}stream->net.meter=&meter;stream->latency=latency;stream->start(offline||inlineBlocks);}
   catch(...){delete stream;stream=nullptr;return kResultFalse;}}
  else if(stream)stream->stop();return 0;
 }
 static constexpr int ParamsTotal=ToneBase+ToneCount;
 struct Snapshot{
  uint32_t magic=0x32464D56,version=1;
  double active[ParamsTotal]{},other[ParamsTotal]{};
  uint32_t slot=0,reserved=0;
 };
 // No calibration, PCM, device data or identity is stored in host projects.
 tresult setState(IBStream* s) override{
  Snapshot state{};int32 n=0;
  if(!s||s->read(&state,sizeof state,&n)!=kResultOk||n!=sizeof state||
     state.magic!=0x32464D56||state.version!=1||state.slot>1)return kResultFalse;
  for(int i=0;i<ParamsTotal;i++)
   for(auto x:{state.active[i],state.other[i]})if(!std::isfinite(x)||x<0||x>1)return kResultFalse;
  for(int i=0;i<Count;i++){
   other[i]=ctrl[i].norm(ctrl[i].plain(state.other[i]));
   setParamNormalized(i,state.active[i]);
  }
  slot=state.slot;noiseScale=state.active[Count];otherScale=state.other[Count];
  ToneValues t{};
  for(int i=0;i<ToneCount;i++){
   t[i]=ctrl[ToneBase+i].plain(state.active[ToneBase+i]);
   altTone[i]=ctrl[ToneBase+i].plain(state.other[ToneBase+i]);
  }
  setTone(t);return kResultOk;
 }
 tresult getState(IBStream* s) override{
  Snapshot state{};int32 n=0;
  for(int i=0;i<ParamsTotal;i++)state.active[i]=getParamNormalized(i);
  for(int i=0;i<Count;i++)state.other[i]=other[i];
  state.other[Count]=otherScale;state.slot=slot;
  for(int j=0;j<ToneCount;j++)state.other[ToneBase+j]=ctrl[ToneBase+j].norm(altTone[j]);
  return s&&s->write(&state,sizeof state,&n)==kResultOk&&n==sizeof state?kResultOk:kResultFalse;
 }
 tresult setComponentState(IBStream* s) override{return setState(s);}
 tresult setBusArrangements(SpeakerArrangement* a,int32 n,SpeakerArrangement* b,int32 m) override{
  if(!a||!b||n!=1||m!=1||*a!=*b||(*a!=SpeakerArr::kMono&&*a!=SpeakerArr::kStereo))return kResultFalse;bus=*a;return 0;}
 tresult getBusArrangement(BusDirection dir,int32 i,SpeakerArrangement& a) override{a=bus;return (i<0||i>=getBusCount(kAudio,dir))?kResultFalse:0;}
 tresult canProcessSampleSize(int32 s) override{return s==kSample32||s==kSample64?0:kResultFalse;}
 uint32 getLatencySamples() override{return latency;}
 uint32 getTailSamples() override{return latency+48000;}
 tresult setupProcessing(ProcessSetup& s) override{
  offline=s.processMode==kOffline;
  if(s.sampleRate!=48000||s.maxSamplesPerBlock<0||s.maxSamplesPerBlock>8192)return kResultFalse;
  // Large callbacks can contain both the submission and its deadline.
  inlineBlocks=true;
  latency=Delay+Ahead;
return kResultOk;
 }
 tresult setProcessing(TBool) override{return 0;}
 template<typename T>void render(T** in,T** out,int ni,int no,int count,T** aux,int na){
  auto val=[&](int i){return ctrl[i].plain(values[i].load(std::memory_order_relaxed));};
  Params cfg;
  for(int i=0;i<Count;i++)cfg.v[i]=float(val(i));
#ifdef MICFLOW_STUDIO
  applyMacro(cfg);
  stream->tone.setup(getTone().data());
#endif
  if(!listenActive||!aux)cfg.v[15]=0;
  stream->setup(cfg);
  const bool visible=monitor.users.load(std::memory_order_relaxed)>0;
  uint64_t head=monitor.head.load(std::memory_order_relaxed);
  for(int i=0;i<count;i++){
   double x=ni==2?(in[0][i]+in[1][i])*.5:in[0][i];
   stream->ingest(std::isfinite(x)?float(std::clamp(x,-32.,32.)):0.f,cfg);
  }
  for(int i=0;i<count;i++){
   float y=stream->next(cfg);
   if(aux)for(int j=0;j<na;j++)aux[j][i]=stream->auxOut;
   if(visible)monitor.publish(head++,stream->aligned,y);
   for(int j=0;j<no;j++)out[j][i]=y;
  }
  auto& l=stream->limiter;
  if(visible){
   auto& dy=stream->dyn;
#ifdef MICFLOW_STUDIO
   meter.gainReady=dy.conversation.count==ConversationGain::blocks;
#endif
   meter.reduction[0]=-dy.gateDb;meter.reduction[1]=cfg[184]>.5?-dy.compDb:0;
   meter.reduction[2]=dy.levelDb;meter.repaired=stream->samplesRecovered.load();
   meter.pre=std::max(l.pre,meter.pre.load()*.99f);meter.peak=std::max(l.peak,meter.peak.load()*.99f);meter.limit=std::max(l.reduction,meter.limit.load()*.99f);meter.late=stream->misses.load();}
  l.pre=l.peak=l.reduction=0;
  if(visible)monitor.head.store(head,std::memory_order_release);
 }
 tresult process(ProcessData& d) override{
  auto c=d.inputParameterChanges;
  if(c)for(int i=0;i<c->getParameterCount();i++){auto q=c->getParameterData(i);int32 off;double v;
   if(q&&q->getPointCount()&&q->getPoint(q->getPointCount()-1,off,v)==0)setParamNormalized(q->getParameterId(),v);}
  if(!d.numInputs||!d.numOutputs||!d.numSamples)return 0;
  if(!stream||d.numSamples<0||d.numSamples>8192||!d.inputs||!d.outputs)return kResultFalse;
  auto& a=d.inputs[0];auto& b=d.outputs[0];b.silenceFlags=0;
  if(a.numChannels<=0||b.numChannels<=0)return 0;
  if(a.numChannels>2||b.numChannels>2||!a.channelBuffers32||!b.channelBuffers32)return kResultFalse;
  for(int ch=0;ch<a.numChannels;ch++)if(!a.channelBuffers32[ch])return kResultFalse;
  for(int ch=0;ch<b.numChannels;ch++)if(!b.channelBuffers32[ch])return kResultFalse;
  if(d.numOutputs!=1||d.numInputs!=1||canProcessSampleSize(d.symbolicSampleSize)!=kResultOk)return kResultFalse;
  AudioBusBuffers* aux=nullptr;
  if(d.symbolicSampleSize==kSample32)render(a.channelBuffers32,b.channelBuffers32,a.numChannels,b.numChannels,d.numSamples,aux?aux->channelBuffers32:nullptr,aux?aux->numChannels:0);
  else render(a.channelBuffers64,b.channelBuffers64,a.numChannels,b.numChannels,d.numSamples,aux?aux->channelBuffers64:nullptr,aux?aux->numChannels:0);
  return 0;
 }
 int32 getParameterCount() override{return ParamsTotal;}
 tresult getParameterInfo(int32 i,ParameterInfo& p) override{
  if(i<0||i>=ParamsTotal)return kInvalidArgument;
  p={};p.id=i;p.flags=ParameterInfo::kCanAutomate;
  if(i==1)p.flags|=ParameterInfo::kIsBypass;
  p.defaultNormalizedValue=ctrl[i].norm(ctrl[i].initial);
  p.stepCount=ctrl[i].steps;
  auto copy=[](auto& dst,const wchar_t* txt){wcsncpy((wchar_t*)dst,txt,sizeof(dst)/sizeof(dst[0])-1);};
  copy(p.title,ctrl[i].name);copy(p.shortTitle,ctrl[i].name);copy(p.units,ctrl[i].unit());return kResultOk;
 }
 tresult getParamStringByValue(ParamID i,double v,String128 out) override{
  if(i>=ParamsTotal||!out||!std::isfinite(v))return kInvalidArgument;
  format52(i,v,(wchar_t*)out,128);return kResultOk;
 }
 tresult getParamValueByString(ParamID i,TChar* s,double& v) override{
  if(i>=ParamsTotal||!s)return kInvalidArgument;
  auto t=(const wchar_t*)s;
  if(ctrl[i].flag()&&(!_wcsicmp(t,L"On")||!_wcsicmp(t,L"Off"))){v=(!_wcsicmp(t,L"On"));return kResultOk;}
  wchar_t* end=nullptr;double z=wcstod(t,&end);
  if(t==end||!std::isfinite(z))return kResultFalse;
  while(iswspace(*end))++end;
  if(*end&&_wcsicmp(end,ctrl[i].unit()))return kResultFalse;
  v=ctrl[i].norm(z);return kResultOk;
 }
 double normalizedParamToPlain(ParamID i,double v) override{return i<ParamsTotal?ctrl[i].plain(v):0.;}
 double plainParamToNormalized(ParamID i,double v) override{return i<ParamsTotal?ctrl[i].norm(v):0.;}
 double getParamNormalized(ParamID i) override{if(i==Count)return noiseScale.load();
  if(i>=ToneBase&&i<ParamsTotal)return ctrl[i].norm(toneValues[i-ToneBase].load());
  return i<Count?values[i].load():0.;}
 tresult setParamNormalized(ParamID i,double v) override{
  if(i>=ParamsTotal||!std::isfinite(v))return kInvalidArgument;
  v=std::clamp(v,0.,1.);
  if(i==Count){noiseScale=v;return kResultOk;}
  if(i>=ToneBase){
   if(i==ToneBase+9){
    double amount=std::round(v*1000.)/10.;
    toneValues[9]=amount;toneValues[8]=amount>0.?1.:0.;
   }else{
    if(i==ToneBase+8&&v>=.5&&toneValues[9].load()<=0.)toneValues[9]=50.;
    toneValues[i-ToneBase]=ctrl[i].plain(v);
   }
   return kResultOk;
  }
  if(v>=.5&&i==14)values[7]=0;
  if(v>=.5&&i==7)values[14]=0;
  values[i].store(ctrl[i].norm(ctrl[i].plain(v)));return kResultOk;
 }
 tresult setComponentHandler(IComponentHandler* h) override{
  if(h)h->addRef();if(handler)handler->release();handler=h;return kResultOk;
 }
 IPlugView* createView(FIDString type) override;
};
#ifdef NO_GUI
IPlugView* Plugin::createView(FIDString){return nullptr;}
#else
#include "editor.h"
#endif
struct Factory:IPluginFactory2{
 uint32 addRef() override{return 1;}uint32 release() override{return 1;}
 tresult queryInterface(const TUID id,void** p) override{
  *p=nullptr;if(memcmp(id,IPluginFactory2_iid,16)&&memcmp(id,IPluginFactory_iid,16)&&memcmp(id,FUnknown_iid,16))return kNoInterface;*p=this;return 0;}
 tresult getFactoryInfo(PFactoryInfo* p) override{*p=PFactoryInfo("MicFlow","","",0);return 0;}
 tresult getClassInfo2(int32 i,PClassInfo2* p) override{if(i)return kInvalidArgument;*p=PClassInfo2(cid,PClassInfo::kManyInstances,"Audio Module Class","MicFlow Lite",0,"Fx|Restoration","MicFlow",MF_VERSION,"VST 3.8.0");return 0;}
 int32 countClasses() override{return 1;}
 tresult getClassInfo(int32 i,PClassInfo* p) override{if(i)return kInvalidArgument;
  *p=PClassInfo(cid,PClassInfo::kManyInstances,"Audio Module Class","MicFlow Lite");return 0;}
 tresult createInstance(FIDString c,FIDString id,void** p) override{
  *p=nullptr;if(memcmp(c,cid,16))return kNoInterface;auto v=new Plugin;auto r=v->queryInterface(id,p);v->release();return r;}
};
extern "C" __declspec(dllexport) IPluginFactory* GetPluginFactory(){static Factory f;return &f;}
extern "C" __declspec(dllexport) bool InitDll(){return true;}
extern "C" __declspec(dllexport) bool ExitDll(){return true;}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH)self=h;return TRUE;}
