#pragma once
inline const wchar_t* languageName(int k){return k==0?L"English":k==1?L"日本語":L"한국어";}
inline std::wstring prefsDir(){
 wchar_t buf[1024];DWORD len=GetEnvironmentVariableW(L"LOCALAPPDATA",buf,1024);
 if(!len||len>=1024)return {};
 return std::wstring(buf)+L"\\MicFlow";
}
inline int readLanguage(){
 auto d=prefsDir();if(d.empty())return 0;
 int n=GetPrivateProfileIntW(L"Editor",L"Language",0,(d+L"\\Lite24.ini").c_str());
 return n>=0&&n<3?n:0;
}
inline bool saveLanguage(int n){
 auto d=prefsDir();if(d.empty())return false;
 CreateDirectoryW(d.c_str(),nullptr);
 return !!WritePrivateProfileStringW(L"Editor",L"Language",std::to_wstring(n).c_str(),(d+L"\\Lite24.ini").c_str());
}
