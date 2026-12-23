#pragma once
#include <mmsystem.h>
#include <commdlg.h>
#include <memory>
#include <vector>
#include <string>
#include <cstdint>
#include <cwchar>
// GUI-owned, unprocessed microphone audio. No file is created until Save WAV.
struct MicTake {
 static constexpr size_t block=48000;
 using Part=std::unique_ptr<short[]>;
 std::vector<Part> parts;
 size_t used=0;
 unsigned session=0;
 bool failed=false,applied=false,exported=false,playError=false,fileError=false;
 HWAVEOUT device=nullptr;
 struct Packet { WAVEHDR header{};short stereo[4800*2]{}; };
 Packet packets[4]{};
 size_t cursor=0;
 ~MicTake(){clear();}
 void stop(){
  if(!device)return;
  waveOutReset(device);
  for(auto& p:packets){
   if(p.header.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&p.header,sizeof p.header);
   SecureZeroMemory(&p,sizeof p);
  }
  waveOutClose(device);device=nullptr;cursor=0;
 }
 void clear(){
  stop();
  for(auto& part:parts)SecureZeroMemory(part.get(),block*sizeof(short));
  parts.clear();used=0;session=0;failed=applied=exported=playError=fileError=false;
 }
 void drain(RoomLink& link){
  link.audio.drain(session,[&](const short* pcm){
   if(failed)return;
   try{
    if(used%block==0)parts.emplace_back(std::make_unique<short[]>(block));
    std::copy_n(pcm,480,parts.back().get()+used%block);used+=480;
   }catch(...){failed=true;}
  });
  if(failed){
   unsigned id=session;
   link.command.compare_exchange_strong(id,(id&~15u)|RoomLink::CaptureError);
  }
 }
 // Preview only goes to a Windows output explicitly selected by the user.
 // It is never copied to the MicFlow output ring or mixed into the microphone.
 static WAVEFORMATEX format(){return {WAVE_FORMAT_PCM,2,48000,192000,4,16,0};}
 size_t fill(Packet& packet){
  size_t n=std::min<size_t>(4800,used-cursor);
  if(!n)return 0;
  const short* src=parts[cursor/block].get()+cursor%block;
  for(size_t j=0;j<n;j++)packet.stereo[2*j]=packet.stereo[2*j+1]=src[j];
  cursor+=n;return n;
 }
 void pump(){
  if(!device)return;
  bool pending=false;
  for(auto& packet:packets){
   auto& h=packet.header;
   if(h.dwFlags&WHDR_PREPARED){
    if(!(h.dwFlags&WHDR_DONE)){pending=true;continue;}
    if(waveOutUnprepareHeader(device,&h,sizeof h)){stop();playError=true;return;}
   }
   auto n=fill(packet);if(!n)continue;
   h={};h.lpData=reinterpret_cast<LPSTR>(packet.stereo);h.dwBufferLength=DWORD(n*4);
   if(waveOutPrepareHeader(device,&h,sizeof h)||waveOutWrite(device,&h,sizeof h)){
    stop();playError=true;return;
   }
   pending=true;
  }
  if(!pending)stop();
 }
 void preview(HWND owner,const wchar_t* prompt){
  if(device){stop();return;}
  if(!used)return;
  playError=fileError=false;
  HMENU popup=CreatePopupMenu();if(!popup){playError=true;return;}
  AppendMenuW(popup,MF_STRING|MF_DISABLED,0,prompt);
  AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
  int available=0;
  for(UINT k=0;k<waveOutGetNumDevs();k++){
   WAVEOUTCAPSW caps{};
   if(waveOutGetDevCapsW(k,&caps,sizeof caps))continue;
   auto text=std::to_wstring(k+1)+L"  "+caps.szPname;
   AppendMenuW(popup,MF_STRING,k+1,text.c_str());++available;
  }
  POINT at{};GetCursorPos(&at);
  UINT id=available?TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,owner,nullptr):0;
  DestroyMenu(popup);
  if(!available)playError=true;
  if(!id||!used)return;
  WAVEFORMATEX fmt=format();
  if(waveOutOpen(&device,id-1,&fmt,0,0,CALLBACK_NULL)){device=nullptr;playError=true;return;}
  cursor=0;pump();
 }
 bool writeWave(const std::wstring& name)const{
  if(!used||name.size()<5||_wcsicmp(name.c_str()+name.size()-4,L".wav"))return false;
  auto tmp=name+L"."+std::to_wstring(GetCurrentProcessId())+L".part";
  HANDLE file=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  if(file==INVALID_HANDLE_VALUE)return false;
  bool ok=true;
  auto put=[&](const void* data,DWORD bytes){
   DWORD n=0;if(ok)ok=WriteFile(file,data,bytes,&n,nullptr)&&n==bytes;
  };
  auto dword=[&](uint32_t x){put(&x,4);};
  auto qword=[&](uint64_t x){put(&x,8);};
  uint64_t bytes=used*2;bool large=bytes>0xffffffffull-36;
  put(large?"RF64":"RIFF",4);dword(large?0xffffffffu:uint32_t(36+bytes));put("WAVE",4);
  if(large){put("ds64",4);dword(28);qword(72+bytes);qword(bytes);qword(used);dword(0);}
  put("fmt ",4);dword(16);dword(0x00010001);dword(48000);dword(96000);dword(0x00100002);
  put("data",4);dword(large?0xffffffffu:uint32_t(bytes));
  size_t left=used;
  for(auto& part:parts){auto n=std::min(block,left);put(part.get(),DWORD(n*2));left-=n;}
  ok=ok&&FlushFileBuffers(file);
  ok=CloseHandle(file)&&ok;
  if(ok&&MoveFileExW(tmp.c_str(),name.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return true;
  DeleteFileW(tmp.c_str());return false;
 }
 void saveAs(HWND owner,int slot,const wchar_t* title){
  stop();playError=fileError=false;
  if(!used)return;
  wchar_t path[2048]{};SYSTEMTIME dt{};GetLocalTime(&dt);
  const wchar_t* keys[]={L"Noise-A",L"Noise-B",L"Voice",L"Laugh",L"Yawn",L"Sigh",L"Hum",L"Other"};
  swprintf(path,2048,L"MicFlow-%ls-%04d%02d%02d-%02d%02d%02d.wav",keys[slot],dt.wYear,dt.wMonth,dt.wDay,dt.wHour,dt.wMinute,dt.wSecond);
  OPENFILENAMEW dlg{sizeof dlg};dlg.hwndOwner=owner;dlg.lpstrFile=path;dlg.nMaxFile=2048;
  dlg.lpstrFilter=L"WAV · 48 kHz · Mono · 16-bit PCM\0*.wav\0\0";
  dlg.lpstrTitle=title;dlg.lpstrDefExt=L"wav";
  dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_OVERWRITEPROMPT|OFN_EXPLORER;
  if(GetSaveFileNameW(&dlg)){
   fileError=!writeWave(path);if(!fileError)exported=true;
  }else fileError=CommDlgExtendedError()!=0;
 }
};
