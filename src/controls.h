#pragma once
#include <array>
#include <cwctype>
struct Control {
 const wchar_t *name;double lo,hi,initial;const wchar_t* suffix;int steps;
 static const Control* releaseControl();
 bool flag()const{return steps==1;}
 bool reverse()const{return lo<0&&hi==0;}
 double norm(double v)const{return std::clamp(reverse()?(hi-v)/(hi-lo):(v-lo)/(hi-lo),0.,1.);}
 double plain(double n)const{n=std::clamp(n,0.,1.);if(this==releaseControl()&&n>0)n=std::max(n,.06);if(steps)n=std::round(n*steps)/steps;return reverse()?hi-(hi-lo)*n:lo+(hi-lo)*n;}
 const wchar_t* unit()const{return suffix;}
};
static constexpr Control ctrl[]={
#include "defaults.inc"
#include "dynparams.inc"
#ifdef MICFLOW_STUDIO
 {L"Noise", -40,0,-20,L"dB",0}, // Standalone macro, outside the 205-value preset
 {L"Low cut",20,300,120,L"Hz",0},
 {L"350 Hz",-12,12,-3,L"dB",0},
 {L"1.1 kHz",-12,12,-1.5,L"dB",0},
 {L"3.2 kHz",-12,12,2.5,L"dB",0},
 {L"7 kHz",-12,12,-4,L"dB",0},
 {L"12 kHz",-12,12,1,L"dB",0},
 {L"Input EQ",0,1,1,L"",1},
 {L"Output EQ",0,1,1,L"",1},
 {L"Reverb",0,1,0,L"",1},
 {L"Reverb amount",0,100,0,L"%",0},
 {L"Softness",0,100,50,L"%",0},
#endif
};
inline const Control* Control::releaseControl(){return ctrl+4;}
#include "names.inc"
constexpr int Classes=23;
#ifdef MICFLOW_STUDIO
constexpr int ToneCount=11,Count=sizeof(ctrl)/sizeof(ctrl[0])-1-ToneCount,ToneBase=Count+1;
// Zero is a hard wet bypass. Positive amounts use the old logarithmic
// return curve, with its reference at 50% and +24 dB at 100%.
inline double roomDb(double percent){return (percent-50.)*.48;}
inline double roomPercent(double dB){return std::clamp(50.+dB/.48,.1,100.);}
using ToneValues=std::array<double,ToneCount>;
inline ToneValues originalTone(){
 ToneValues p{};
 for(int j=0;j<ToneCount;j++)p[j]=ctrl[ToneBase+j].initial;
 return p;
}
#else
constexpr int Count=sizeof(ctrl)/sizeof(ctrl[0]);
#endif
constexpr int idx(int k){return 16+7*k;}
static_assert(Count==idx(Classes)+28);
inline float amp(float v){return std::pow(10.f,.05f*v);}
static void format52(int i,double n,wchar_t* s,int count){
 if(ctrl[i].flag())swprintf(s,count,L"%ls",n>=.5?L"On":L"Off");
 else swprintf(s,count,ctrl[i].steps?L"%.0f":L"%.1f",ctrl[i].plain(n));
}
struct Params{float v[Count];float operator[](int i)const{return v[i];}};
#include "calibration.h"
struct Meter {
#ifdef MICFLOW_STUDIO
 std::atomic<bool> gainReady{false};
#endif
 RoomLink local;
 std::atomic<float> reduction[3]{};
 std::atomic<int> repaired{0};
 std::atomic<float> confidence[Classes]{},cut[Classes]{},limit{0},peak{0},pre{0};
 std::atomic<int> speaker{0},late{0};
 std::atomic<bool> aux{false};
};
