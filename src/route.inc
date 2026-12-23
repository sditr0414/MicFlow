// Host/device names, not transient PortAudio indices, identify a saved route.
// Channel names must match as well. Never choose an arbitrary default speaker.
using Text=std::wstring;
const wchar_t* tr(const wchar_t* en,const wchar_t* ja,const wchar_t* ko){
 if(editor)return editor->tr(en,ja,ko);
 int lang=readLanguage();return lang==1?ja:lang==2?ko:en;
}
Text wide(const char* p){
 if(!p||!*p)return {};
 UINT cp=CP_UTF8;
 int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,p,-1,nullptr,0);
 if(!n){cp=CP_ACP;n=MultiByteToWideChar(cp,0,p,-1,nullptr,0);}
 if(!n||n>1024)return {};
 Text t(n,0);MultiByteToWideChar(cp,0,p,-1,t.data(),n);t.pop_back();
 for(auto& c:t)if(c<32)c=L' ';
 return t;
}
struct Endpoint{
 int api,device,index,count;
 Text name,label;
 Text key()const{return std::to_wstring(api)+L"\t"+name+L"\t"+std::to_wstring(index)+L"\t"+std::to_wstring(count)+L"\t"+label;}
 Text display()const{return (api==3?L"ASIO   ·   ":L"Windows   ·   ")+name+L"   /   "+label;}
};
struct Route{
 Endpoint in{},out{};
 bool valid()const{
  return (in.api==3||in.api==13)&&in.api==out.api&&(in.api!=3||in.device==out.device)
    &&in.count>=1&&in.count<=2&&out.count>=1&&out.count<=2;
 }
 Text key()const{return in.key()+L"\n"+out.key();}
 int block()const{return in.api==3?128:480;}
};
Route current;
std::vector<Endpoint> inputs,outputs;
int readChannel=0,writeCount=2;
bool savedMute=true;
Text routePath(){return local+L".route";}
bool storeRoute(){
 if(!current.valid())return false;
#ifndef MICFLOW_STUDIO_TEST
 if(offline)return false;
#endif
 Text raw=Text(muted?L"1\n":L"0\n")+current.key();
 auto file=routePath(),tmp=file+L".new";
 auto f=_wfopen(tmp.c_str(),L"wb");if(!f)return false;
 bool ok=fwrite(raw.data(),sizeof(wchar_t),raw.size(),f)==raw.size();
 return fclose(f)==0&&ok&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
Text storedKey(){
 auto f=_wfopen(routePath().c_str(),L"rb");if(!f)return {};
 Text s(8192,0);
 size_t n=fread(s.data(),1,s.size()*sizeof(wchar_t),f);bool ok=feof(f)&&!ferror(f);
 fclose(f);if(!ok||n%2||n<8||s[1]!=L'\n'||(s[0]!=L'0'&&s[0]!=L'1'))return {};
 savedMute=s[0]==L'1';return s.substr(2,n/2-2);
}
bool findRoute(const Text& key,Route& result){
 if(key.empty())return false;
 int hits=0;
 for(auto& a:inputs)if(key.compare(0,a.key().size(),a.key())==0)
  for(auto& b:outputs){Route r{a,b};if(r.valid()&&r.key()==key){hits++;result=r;}}
 return hits==1;
}
void enumerate(){
 inputs.clear();outputs.clear();
 const int count=Pa_GetDeviceCount();
 for(int i=0;i<count;i++){
  auto d=Pa_GetDeviceInfo(i);if(!d)continue;
  auto h=Pa_GetHostApiInfo(d->host);if(!h)continue;
  auto name=wide(d->name);if(name.empty())continue;
  if(h->type==3&&d->inputs>0&&d->outputs>0){
   auto channel=[&](bool in,int j){
    const char* p=nullptr;
    int err=in?PaAsio_GetInputChannelName(i,j,&p):PaAsio_GetOutputChannelName(i,j,&p);
    return err||!p||!*p?std::to_wstring(j+1):wide(p);
   };
   for(int j=0;j<d->inputs;j++)inputs.push_back({3,i,j,1,name,channel(true,j)});
   for(int j=0;j<d->outputs;j+=2){
    bool pair=j+1<d->outputs;
    outputs.push_back({3,i,j,pair?2:1,name,channel(false,j)+(pair?L" + "+channel(false,j+1):L"")});
   }
  }else if(h->type==13){
   // Shared Windows endpoints. Don't select speaker loopback as a microphone.
   if(name.find(L"[Loopback]")!=Text::npos||name.find(L"(loopback)")!=Text::npos)continue;
   int n=std::min(2,d->inputs);
   for(int j=0;j<n;j++)inputs.push_back({13,i,j,n,name,n==1?L"Mono":j?L"2 · R":L"1 · L"});
   if(d->outputs)outputs.push_back({13,i,0,std::min(d->outputs,2),name,d->outputs==1?L"Mono":L"1 + 2"});
  }
 }
}
Route chosen;
INT_PTR CALLBACK deviceProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
 auto combo=[&](int id,UINT msg,WPARAM a=0,LPARAM b=0){return SendDlgItemMessageW(dlg,id,msg,a,b);};
 auto index=[&](int id){return int(combo(id,CB_GETITEMDATA,combo(id,CB_GETCURSEL)));};
 auto populate=[&](int id,const std::vector<Endpoint>& v,int source){
  combo(id,CB_RESETCONTENT);int select=-1;
  for(int i=0;i<int(v.size());i++){
   auto& e=v[i];
   if(source>=0&&(e.api!=inputs[source].api||(e.api==3&&e.device!=inputs[source].device)))continue;
   int row=int(combo(id,CB_ADDSTRING,0,(LPARAM)e.display().c_str()));
   if(row<0)continue;
   combo(id,CB_SETITEMDATA,row,i);
   if(e.key()==(id==201?chosen.in:chosen.out).key())select=row;
  }
  combo(id,CB_SETCURSEL,select);
 };
 if(m==WM_INITDIALOG){
  SetWindowTextW(dlg,tr(L"MicFlow · Audio devices",L"MicFlow · オーディオ機器",L"MicFlow · 오디오 장치"));
  SetDlgItemTextW(dlg,210,tr(L"Microphone / channel",L"マイク / チャンネル",L"마이크 / 입력 채널"));
  SetDlgItemTextW(dlg,211,tr(L"Processed output",L"処理後の出力先",L"처리된 소리를 보낼 출력"));
  SetDlgItemTextW(dlg,212,tr(L"Use a virtual cable or headphones to prevent feedback. New routes start muted.",L"ハウリング防止のため仮想ケーブルかヘッドホンを選んでください。新しい接続はミュートで始まります。",L"하울링을 막으려면 가상 케이블이나 헤드폰을 선택하세요. 새 연결은 출력 음소거 상태로 시작합니다."));
  SetDlgItemTextW(dlg,IDOK,tr(L"Connect",L"接続",L"연결"));
  SetDlgItemTextW(dlg,IDCANCEL,tr(L"Cancel",L"キャンセル",L"취소"));
  combo(201,CB_SETDROPPEDWIDTH,700);combo(202,CB_SETDROPPEDWIDTH,700);
  populate(201,inputs,-1);
 }else if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(wp)==IDCANCEL)){EndDialog(dlg,IDCANCEL);return TRUE;}
 else if(m!=WM_COMMAND||(HIWORD(wp)!=CBN_SELCHANGE&&LOWORD(wp)!=IDOK))return FALSE;
 int i=index(201);
 if(m==WM_INITDIALOG||LOWORD(wp)==201){
  if(i>=0)populate(202,outputs,i);else combo(202,CB_RESETCONTENT);
 }
 int j=index(202);
 bool valid=i>=0&&i<int(inputs.size())&&j>=0&&j<int(outputs.size());
 EnableWindow(GetDlgItem(dlg,202),i>=0);
 EnableWindow(GetDlgItem(dlg,IDOK),valid);
 SetDlgItemTextW(dlg,213,i<0?tr(L"Choose an input first.",L"入力を選択してください。",L"먼저 마이크를 선택하세요."):
  !combo(202,CB_GETCOUNT)?tr(L"No compatible output",L"対応する出力なし",L"같은 방식의 출력 장치가 없습니다."):
  inputs[i].api==3?L"ASIO    ·    48 kHz    ·    128 samples    ·    DSP 30.00 ms":L"Windows (WASAPI)    ·    48 kHz    ·    480 samples    ·    DSP 30.00 ms");
 if(m==WM_COMMAND&&LOWORD(wp)==IDOK&&valid){chosen={inputs[i],outputs[j]};EndDialog(dlg,IDOK);}
 return TRUE;
}
