 // Static powder-coated chassis and ribbed encoder caps, sampled once per DPI.
 HBITMAP chassis=nullptr;
 float chassisScale=0;
 void backdrop(Panel& a){
  int w=a.px(W),h=a.px(Ht);
  const bool redraw=!chassis||chassisScale!=zoom;
  if(redraw){
   if(chassis)DeleteObject(chassis);
   BITMAPINFO b{};auto& d=b.bmiHeader;d.biSize=sizeof d;d.biWidth=w;d.biHeight=-h;d.biPlanes=1;d.biBitCount=32;
   void* pixels=nullptr;
   chassis=CreateDIBSection(a.dc,&b,DIB_RGB_COLORS,&pixels,nullptr,0);
   if(!chassis){a.fill(0,0,W,Ht,ivory);return;}
   chassisScale=zoom;
   unsigned seed=15837;
   auto grain=[&](){seed=seed*1664525U+1013904223U;return double(seed>>24)/255.-.5;};
   auto byte=[](double f){return (unsigned)std::clamp(f,0.,255.);};
   for(int j=0;j<h;j++){
    double y=(j+.5)/zoom,streak=grain()*2.1;
    for(int i=0;i<w;i++){
     double x=(i+.5)/zoom;
     double noise=grain()*7+grain()*3+streak;
     double coat=227+noise+5*std::cos(x*.005)-14*y/Ht;
     if(y<2)coat+=22;
     if(y>=Ht-3)coat-=53;
     else if(y>=Ht-5)coat+=16;
     double r=coat,g=coat-3,bl=coat-13;
     if(y>380&&y<494&&(!rack||rows[std::clamp(int((x-20)/143),0,5)])){
      int col=std::clamp(int((x-20)/143),0,5);
      double u=x-center(col),v=y-435;
      double radius=sqrt(u*u+v*v);
      double light=(-.5*u-.86*v)/std::max(radius,.5);
      double shade=std::clamp((55.-std::hypot(u-2,v-6))/17.,0.,1.);
      double mul=1.-.42*shade*shade;
      r*=mul;g*=mul;bl*=mul;
      // Integrate the rim at subpixel positions only when building the
      // cached chassis. The material grain stays fixed for each device pixel.
      double reach=.71/zoom;
      if(radius<43.+reach){
       int samples=radius<28.7-reach?1:(zoom>=2.f?3:5);
       double rr=0,gg=0,bb=0;
       for(int sy=0;sy<samples;sy++)for(int sx=0;sx<samples;sx++){
        double dx=u+((sx+.5)/samples-.5)/zoom;
        double dy=v+((sy+.5)/samples-.5)/zoom;
        double dist=std::sqrt(dx*dx+dy*dy);
        if(dist>=43.){rr+=r;gg+=g;bb+=bl;continue;}
        double m;
        if(dist<28.7){
         double az=std::atan2(dy,dx);
         double shine=std::cos(2*(az-1.07))*dist/29.;
         m=50-.49*dy-.26*dx+shine*4.+std::sin(dist*5)*1.9+noise*.45;
         if(col==0){rr+=165.+m*1.08;gg+=17.+m*.97;bb+=5.+m*.68;continue;}
        }else if(dist>=41.7)m=31.-17*light;
        else if(dist>=40.)m=10.;
        else if(dist>=33.5){
         double rib=std::cos(std::atan2(dy,dx)*64);
         m=dist>=37.5?24.+14*light+rib*(9.+6*light):43.+22*light+rib*(11.+9*light);
        }else if(dist>=32.5)m=35.+29*light;
        else if(dist>=31.)m=17.-6*light;
        else if(dist>=29.8)m=56.+43*light;
        else m=53.+16*light;
        rr+=m;gg+=m+1;bb+=m+1.2;
       }
       double norm=1./(samples*samples);
       r=rr*norm;g=gg*norm;bl=bb*norm;
      }
     }
     ((unsigned*)pixels)[j*w+i]=(byte(r)<<16)|(byte(g)<<8)|byte(bl);
    }
   }
  }
  auto tmp=CreateCompatibleDC(a.dc);auto old=SelectObject(tmp,chassis);
  // Use the window and tray icon resource at this DPI. Cache it with the panel.
  if(redraw){
   const int side=a.px(32),origin=a.px(37)-side/2;
   auto icon=static_cast<HICON>(LoadImageW(self,MAKEINTRESOURCEW(101),IMAGE_ICON,side,side,LR_DEFAULTCOLOR));
   if(icon){
    DrawIconEx(tmp,origin,origin,icon,side,side,0,nullptr,DI_NORMAL);
    DestroyIcon(icon);
   }
  }
  BitBlt(a.dc,0,0,w,h,tmp,0,0,SRCCOPY);
  SelectObject(tmp,old);DeleteDC(tmp);
 }
 void dial(Panel& a,int cx,int cy,int id,bool active){
  using namespace Gdiplus;
  Graphics g(a.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetPixelOffsetMode(PixelOffsetModeHalf);g.ScaleTransform(zoom,zoom);
  Pen heavy(Color(255,42,42,39),2.f),thin(Color(255,81,80,74),1.f);
  for(int n=0;n<=30;n++){
   float angle=(135.f+9.f*n)*.01745329252f;
   float co=std::cos(angle),si=std::sin(angle),len=n%5?3.3f:7.f;
   g.DrawLine(n%5?&thin:&heavy,cx+co*46,cy+si*46,cx+co*(46+len),cy+si*(46+len));
  }
  float angle=(135.f+270.f*float(value(id)))*.01745329252f;
  float co=std::cos(angle),si=std::sin(angle);
  Pen bevel(Color(160,10,9,6),5.5f),index(Color(255,255,248,218),3.6f);
  for(Pen* p:{&bevel,&index})g.DrawLine(p,cx+co*13,cy+si*13,cx+co*37,cy+si*37);
  if(active&&keyboard){Pen mark(Color(255,158,51,20),1.5f);g.DrawEllipse(&mark,cx-56,cy-56,112,112);}
 }
 void button(Panel& a,int x,int y,int width,int height,bool on,bool focus,const wchar_t* name,bool effective=true){
  a.fill(x,y+2,width,height,ivory,4);
  a.fill(x,y,width,height,print,4);
  a.fill(x+2,y+2,width-4,height-4,RGB(91,89,80),2);
  a.fill(x+2,y+(on?3:5),width-4,height-(on?5:8),focus?RGB(67,67,61):RGB(47,48,45),2);
  a.fill(x+10,y+height/2-5,10,10,well,5);
  a.fill(x+11,y+height/2-4,8,8,on?(effective?RGB(255,139,47):RGB(146,122,88)):RGB(94,94,85),4);
  if(on&&effective)a.fill(x+13,y+height/2-3,4,4,RGB(255,221,148),2);
  a.label(x+20,y+(on?1:0),width-22,height,name,!effective?RGB(183,181,168):on?ivory:sub,14,500,1);
 }
