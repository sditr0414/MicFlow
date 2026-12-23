#pragma once
// Power-domain features shared with the RNNoise analysis. No separate FFT.
struct Near20 {
 static constexpr int edge[41]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,18,20,22,25,28,32,37,42,48,55,63,72,82,94,108,124,142,163,190,225,285,360,400,481};
 struct Weights{float a[128][161],ab[128],gi[384][128],gh[384][128],bi[384],bh[384],b[160][256],bb[160],c[83][160],cb[83];} w;
 struct State{
  float history[12][40]{},ref[40]{},hidden[128]{},mask[83]{},level=0,interference=0,thump=0;
  int used=0;float library[128][40]{},direct[40]{},hitEnvelope=0,remoteSpeech=0,speakerCut[40]{},primary=0,background=0;
  float observed[40]{},boostGuard=0,air=0,collision=0,risk=0,conflict=0;unsigned retry=0;
  unsigned pos=0,count=0;
 }s;
 void process(const float* power,const float* next,float level,Near20* rescue, Near20* rivalNet){
  float x[161];
  for(int j=0;j<40;j++){
   float a=0,c=0;for(int k=edge[j];k<edge[j+1];k++){a+=power[k];c+=next[k];}
   s.history[s.pos%12][j]=a;
   float m=0;for(auto& q:s.history)m+=q[j];m/=std::min(12u,s.pos+1);
   float l=s.observed[j]=logf(a+1.e-12f);
   x[j]=.20f*std::clamp(l-level,-21.f,0.f)+1.5f;
   x[40+j]=s.count?std::clamp(.20f*(l-s.ref[j]),-3.f,3.f):0;
   x[80+j]=std::clamp(.20f*(logf(c+1e-12f)-l),-2.f,2.f);
   x[120+j]=std::clamp(.20f*(l-logf(m+1e-12f)),-2.f,2.f);
  }
  x[160]=s.count?std::clamp(.25f*(level-s.level),-3.f,2.f):0;
  ++s.pos;
  infer(x);
  // Avoid relying on the last band for speaker identity. No audio is resampled.
  if(rescue){
   for(int j=39;j<160;j+=40)x[j]=0;
   rescue->infer(x);
   if(rivalNet)rivalNet->infer(x);
  }
 }
 void infer(const float* x){
  float h[256],i[384],r[384],b[160];
  for(int j=0;j<128;j++)h[128+j]=std::max(0.f,StudioDot::dot<0>(w.a[j],x,w.ab[j]));
  for(int j=0;j<384;j++){i[j]=StudioDot::dot<0>(w.gi[j],h+128,w.bi[j]);r[j]=StudioDot::dot<0>(w.gh[j],s.hidden,w.bh[j]);}
  for(int j=0;j<128;j++){
   float z=Distilled::sigmoid(i[128+j]+r[128+j]),u=tanhf(i[256+j]+r[256+j]*Distilled::sigmoid(i[j]+r[j]));
   h[j]=s.hidden[j]=u+z*(s.hidden[j]-u);
  }
  for(int j=0;j<160;j++)b[j]=std::max(0.f,StudioDot::dot<0>(w.b[j],h,w.bb[j]));
  for(int j=0;j<83;j++)s.mask[j]=Distilled::sigmoid(StudioDot::dot<0>(w.c[j],b,w.cb[j]));
 }
 void adapt(float level){
  float alpha=1.f/std::min(5200u,++s.count);
  for(int j=0;j<40;j++)s.ref[j]+=alpha*(s.observed[j]-s.ref[j]);
  s.level+=alpha*(level-s.level);
 }
};
