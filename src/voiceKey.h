#pragma once
// Statistics-pooled voice representation; average only active frames.
// The live centroid is temporary. Only explicit calibration produces saved keys.
struct VoiceKey {
 struct Weights {float a[72][28],ab[72],b[56][72],bb[56],c[64][112],cb[64],d[32][64],db[32];} w;
 static_assert(sizeof(Weights)==15488*4);
 struct State {
  float ring[32][56]{},ref[32]{},similar=0,confidence=0;
  float vector[32]{};bool fresh=false;
  int used=0,num=0,quiet=0,age=0;
 }s;
 static void norm(float* a){
  float q=1e-12f;for(int j=0;j<32;j++)q+=a[j]*a[j];
  float z=1/sqrtf(q);for(int j=0;j<32;j++)a[j]*=z;
 }
 void feed(const float* features,float vad,float allow,bool frozen,const VoicePair24* saved=nullptr){
  encode(s,features,vad,allow,frozen,saved);
 }
 void encode(State& s,const float* features,float vad,float allow,bool frozen,const VoicePair24* saved=nullptr)const{
  s.fresh=false;
  if(!frozen&&++s.age>3600)s={};
  if(vad<.31f){
   if(++s.quiet>=13){s.num=0;s.confidence=0;s.similar=0;}
   return;
  }
  s.quiet=0;
  float a[72];
  for(int j=0;j<72;j++)a[j]=std::max(0.f,StudioDot::dot(w.a[j],features,w.ab[j]));
  float* r=s.ring[s.num%32];
  for(int j=0;j<56;j++)r[j]=std::max(0.f,StudioDot::dot(w.b[j],a,w.bb[j]));
  if(++s.num<12||s.num%4)return;
  int n=std::min(32,s.num);
  float h[112]{},c[64],key[32];
  for(int t=0;t<n;t++)for(int j=0;j<56;j++){float v=s.ring[t][j];h[j]+=v;h[j+56]+=v*v;}
  for(int j=0;j<56;j++){h[j]/=n;h[j+56]=sqrtf(h[j+56]/n+.0001f);}
  for(int j=0;j<64;j++)c[j]=std::max(0.f,StudioDot::dot(w.c[j],h,w.cb[j]));
  for(int j=0;j<32;j++)key[j]=StudioDot::dot(w.d[j],c,w.db[j]);
  norm(key);std::copy_n(key,32,s.vector);s.fresh=true;
  float sim=0;for(int j=0;j<32;j++)sim+=key[j]*s.ref[j];
  if(saved){
   float quiet=0;for(int j=0;j<32;j++)quiet+=key[j]*saved->soft.key[j];
   sim=std::max(sim,quiet);
  }
  s.similar=s.confidence?(.55f*s.similar+.45f*sim):sim;
  s.confidence=smooth((s.used-3.f)/15.f)*smooth((n-8.f)/16.f);
  if(!frozen&&n>=24&&allow>.45f&&(s.used<15||sim>.51f)){
   float rate=1.f/std::min(70,s.used+1);
   for(int j=0;j<32;j++)s.ref[j]+=rate*(key[j]-s.ref[j]);
   norm(s.ref);s.used=std::min(500,s.used+1);s.age=0;
  }
 }
};
