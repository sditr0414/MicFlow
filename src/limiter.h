#pragma once
struct Limiter{
 float buf[256]{},tap[3][16]{},gain=1,peak=0,reduction=0,pre=0;
 float queue[256]{};unsigned when[256]{},head=0,end=0,t=0;
 Limiter(){
  for(int j=0;j<3;j++){
   double total=0;
   for(int i=0;i<16;i++){
    double x=3.141592653589793*(i-7-(j+1)*.25);
    double v=sin(x)/x*(.5-.5*cos(6.283185307179586*(i+.5)/16));
    tap[j][i]=v;total+=v;
   }
   for(auto& z:tap[j])z/=total;
  }
 }
 float process(float x,bool enabled,bool tp,float ceiling,float decay){
  unsigned n=t++;buf[n&255]=x;float v=fabsf(x);
  if(tp&&enabled){
   for(auto& phase:tap){float value=0;for(int i=0;i<16;i++)value+=phase[i]*buf[(n-i)&255];v=std::max(v,fabsf(value));}
  }
  while(head!=end&&n-when[head&255]>Ahead+10)head++;
  while(head!=end&&queue[(end-1)&255]<=v)end--;
  queue[end&255]=v;when[end++&255]=n;
  float raw=buf[(n-Ahead)&255];
  float wanted=enabled?std::min(1.f,(tp?ceiling*.984f:ceiling)/(queue[head&255]+1.e-15f)):1.f;
  gain=enabled?std::min(wanted,gain+(1-gain)*decay):1;
  float y=raw*gain;
  pre=std::max(pre,fabsf(raw));peak=std::max(peak,fabsf(y));reduction=std::max(reduction,1-gain);return y;
 }
};
