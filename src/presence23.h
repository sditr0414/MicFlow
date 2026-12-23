#pragma once
// Post-filter confidence estimator. The recurrent state is stream-local.
// Weights follow PyTorch GRU reset, update, candidate gate order.
struct Presence23 {
 struct Weights {
  float a[48][48],ab[48],gi[120][48],gh[120][40],bi[120],bh[120];
  float b[32][88],bb[32],c[3][32],cb[3];
 } w;
 static_assert(sizeof(Weights)==16099*4);
 struct State {
  float hidden[40]{},out[3]{},main=0,absence=0,bed=0,trim=0,quality=0,remote=0;
  int quiet=0;
 }s;
 void infer(const float* x){
  float h[88],i[120],r[120],b[32];
  for(int j=0;j<48;j++)h[j]=std::max(0.f,StudioDot::dot<0>(w.a[j],x,w.ab[j]));
  for(int j=0;j<120;j++){
   i[j]=StudioDot::dot<0>(w.gi[j],h,w.bi[j]);
   r[j]=StudioDot::dot<0>(w.gh[j],s.hidden,w.bh[j]);
  }
  for(int j=0;j<40;j++){
   float z=Distilled::sigmoid(i[40+j]+r[40+j]);
   float u=tanhf(i[80+j]+r[80+j]*Distilled::sigmoid(i[j]+r[j]));
   h[48+j]=s.hidden[j]=u+z*(s.hidden[j]-u);
  }
  for(int j=0;j<32;j++)b[j]=std::max(0.f,StudioDot::dot<0>(w.b[j],h,w.bb[j]));
  for(int j=0;j<3;j++)s.out[j]=Distilled::sigmoid(StudioDot::dot<0>(w.c[j],b,w.cb[j]));
 }
};
