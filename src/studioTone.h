#pragma once
// MicFlow Studio, 48 kHz mono. No allocation or delay on the direct path.
struct StudioTone {
 struct Filter {
  double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
  void set(double b,double c,double d,double e,double f,double g){
   b0=b/e;b1=c/e;b2=d/e;a1=f/e;a2=g/e;
  }
  double step(double x){
   double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;
   if(std::abs(z1)<1e-28)z1=0;
   if(std::abs(z2)<1e-28)z2=0;
   return y;
  }
  void setup(int k,double hz,double q,double db){
   double w=6.283185307179586*hz/48000,c=cos(w),a=sin(w)/(2*q),g=pow(10.,db/40.);
   if(k==0)set((1+c)/2,-1-c,(1+c)/2,1+a,-2*c,1-a);
   else if(k!=5)set(1+a*g,-2*c,1-a*g,1+a/g,-2*c,1-a/g);
   else{
    double d=2*sqrt(g)*a;
    set(g*(g+1+(g-1)*c+d),-2*g*(g-1+(g+1)*c),g*(g+1+(g-1)*c-d),
        g+1-(g-1)*c+d,2*(g-1-(g+1)*c),g+1-(g-1)*c-d);
   }
  }
 } filters[6];
 // Short, diffuse mono return. Predelay applies only to the wet path.
 struct Room {
  static constexpr int size[8]={1193,1297,1459,1571,1723,1889,2039,2221};
  float feedback[8]{},line[8][2221]{},damp[8]{},pre[2400]{},diff[4][433]{};
  int pos[8]{},head=0,ap[4]{};
  float lo=0,hi=0;
  Room(){for(int j=0;j<8;j++)feedback[j]=std::pow(.001f,size[j]/(48000.f*.56f));}
  void clear(){
   for(auto& v:line)std::fill_n(v,2221,0.f);
   for(auto& v:diff)std::fill_n(v,433,0.f);
   std::fill_n(pre,2400,0.f);std::fill_n(damp,8,0.f);
   lo=hi=0;
  }
  // Crossfade the diffusion and damping coefficients continuously.
  // Softness 50 is the original 1.8.1 impulse response.
  float step(float x,float shape){
   float lp=.48f-shape*.31f;
   float hf=.77f-(shape>=0?.36f:.18f)*shape;
   float spread=.62f+.13f*shape;
   float u=pre[head];pre[head]=x;if(++head==2400)head=0;
   lo+=.008f*(u-lo);hi+=lp*(u-lo-hi);u=hi;
   constexpr int lengths[]={107,181,281,433};
   for(int i=0;i<4;i++){
    auto& t=diff[i][ap[i]];float v=t-spread*u;t=u+spread*v;u=v;
    if(++ap[i]==lengths[i])ap[i]=0;
   }
   float sum=0,out=0;
   for(int j=0;j<8;j++){
    float v=line[j][pos[j]];
    out+=(j&1)?-v:v;
    damp[j]+=hf*(v-damp[j]);sum+=damp[j];
   }
   for(int j=0;j<8;j++){
    line[j][pos[j]]=.35355339f*u+(damp[j]-.25f*sum)*feedback[j];
    if(++pos[j]==size[j])pos[j]=0;
   }
   return out;
  }
 } room;
 double smooth[ToneCount]{},target[ToneCount]{},postTrim=1;
 float original[4096]{};
 bool fresh=true;
 void setup(const double* v){
  for(int i=0;i<ToneCount;i++)target[i]=v[i];
  // Normalise measured 48 kHz return energy; the dry signal is untouched.
  constexpr double correction[]={-3.516743,-2.657276,-1.802090,-.925488,0.,
                                  1.084415,2.289551,3.711193,5.543018};
  double idx=std::clamp(v[10]*.08,0.,8.);
  int k=std::min(int(idx),7);
  double trim=correction[k]+(idx-k)*(correction[k+1]-correction[k]);
  target[9]=(v[8]>.5&&v[9]>0.)?.00623f*std::pow(10.,(roomDb(v[9])+trim)/20.):0.;
  if(target[9]==0.&&smooth[9]!=0.){
   // Flush once on transition. A quick re-enable cannot revive an old tail.
   smooth[9]=0.;room.clear();
  }
  target[10]=(v[10]-50.)/50.;
  if(fresh){
   std::copy(target,target+ToneCount,smooth);fresh=false;
   for(int i=0;i<6;i++)retune(i);
  }
 }
 void retune(int i){
  // Fit the width and shelf warping of the two saved Nova curves at 48 kHz.
  constexpr double centers[]={0,349.72,1094.32,3211.85,7029.94,12840};
  constexpr double q[]={.70950,1.49199,1.48237,1.12706,1.75905,.65511};
  constexpr double scale[]={0,1.00168,1.02081,1.04120,1.01246,.93515};
  filters[i].setup(i,i?centers[i]:smooth[0]*1.00217,q[i],smooth[i]*scale[i]);
  if(i==5)postTrim=std::pow(10.,-.113185*smooth[5]/20.);
 }
 void update(){
  for(int i=0;i<6;i++){
   double delta=target[i]-smooth[i];
   if(delta!=0){smooth[i]=std::abs(delta)<.0001?target[i]:smooth[i]+.044*delta;retune(i);}
  }
 }
 float before(float x){
  smooth[6]+=.003*(target[6]-smooth[6]);
  double y=filters[1].step(filters[0].step(x));
  return float(x+smooth[6]*(y-x));
 }
 float after(float x){
  smooth[7]+=.003*(target[7]-smooth[7]);
  smooth[9]+=.002*(target[9]-smooth[9]);
  smooth[10]+=.001*(target[10]-smooth[10]);
  double y=x;
  for(int i=2;i<6;i++)y=filters[i].step(y);
  float dry=float(x+smooth[7]*(y*postTrim-x));
  if(target[9]==0.)return dry;
  return dry+float(smooth[9])*room.step(dry,float(smooth[10]));
 }
};
