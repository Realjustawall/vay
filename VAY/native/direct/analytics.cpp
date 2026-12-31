#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <cstdio>
#include <cstring>
using namespace Gdiplus;
using std::min;using std::max;
struct Part{const char *kind,*id,*title,*data;};
static Part parts[]={/*parts*/};
static constexpr int N=sizeof(parts)/sizeof(Part);
struct Sale{wchar_t name[100],id[518];int day,group,value;};
struct Card{wchar_t label[100];const char* op;};
static Sale sales[N];static int count,groups,cards;
static Card metrics[4];
static wchar_t brand[100],categories[4][35],chart[100],ring[100],ledger[100],query[80];
static int accent;
static void wide(wchar_t* dest,const char* s,int size=100){MultiByteToWideChar(CP_UTF8,0,s,-1,dest,size);}
static void load(){
 for(auto p:parts){
  if(!strcmp(p.kind,"dashboard")){wide(brand,p.title);accent=strtol(p.data+1,nullptr,16);}
  if(!strcmp(p.kind,"trend"))wide(chart,p.title);
  if(!strcmp(p.kind,"donut"))wide(ring,p.title);
  if(!strcmp(p.kind,"ledger"))wide(ledger,p.title);
  if(!strcmp(p.kind,"kpi")){wide(metrics[cards].label,p.title);metrics[cards++].op=p.data;}
  if(!strcmp(p.kind,"sample")){
   auto& s=sales[count++];wide(s.name,p.title);wide(s.id,p.id,518);
   char name[34];sscanf(p.data,"%d|%32[^|]|%d",&s.day,name,&s.value);
   wchar_t cat[35];wide(cat,name,35);
   while(s.group<groups&&wcscmp(categories[s.group],cat))s.group++;
   if(s.group==groups)wcscpy(categories[groups++],cat);
  }
 }
}
static int days=14,selected=-1,order=0,shown[N],rows,total,peak,buckets[30],mix[4],pulses;
static bool reverseSort=false,dark=false,compact=false,live=false,tableOnly=false,settings=false,activity=false,search=false;
static int scroll,limit,hover,focus,pressed;
static void derive(){
 rows=total=peak=0;memset(buckets,0,sizeof buckets);memset(mix,0,sizeof mix);
 for(int i=0;i<count;i++){
  auto& s=sales[i];
  if(s.day>=days)continue;
  if(*query&&!wcsstr(s.id,query)&&FindStringOrdinal(FIND_FROMSTART,s.name,-1,query,-1,TRUE)<0&&FindStringOrdinal(FIND_FROMSTART,categories[s.group],-1,query,-1,TRUE)<0)continue;
  mix[s.group]+=s.value;
  if(selected>=0&&selected!=s.group)continue;
  shown[rows++]=i;total+=s.value;peak=max(peak,s.value);buckets[s.day]+=s.value;
 }
 std::sort(shown,shown+rows,[](int x,int y){
  auto&a=sales[x];auto&b=sales[y];
  int c=order==1?_wcsicmp(a.name,b.name):order==2?a.value-b.value:a.day-b.day;
  return c?(reverseSort?c>0:c<0):x<y;
 });
}
static void pulse(){
 for(int i=0;i<count;i++)if(!sales[i].day){
  sales[i].value=(sales[i].value+17)%1000000;pulses++;break;
 }
 derive();
}
static Bitmap* buf;
static int W,H,ink,muted,paper,panel,line,tint,mainColor;
static int colors[4];
static float reveal=1;
/*paint*/
static const wchar_t* num(int v,bool money=true){
 static wchar_t buf[12][48];static int k;auto p=buf[++k%12];wchar_t tmp[32];swprintf(tmp,32,L"%d",v);
 int j=0;if(money)p[j++]='$';
 for(int i=0,n=wcslen(tmp);i<n;i++){if(i&&(n-i)%3==0)p[j++]=',';p[j++]=tmp[i];}
 p[j]=0;return p;
}
struct Hit{int id,x,y,w,h;};
static Hit hits[64];static int nh;
enum {Menu=1,Overview,Table,Theme,Live,Settings,Search,Week,Fortnight,Month,Activity,SortDate,SortName,SortValue,Cat=20};
static void hit(int id,int x,int y,int w,int h){
 if(nh<64&&y+h>0&&y<H)hits[nh++]={id,x,y,w,h};
 if(focus==id){Pen p(rgb(mainColor),2);g->DrawRectangle(&p,x+1,y+1,w-2,h-2);}
}
static int at(int x,int y){
 for(int i=nh-1;i>=0;i--){auto r=hits[i];if(x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h)return r.id;}
 return 0;
}
static void icon(int x,int y,int code,int c){
 Font font(L"Segoe MDL2 Assets",16.f,FontStyleRegular,UnitPixel);
 wchar_t glyph[]={wchar_t(code),0};SolidBrush b(rgb(c));
 g->DrawString(glyph,1,&font,PointF(REAL(x),REAL(y)),&b);
}
static void button(int id,const wchar_t* label,int x,int y,int w,bool active=false,int h=36){
 box(x,y,w,h,9,active?tint:hover==id?line:panel);
 int fg=active?mainColor:ink;
 if(w==176&&(id==Overview||id==Table||id==Activity||id==Settings)){
  icon(x+10,y+13,id==Overview?0xe80f:id==Table?0xea37:id==Activity?0xe7ed:0xe713,fg);
  text(label,x+42,y,w-45,h,14,fg,true);
 }else if(id==Menu&&w==36)icon(x+7,y+10,0xe700,fg);
 else text(label,x+3,y,w-6,h,13,fg,true,1);
 hit(id,x,y,w,h);
}
static void card(int x,int y,int w,int h){
 box(x,y+2,w,h,16,line);box(x,y,w,h,16,panel);
}
static void trend(int x,int y,int w){
 card(x,y,w,290);text(chart,x+20,y+12,w-40,32,17,ink,true);
 int top=1;for(int i=0;i<days;i++)top=max(top,buckets[i]);
 top=((top+499)/500)*500;
 int left=x+74,right=x+w-26,base=y+246;
 for(int i=0;i<=4;i++){
  int yy=base-i*44;
  box(left,yy,right-left,1,0,line);text(num(top*i/4),x+4,yy-10,62,20,11,muted,false,2);
 }
 PointF pts[32];
 for(int i=0;i<days;i++){
  pts[i]=PointF(float(left)+(right-left)*i/float(days-1),base-176.f*reveal*buckets[days-1-i]/top);
  if(i==0||i==days-1||(w>430&&i==days/2)){
   wchar_t t[20];swprintf(t,20,L"-%dd",days-i-1);
   text(i==days-1?L"Today":t,int(pts[i].X)-24,base+7,48,24,11,muted,false,1);
  }
 }
 pts[days]=PointF(float(right),float(base));pts[days+1]=PointF(float(left),float(base));
 LinearGradientBrush fill(Point(left,y+65),Point(left,base),rgb(mainColor,92),rgb(mainColor,3));
 g->FillPolygon(&fill,pts,days+2);Pen stroke(rgb(mainColor),3);stroke.SetLineJoin(LineJoinRound);g->DrawLines(&stroke,pts,days);
 SolidBrush tip(rgb(mainColor));g->FillEllipse(&tip,right-4,int(pts[days-1].Y)-4,8,8);
}
static int cx,cy;
static void donut(int x,int y,int w){
 card(x,y,w,290);text(ring,x+20,y+12,w-40,32,17,ink,true);
 cx=x+w/2;cy=y+119;int sum=0;for(int v:mix)sum+=v;
 Pen track(rgb(line),17);g->DrawEllipse(&track,cx-53,cy-53,106,106);
 float start=-90;
 for(int i=0;i<groups;i++){
  float arc=sum?360.f*mix[i]/sum:0;
  Pen p(rgb(colors[i],selected<0||selected==i?255:80),selected==i?21.f:17.f);
  if(arc>0)g->DrawArc(&p,REAL(cx-53),REAL(cy-53),106.f,106.f,start,arc*reveal-min(2.f,arc*reveal*.1f));
  start+=arc;
  int yy=y+190+i*23;
  if(hover==Cat+i||selected==i)box(x+10,yy,w-20,23,6,tint);
  box(x+20,yy+8,8,8,4,colors[i]);text(categories[i],x+36,yy,w-115,23,13,ink);
  wchar_t pc[18];swprintf(pc,18,L"%.1f%%",sum?100.*mix[i]/sum:0.);
  text(pc,x+w-78,yy,58,23,13,ink,true,2);hit(Cat+i,x+10,yy,w-20,23);
 }
 text(num(total),cx-46,cy-21,92,26,15,ink,true,1);text(L"Revenue",cx-45,cy+4,90,18,11,muted,false,1);
}
static int rail;
static void paint(Graphics& graphics){
 g=&graphics;nh=0;cx=cy=-500;
 g->SetSmoothingMode(SmoothingModeAntiAlias);g->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 ink=dark?0xf1f3ff:0x192039;muted=dark?0xa9b1c7:0x626c83;paper=dark?0x10131c:0xf4f6fb;
 panel=dark?0x1b2030:0xffffff;line=dark?0x30374b:0xe5e9f3;tint=dark?0x302d51:0xeeeaff;
 mainColor=dark?0xb3a4ff:accent;colors[0]=mainColor;colors[1]=0x18b59e;colors[2]=0xf3ac49;colors[3]=0xe16e88;
 g->Clear(rgb(paper));
 rail=W>=980&&!compact?208:0;
 int pad=W<600?14:30,x=rail+pad,w=W-x-pad,y=22-scroll;
 if(rail){
  box(0,0,rail,H,0,panel);box(rail-1,0,1,H,0,line);
  box(20,22,34,34,10,accent);wchar_t mark[]={brand[0],0};text(mark,20,22,34,34,20,0xffffff,true,1);
  text(brand,63,20,134,38,20,ink,true);
  text(L"WORKSPACE",24,95,165,22,11,muted,true);
  button(Overview,L"Overview",16,130,176,!tableOnly,43);
  button(Table,L"Transactions",16,177,176,tableOnly,43);
  button(Activity,L"Notifications",16,224,176,activity,43);
  button(Settings,L"Settings",16,271,176,settings,43);
  text(L"Sample workspace",24,H-56,166,32,13,muted);
 }
 button(Menu,rail?L"\u2261":W>=980?L"\u2261":tableOnly?L"Overview":L"Table",x,y,W>=980?36:76);
 int sx=x+(W>=980?46:82),sw=min(345,x+w-sx-91);
 box(sx,y,sw,36,9,panel);
 icon(sx+8,y+10,0xe721,muted);
 text(*query?query:search?L"Type to filter...":L"Search transactions",sx+34,y,sw-40,36,13,*query?ink:muted);
 hit(Search,sx,y,sw,36);
 button(Theme,dark?L"Light":L"Dark",x+w-78,y,78);
 y+=59;
 text(tableOnly?ledger:L"Overview",x,y,w,40,29,ink,true);
 text(live?L"Sample data   /   Live simulation":L"Sample data   /   USD",x,y+40,w,24,13,muted);
 int dy=y+(w<680?74:12),dx=w<680?x:x+w-284;
 button(Week,L"7D",dx,dy,51,days==7);button(Fortnight,L"14D",dx+55,dy,51,days==14);
 button(Month,L"30D",dx+110,dy,51,days==30);
 button(Live,live?L"Pause feed":L"Start feed",dx+168,dy,112,live);
 y+=w<680?128:85;
 if(!rail){
  button(Activity,L"Notifications",x,y,125,activity);button(Settings,L"Settings",x+132,y,100,settings);
  if(W>=980)button(Table,tableOnly?L"Overview":L"Transactions",x+240,y,120,tableOnly);
  y+=50;
 }
 if(settings||activity){
  card(x,y,w,58);
  if(settings){text(L"Appearance",x+16,y,w-115,58,14,ink,true);button(32,dark?L"Light":L"Dark",x+w-94,y+11,78);}
  else{wchar_t msg[120];swprintf(msg,120,L"%d records loaded   /   %d feed updates",count,pulses);text(msg,x+14,y,w-28,58,13,ink);}
  y+=74;
 }
 if(selected>=0){button(33,L"Clear channel filter  \u00d7",x,y,190,true);y+=50;}
 if(!tableOnly){
  int cols=min(cards,w>=815?4:w>=330?2:1),cw=(w-14*(cols-1))/cols;
  for(int i=0;i<cards;i++){
   int a=x+i%cols*(cw+14),b=y+i/cols*126;
   card(a,b,cw,110);box(a+18,b+21,9,9,5,colors[i]);
   text(metrics[i].label,a+35,b+10,cw-45,30,13,muted,true);
   auto op=metrics[i].op;bool qty=!strcmp(op,"count");
   int v=qty?rows:!strcmp(op,"max")?peak:!strcmp(op,"average")?(rows?(total+rows/2)/rows:0):total;
   text(num(v,!qty),a+17,b+42,cw-28,48,cw<210?21:27,ink,true);
  }
  y+=(cards+cols-1)/cols*126;
  bool split=w>=735&&*chart&&*ring;int rw=max(270,w/3);
  if(*chart){trend(x,y,split?w-rw-16:w);if(!split)y+=306;}
  if(*ring){donut(split?x+w-rw:x,y,split?rw:w);y+=306;}
 }
 int th=105+max(1,rows)*49;
 card(x,y,w,th);text(ledger,x+18,y+8,w-112,38,17,ink,true);
 text(num(rows,false),x+w-82,y+8,62,38,14,muted,true,2);
 int date=x+w-(w>510?234:163),amount=x+w-94,channel=x+w/2-34;
 int nw=(w>710?channel:date)-x-25;
 box(x+2,y+52,w-4,36,0,paper);
 auto head=[&](int id,const wchar_t* name,int left,int width){
  wchar_t label[40];swprintf(label,40,L"%ls%ls",name,order==id-SortDate?(reverseSort?L"  \u2193":L"  \u2191"):L"");
  text(label,left,y+52,width,36,12,hover==id?mainColor:muted,true,id==SortValue?2:0);hit(id,left,y+52,width,36);
 };
 head(SortName,L"Customer",x+18,nw);head(SortDate,L"Age",date,amount-date);head(SortValue,L"Amount",amount,76);
 if(w>710)text(L"Channel",channel,y+52,date-channel,36,12,muted,true);
 if(!rows)text(L"No matching transactions",x+18,y+91,w-36,48,14,muted);
 for(int i=max(0,(-y-135)/49);i<rows;i++){
  int b=y+89+i*49;if(b>H)break;auto& s=sales[shown[i]];
  text(s.name,x+18,b,nw,47,14,ink,true);
  if(w>710){box(channel,b+20,8,8,4,colors[s.group]);text(categories[s.group],channel+15,b,date-channel-21,47,13,muted);}
  wchar_t age[20];swprintf(age,20,L"%dd",s.day);text(s.day?age:L"Today",date,b,amount-date,47,13,muted);
  text(num(s.value),amount,b,76,47,14,ink,true,2);box(x+18,b+47,w-36,1,0,line);
 }
 limit=max(0,y+scroll+th+25-H);
 if(limit)box(W-6,scroll*H/(H+limit),4,max(10,H*H/(H+limit)),2,line);
}
static int target(int x,int y){
 int dx=x-cx,dy=y-cy,r=dx*dx+dy*dy;
 if(r>=42*42&&r<=65*65){
  double angle=fmod(atan2(dy,dx)*180/3.14159265359+450,360);int sum=0;for(int v:mix)sum+=v;
  for(int i=0;sum&&i<groups;i++){angle-=360.*mix[i]/sum;if(angle<0)return Cat+i;}
 }
 return at(x,y);
}
static DWORD began;
static void action(int id){
 search=id==Search;focus=id;
 if(id==Menu){if(W>=980)compact=!compact;else tableOnly=!tableOnly;}
 if(id==Table)tableOnly=rail?true:!tableOnly;
 if(id==Overview)tableOnly=false;
 if(id==Theme||id==32)dark=!dark;
 if(id==Settings){settings=!settings;activity=false;}
 if(id==Activity){activity=!activity;settings=false;}
 if(id==Live)live=!live;
 if(id>=Week&&id<=Month)days=id==Week?7:id==Month?30:14;
 if(id==33)selected=-1;
 if(id>=Cat&&id<Cat+groups)selected=selected==id-Cat?-1:id-Cat;
 if(id>=SortDate&&id<=SortValue){reverseSort=order==id-SortDate?!reverseSort:false;order=id-SortDate;}
 else if(id!=Theme&&id!=Search)scroll=0;
 derive();
}
static void refresh(HWND h,bool animate=false){
 if(animate){began=GetTickCount();reveal=0;SetTimer(h,1,16,nullptr);}
 InvalidateRect(h,nullptr,FALSE);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM a,LPARAM b){
 int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={355,420};return 0;
 case WM_SIZE:if(a!=SIZE_MINIMIZED){W=LOWORD(b);H=HIWORD(b);scroll=0;refresh(h);}return 0;
 case WM_PAINT:{
  PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);
  if(W&&H){
   
   if(!buf||buf->GetWidth()!=unsigned(W)||buf->GetHeight()!=unsigned(H)){delete buf;buf=new Bitmap(W,H,PixelFormat32bppPARGB);}
   {Graphics gfx(buf);paint(gfx);}
   Graphics screen(dc);screen.DrawImage(buf,0,0);
  }
  EndPaint(h,&ps);return 0;
 }
 case WM_TIMER:
  if(a==1){float t=min(1.f,(GetTickCount()-began)/240.f);reveal=1-(1-t)*(1-t)*(1-t);if(t>=1)KillTimer(h,1);}
  if(a==2&&live)pulse();
  if(!IsIconic(h))refresh(h);return 0;
 case WM_MOUSEMOVE:{int id=target(x,y);if(hover!=id){hover=id;refresh(h);}SetCursor(LoadCursor(nullptr,id==Search?IDC_IBEAM:id?IDC_HAND:IDC_ARROW));return 0;}
 case WM_MOUSEWHEEL:scroll=max(0,min(limit,scroll-GET_WHEEL_DELTA_WPARAM(a)*2/3));refresh(h);return 0;
 case WM_LBUTTONDOWN:pressed=target(x,y);SetCapture(h);return 0;
 case WM_LBUTTONUP:{
  int id=target(x,y);bool same=pressed==id;pressed=0;ReleaseCapture();if(!same)return 0;
  action(id);if(id==Live){if(live)SetTimer(h,2,3000,nullptr);else KillTimer(h,2);}
  refresh(h,id>=Week&&id<=Month||id>=Cat);return 0;
 }
 case WM_CAPTURECHANGED:pressed=0;return 0;
 case WM_KEYDOWN:
  if(a==VK_TAB&&nh){
   int k=0;while(k<nh&&hits[k].id!=focus)k++;
   focus=hits[k==nh?0:(k+nh+(GetKeyState(VK_SHIFT)<0?-1:1))%nh].id;
   search=focus==Search;
  }else if(a==VK_RETURN&&focus){action(focus);if(focus==Live){if(live)SetTimer(h,2,3000,nullptr);else KillTimer(h,2);}}
  else if(a==VK_ESCAPE){query[0]=0;search=false;focus=0;selected=-1;derive();}
  else if(a==VK_NEXT||a==VK_PRIOR)scroll=max(0,min(limit,scroll+(a==VK_NEXT?1:-1)*H*3/4));
  else if(a=='F'&&GetKeyState(VK_CONTROL)<0){focus=Search;search=true;scroll=0;}
  refresh(h);return 0;
 case WM_CHAR:if(search){
  int n=wcslen(query);if(a==8&&n)query[n-1]=0;else if(a>=32&&n<78){query[n]=wchar_t(a);query[n+1]=0;}
  scroll=0;derive();refresh(h);
 }return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,a,b);
}
static int proof(bool save){
 CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
 for(int i=0;i<3;i++){
  W=i==2?390:1440;H=i==2?1650:975;dark=i==1;
  Bitmap bitmap(W,H,PixelFormat32bppPARGB);
  DWORD start=GetTickCount();
  for(int j=0;j<8;j++){Graphics gfx(&bitmap);paint(gfx);}
  printf("%dx%d dark=%d 8 paints=%lu ms, %d hits\n",W,H,dark,GetTickCount()-start,nh);
  if(!nh)return 1;
  for(int j=0;j<nh;j++){
   auto a=hits[j];if(a.x<0||a.x+a.w>W||a.w<=0||a.h<=0)return 7;
   if(target(a.x+a.w/2,a.y+a.h/2)!=a.id)return 8;
  }
  if(save&&bitmap.Save(i==2?L"narrow.png":i?L"dark.png":L"light.png",&png,nullptr)!=Ok)return 2;
 }
 action(Month);if(rows!=count)return 3;
 action(SortValue);for(int i=1;i<rows;i++)if(sales[shown[i]].value<sales[shown[i-1]].value)return 4;
 action(Cat);for(int i=0;i<rows;i++)if(sales[shown[i]].group!=0)return 5;
 action(Cat);if(rows!=count)return 6;
 action(Week);for(int i=0;i<rows;i++)if(sales[shown[i]].day>=7)return 9;
 action(Month);action(SortValue);
 for(int i=1;i<rows;i++)if(sales[shown[i]].value>sales[shown[i-1]].value)return 10;
 wcsncpy(query,sales[0].name,78);query[78]=0;derive();if(!rows)return 11;
 query[0]=0;derive();
 printf("Verified %d records, %d channels, total %d\n",rows,groups,total);return 0;
}
int main(int argc,char**argv){
 SetProcessDPIAware();ULONG_PTR token;GdiplusStartupInput input;if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
 load();derive();
 if(argc==2&&(!strcmp(argv[1],"--smoke")||!strcmp(argv[1],"--snapshot")))return proof(!strcmp(argv[1],"--snapshot"));
 WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandle(nullptr);wc.lpszClassName=L"VayAnalytics";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 if(!RegisterClassW(&wc))return 2;
 HWND h=CreateWindowW(wc.lpszClassName,brand,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1320,890,nullptr,nullptr,wc.hInstance,nullptr);
 if(!h)return 3;ShowWindow(h,SW_SHOW);refresh(h,true);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 delete buf;GdiplusShutdown(token);return 0;
}
