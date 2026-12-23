// DirectWrite renders into the same opaque, pixel-sized surface as the
// console artwork. Only the editor thread owns this surface and its layouts.
using Microsoft::WRL::ComPtr;
struct TextSurface final : IDWriteTextRenderer {
 ComPtr<IDWriteFactory> factory;
 ComPtr<IDWriteGdiInterop> bridge;
 ComPtr<IDWriteRenderingParams> params;
 ComPtr<IDWriteBitmapRenderTarget> target;
 struct Entry {
  std::wstring text;
  int face=0;float size=0;int weight=0,width=0,height=0,align=0;
  ComPtr<IDWriteTextLayout> layout;
 };
 // Stable paint order, bounded even while the user turns a control.
 std::array<Entry,64> slots;
 size_t slot=0;
 int width=0,height=0;
 bool active=false;
 COLORREF colour=0;
 ULONG refs=1;
 TextSurface(){
  if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
             reinterpret_cast<IUnknown**>(factory.GetAddressOf()))))return;
  if(FAILED(factory->GetGdiInterop(bridge.GetAddressOf())))return;
  if(FAILED(factory->CreateRenderingParams(params.GetAddressOf())))return;
  // Reduce RGB fringes on light lettering without overriding an OS preference
  // for grayscale. Keep the display gamma, contrast and subpixel geometry.
  ComPtr<IDWriteRenderingParams> tuned;
  if(SUCCEEDED(factory->CreateCustomRenderingParams(params->GetGamma(),params->GetEnhancedContrast(),
      std::min(.45f,params->GetClearTypeLevel()),params->GetPixelGeometry(),params->GetRenderingMode(),
      tuned.GetAddressOf())))params=tuned;
 }
 HDC begin(HDC dest,int w,int h){
  slot=0;active=false;
  if(!bridge||!params)return nullptr;
  if(!target||width!=w||height!=h){
   target.Reset();
   if(FAILED(bridge->CreateBitmapRenderTarget(dest,w,h,target.GetAddressOf())))return nullptr;
   // Panel already applies the host scale to every coordinate and em size.
   if(FAILED(target->SetPixelsPerDip(1.f))){target.Reset();return nullptr;}
   width=w;height=h;
  }
  HDC dc=target->GetMemoryDC();active=dc!=nullptr;return dc;
 }
 // Draw is synchronous and this renderer is embedded in the view.
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid,void** p)override{
  if(!p)return E_POINTER;
  *p=nullptr;
  if(riid!=__uuidof(IUnknown)&&riid!=__uuidof(IDWriteTextRenderer)&&riid!=__uuidof(IDWritePixelSnapping))return E_NOINTERFACE;
  *p=static_cast<IDWriteTextRenderer*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{return --refs;}
 HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*,BOOL* p)override{*p=FALSE;return S_OK;}
 HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*,DWRITE_MATRIX* m)override{*m={1,0,0,1,0,0};return S_OK;}
 HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*,FLOAT* p)override{*p=1.f;return S_OK;}
 HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*,FLOAT x,FLOAT y,DWRITE_MEASURING_MODE mode,
   const DWRITE_GLYPH_RUN* run,const DWRITE_GLYPH_RUN_DESCRIPTION*,IUnknown*)override{
  return target->DrawGlyphRun(x,y,mode,run,params.Get(),colour,nullptr);
 }
 HRESULT STDMETHODCALLTYPE DrawUnderline(void*,FLOAT,FLOAT,const DWRITE_UNDERLINE*,IUnknown*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*,FLOAT,FLOAT,const DWRITE_STRIKETHROUGH*,IUnknown*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE DrawInlineObject(void*,FLOAT,FLOAT,IDWriteInlineObject*,BOOL,BOOL,IUnknown*)override{return E_NOTIMPL;}
 bool draw(const RECT& r,const std::wstring& msg,COLORREF c,int face,const wchar_t* family,float size,int weight,int align){
  if(!active||slot>=slots.size())return false;
  const int w=r.right-r.left,h=r.bottom-r.top;
  auto& e=slots[slot++];
  if(!e.layout||e.text!=msg||e.face!=face||e.size!=size||e.weight!=weight||e.width!=w||e.height!=h||e.align!=align){
   const wchar_t* locale=face==1?L"ja-JP":face==2?L"ko-KR":L"en-US";
   ComPtr<IDWriteTextLayout> layout;
   ComPtr<IDWriteTextFormat> fmt;
   if(FAILED(factory->CreateTextFormat(family,nullptr,static_cast<DWRITE_FONT_WEIGHT>(weight),
       DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),locale,fmt.GetAddressOf())))return false;
   fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
   fmt->SetTextAlignment(align==1?DWRITE_TEXT_ALIGNMENT_CENTER:align==2?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
   fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
   if(FAILED(factory->CreateTextLayout(msg.data(),UINT32(msg.size()),fmt.Get(),float(w),float(h),layout.GetAddressOf())))return false;
   DWRITE_TEXT_METRICS metrics{};
   if(FAILED(layout->GetMetrics(&metrics)))return false;
   if(metrics.width>w-1.f){
    // Unusually long values or an alternate font on another machine.
    DWRITE_TEXT_RANGE all{0,UINT32(msg.size())};
    if(FAILED(layout->SetFontSize(float(size)*(w-1.f)/metrics.width,all)))return false;
   }
   e={msg,face,size,weight,w,h,align,layout};
  }
  colour=c;
  return SUCCEEDED(e.layout->Draw(nullptr,this,float(r.left),float(r.top)));
 }
};
