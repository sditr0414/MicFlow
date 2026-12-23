#pragma once
#include <wincrypt.h>
#include <cstddef>
#include <vector>

// The two examples remain separate. No PCM, timing history or model weights.
struct VoiceSample24 {
 float key[32]{}, shape[12]{}, spectrum[40]{};
 float pitch=0,brightness=0,level=0;
 bool valid()const{
  float length=0,mass=0;
  for(float v:key)length+=v*v;
  for(float v:shape){if(!(v>=0&&v<=1.001f))return false;mass+=v;}
  for(float v:spectrum)if(!(v>=-30.f&&v<=24.f))return false;
  return std::abs(length-1.f)<.005f&&std::abs(mass-1.f)<.05f
   &&pitch>=0&&pitch<10&&brightness>=-13.01f&&brightness<=.01f&&level>=-10&&level<=12;
 }
};
struct VoicePair24 {
 static constexpr unsigned format=0x314B564D; // MVK1: Lite 2.4 VoiceKey encoder
 unsigned marker=0;
 VoiceSample24 soft,normal;
 bool available()const{return marker==format;}
 bool valid()const{return available()&&soft.valid()&&normal.valid();}
 // Persist as a Windows user-bound blob. Called by the GUI only.
 bool store(FILE* f)const{
  if(!valid())return false;
  DATA_BLOB in{sizeof(*this),reinterpret_cast<BYTE*>(const_cast<VoicePair24*>(this))},out{};
  if(!CryptProtectData(&in,L"MicFlow Lite voice",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
  bool ok=out.cbData<=8192&&fwrite(out.pbData,1,out.cbData,f)==out.cbData;
  LocalFree(out.pbData);return ok;
 }
 bool restore(FILE* f){
  BYTE encrypted[8192];size_t size=fread(encrypted,1,sizeof encrypted,f);
  if(ferror(f)||fgetc(f)!=EOF||ferror(f))return false;
  if(!size)return true; // Original 800-byte room file
  DATA_BLOB in{DWORD(size),encrypted},out{};
  if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
  if(out.cbData==sizeof(*this))memcpy(this,out.pbData,sizeof(*this));
  SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);
  return valid();
 }
};

// No allocation and no disk access while measuring. Accumulate only marked
// speech, using a dedicated pooling window for each part of calibration.
struct VoiceStats24 {
 VoiceSample24 mean;
 unsigned count=0,keys=0,periods=0;
 void add(const float* vector,const float* shape,const float* spectrum,float level,float pitch,float bright){
  const float rate=1.f/++count;
  for(int j=0;j<12;j++)mean.shape[j]+=rate*(shape[j]-mean.shape[j]);
  for(int j=0;j<40;j++)mean.spectrum[j]+=rate*(spectrum[j]-mean.spectrum[j]);
  mean.level+=rate*(level-mean.level);
  mean.brightness+=rate*(bright-mean.brightness);
  if(pitch>0)mean.pitch+=(pitch-mean.pitch)/++periods;
  if(vector){
   float scale=1.f/++keys;
   for(int j=0;j<32;j++)mean.key[j]+=scale*(vector[j]-mean.key[j]);
  }
 }
 bool finish(VoiceSample24& dst)const{
  if(count<100||keys<12)return false;
  float norm=0;for(float x:mean.key)norm+=x*x;
  if(!(norm>.025f))return false;
  dst=mean;
  float scale=1.f/std::sqrt(norm);for(float& x:dst.key)x*=scale;
  return dst.valid();
 }
};
struct Enrollment24 {
 VoiceStats24 soft,normal;
 bool finish(VoicePair24& pair)const{
  if(!soft.finish(pair.soft)||!normal.finish(pair.normal))return false;
  pair.marker=VoicePair24::format;return true;
 }
};
