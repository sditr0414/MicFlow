#pragma once
// The identity reference is separate from the acoustic environment. It is
// retained across idle periods, but cleared on reset, device or focus changes.
struct Verifier24 {
 bool registered=false;
 float anchor[32]{},slow[32]{},window[32]{};
 float score=0,certainty=0,away=0,localMatch=0,disagreement=0;
 unsigned idle=0,trusted=0,observations=0;
 bool ready()const{return trusted>=24;}
 bool veto()const{return ready()&&((certainty>.24f&&score<.55f)||(idle>850&&certainty<.5f));}
 static void blend(float* dst,const float* src,float rate){
  for(int i=0;i<32;i++)dst[i]+=rate*(src[i]-dst[i]);
  VoiceKey::norm(dst);
 }
 void observe(const VoiceKey::State& key,bool lock,float voice,float hazard,float nearProb,float farProb,float level){
  idle=std::min(60000u,idle+1);
  if(key.quiet>=13){observations=0;certainty=score=0;disagreement=0;}
  if(!key.fresh)return;
  // Compare the instantaneous and multi-syllable keys before any adaptation.
  float rate=1.f/std::min(++observations,12u);
  blend(window,key.vector,rate);
  auto match=[&](const float* z){
   if(registered)return std::max(StudioDot::dot<0>(anchor,z,0.f),StudioDot::dot<0>(slow,z,0.f));
   return .67f*StudioDot::dot<0>(anchor,z,0.f)+.33f*StudioDot::dot<0>(slow,z,0.f);
  };
  score=.38f*match(key.vector)+.62f*match(window);
  certainty=smooth((trusted*1.f-12)/24)*smooth((observations*1.f-1)/6);
  if(ready()&&certainty>.6f&&score>.73f&&nearProb>.72f&&farProb<.19f)idle=0;
  if(registered||lock||key.num<24||voice<.54f||hazard>.19f||nearProb<.65f||farProb>.24f||level<-6.6f)return;
  if(ready()&&(score<.64f||match(key.vector)<.50f))return;
  idle=0;
  trusted=std::min(50000u,trusted+1);
  // Seal the early reference; the secondary centroid follows trusted changes.
  if(trusted<=100)blend(anchor,key.vector,1.f/trusted);
  blend(slow,key.vector,1.f/std::min(160u,trusted));
 }
 void update(float vad,float remote,float local,float missing,float hazard,float reaction){
  float different=certainty*smooth((.68f-score)/.27f);
  // A different voice can eventually fool the short-term acoustic model.
  // Require sustained, strong disagreement before overriding its decision.
  float conflict=certainty*smooth((.45f-score)/.27f)*vad*(1-hazard);
  disagreement=follow(disagreement,conflict,conflict>disagreement?310.f:83.f);
  float known=certainty*smooth((score-.56f)/.23f);
  float prolonged=smooth((float(idle)-850.f)/320.f);
  float distant=std::max(smooth((missing-.49f)/.45f)*smooth((remote-.42f)/.42f),prolonged*.83f);
  float other=different*distant*smooth((.48f-local)/.38f)*(1-reaction)*(1-hazard)*vad;
  away=follow(away,other,other>away?55.f:38.f);
  float main=known*vad*smooth((local-.26f)/.47f)*(1-missing);
  localMatch=follow(localMatch,main,main>localMatch?32.f:82.f);
 }
};

// Sustained motor noise has a persistent bass floor with shifting narrow
// peaks. Use multiple short block averages to avoid following bass vowels.
struct Motion24 {
 float blocks[6][16]{},floor[16]{},sum[6]{},motor=0,shock=0,engineVoice=0;
 unsigned tick=0;
 void update(const float* p,float total,float impulse,float impact){
  int b=tick/4%6;
  if(tick%4==0){sum[b]=0;std::fill_n(blocks[b],16,0.f);}
  sum[b]+=total;
  for(int j=0;j<16;j++)blocks[b][j]+=p[j];
  if(++tick%4==0&&tick>=24){
   float base=0,mean=1.e-10f;
   for(float f:sum)mean+=f/6;
   for(int j=0;j<16;j++){
    float lo=1.e30f,second=lo;
    for(auto& r:blocks){
     float a=r[j];second=std::min(second,std::max(a,lo));lo=std::min(lo,a);
    }
    floor[j]=.125f*(lo+second);
    if(j<=4)base+=floor[j];
   }
   float strength=smooth((base*4/mean-.022f)/.108f)*smooth(((floor[0]+floor[1])*4/mean-.0018f)/.011f);
   motor=follow(motor,strength,strength>motor?11.f:29.f);
  }
  shock=std::max(impact*impulse,shock*.78f);
 }
 float reduce(int k,float p)const{
  if(k>=16)return 0;
  float noise=floor[k]+.25f*(floor[k?k-1:0]+floor[k<15?k+1:15]);
  return (k<2?.97f:k<5?.89f:.69f)*smooth(2.6f*noise/(p+noise+1.e-10f));
 }
};
