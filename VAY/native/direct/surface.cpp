#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>
using namespace Gdiplus;using std::min;using std::max;
struct Style{int bg,fg,px,radius,pad,gap,end,stroke,width,alpha,ms,custom,minH,shadow,angle,align,weight,corners,r[4];};
struct Node{
 int parent,owner,style,state;const char *kind,*id,*label,*action;
 int bound,begin,length;
 int first,last,next,x,y,w,h,fieldStart,fieldEnd;
 bool is(const char* k)const{return !strcmp(k,kind);}
};
/*numeric*/
struct Cell{
 int owner;const char *name,*type,*initial;
 int index,value,len;int* items;char* str;
 void set(const char* v){
  if(!strcmp(type,"text"))strcpy(str,v);
  else if(!strcmp(type,"int[]")){
   len=0;
   while(v&&*v&&len<64){items[len++]=atoi(v);v=strchr(v,',');if(v)++v;}
  }else value=!strcmp(type,"bool")?!strcmp(v,"true"):atoi(v);
 }
 void assign(const Cell& src){
  if(this==&src)return;
  value=src.value;len=src.len;
  if(items)memcpy(items,src.items,size_t(len)*sizeof(int));
  if(str)strcpy(str,src.str);
 }
};
struct Command{int to,from;const char *verb,*arg;};
/*tree*/
static int duration=180;
static void dispatch(Node& n){
 for(int i=n.begin;i<n.begin+n.length;i++){
  auto& cmd=commands[i];auto& c=cells[cmd.to];auto v=cmd.verb;
  if(!strcmp(v,"set")){if(cmd.from<0)c.set(cmd.arg);else c.assign(cells[cmd.from]);continue;}
  int x=cmd.from<0?atoi(cmd.arg):cells[cmd.from].value;
  if(!strcmp(v,"add"))c.value=max(-99999,min(99999,c.value+x));
  if(!strcmp(v,"flip"))c.value=!c.value;
  if(!strcmp(v,"push")&&c.len<64)c.items[c.len++]=x;
  if(!strcmp(v,"pop")&&c.len)c.len--;
  if(!strcmp(v,"reverse"))std::reverse(c.items,c.items+c.len);
 }
}
static void boundText(Node& n,const char* p,const char* end,char* out){
 auto sep=(const char*)memchr(p,':',end-p);
 const auto& owner=nodes[n.owner];
 for(int i=owner.fieldStart;i<owner.fieldEnd;i++)if(auto& c=cells[i];strlen(c.name)==size_t((sep?sep:end)-p)&&!memcmp(p,c.name,strlen(c.name))){
  if(sep){
   sprintf(out,"%d",sep[1]=='s'?sumBounded(c.items,c.len):c.len);
  }else if(!strcmp(c.type,"text"))strcpy(out,c.str);
  else if(!strcmp(c.type,"bool"))strcpy(out,c.value?"true":"false");
  else if(!strcmp(c.type,"int[]")){
   char* cursor=out;
   for(int j=0;j<c.len;j++)cursor+=sprintf(cursor,"%s%d",j?",":"",c.items[j]);
  }else sprintf(out,"%d",c.value);
  return;
 }
}
static constexpr int N=sizeof(nodes)/sizeof(Node),T=sizeof(palettes)/sizeof(*palettes);
static int W,H,theme,modal,hover,focus,pressed,scroll,limit;
static int old[32],hits[N],nh,animated=-1;
static DWORD start;
static float progress=1;
static Bitmap* buffer;
/*paint*/
static int blend(int a,int b,float t){
 int c=0;for(int i=0;i<24;i+=8)c|=int(((a>>i)&255)*(1-t)+((b>>i)&255)*t+.5f)<<i;return c;
}
static int color(int token){return blend(old[token],palettes[theme][token],progress);}
struct Field{char key[41],value[513];};
static Field fields[128];static int nf;static const wchar_t* file;
static bool reload(){
 if(!file)return true;
 FILE* f=_wfopen(file,L"rb");if(!f)return false;
 char data[65537];size_t n=fread(data,1,sizeof data,f);bool bad=ferror(f);fclose(f);
 if(bad||n>=sizeof data||memchr(data,0,n)||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data,int(n),nullptr,0))return false;
 data[n]=0;Field pending[128];int k=0;
 char* p=data;if(n>=3&&!memcmp(p,"\xef\xbb\xbf",3))p+=3;
 while(*p){
  char* end=strchr(p,'\n');if(end)*end=0;
  int len=strlen(p);if(len&&p[len-1]=='\r')p[len-1]=0;
  if(*p){
   char* eq=strchr(p,'=');
   if(!eq||eq==p||eq-p>40||strlen(eq+1)>512||k>=128)return false;
   *eq=0;for(int j=0;j<k;j++)if(!strcmp(p,pending[j].key))return false;
   strcpy(pending[k].key,p);strcpy(pending[k++].value,eq+1);
  }
  if(!end)break;p=end+1;
 }
 memcpy(fields,pending,k*sizeof(Field));nf=k;return true;
}
static void caption(Node& n,wchar_t* out){
 char result[2049]={};size_t used=0;
 for(auto p=n.label;*p&&used<2048;){
  const char* end=*p=='{'?strchr(p,'}'):nullptr;
  if(!end){result[used++]=*p++;continue;}
  char value[513]={};
  if(p[1]=='@')boundText(n,p+2,end,value);
  else if(!strncmp(p,"{state}",7))sprintf(value,"%d",nodes[n.owner].state);
  else if(!strncmp(p,"{data:",6)){
   const char* sep=(const char*)memchr(p+6,'|',end-p-6);
   if(sep)memcpy(value,sep+1,end-sep-1);else strcpy(value,"--");
   for(int j=0;j<nf;j++)if(size_t((sep?sep:end)-p-6)==strlen(fields[j].key)&&!memcmp(fields[j].key,p+6,(sep?sep:end)-p-6))strcpy(value,fields[j].value);
  }else{result[used++]=*p++;continue;}
  size_t bytes=strlen(value);if(used+bytes>2048)break;
  memcpy(result+used,value,bytes);used+=bytes;p=end+1;
 }
 MultiByteToWideChar(CP_UTF8,0,result,-1,out,2049);
}
static bool visible(int i){
 auto& n=nodes[i];return (!n.is("when")||cells[n.bound].value)&&!n.is("overlay")&&(!n.is("show")||nodes[n.owner].state!=0);
}
static int lastClick,priorOwner=-1,priorValue;
static bool audit=false;
static int warnings;
static bool blocked(Node& n){return !strcmp(n.action,"disabled")||!strcmp(n.action,"busy");}
static Style resolved(Node& n){
 Style s=styles[n.style];
 if(automatic&&W<640){
  if(n.style==role_page)s.pad=16+density*4;
  if(n.style==role_card||n.style==role_dialog)s.pad=18+density*4;
  if(n.style==role_title)s.px=28;
  if(n.style==role_columns)s.gap=14+density*2;
 }
 return s;
}
static bool strong(Node& n){return n.is("button")||n.style==role_heading||n.style==role_title;}
static void typography(Node& n,const wchar_t* value,int x,int y,int w,int h,int px,int fg,int& measuredW,int& measuredH,bool paint){
 bool btn=n.is("button"),edit=n.is("edit");
 auto style=styles[n.style];
 bool heavy=style.weight?style.weight==3:n.style==role_title;
 bool semi=style.weight?style.weight==2:strong(n);
 Font f(semi&&!heavy?L"Segoe UI Semibold":L"Segoe UI",float(px),heavy?FontStyleBold:FontStyleRegular,UnitPixel);
 Font fallback(L"Segoe UI",float(px),strong(n)?FontStyleBold:FontStyleRegular,UnitPixel);
 Font* font=f.GetLastStatus()==Ok?&f:&fallback;
 StringFormat fmt;
 if(btn||edit)fmt.SetFormatFlags(StringFormatFlagsNoWrap);
 fmt.SetTrimming(StringTrimmingEllipsisCharacter);
 fmt.SetAlignment(style.align?StringAlignment(style.align-1):btn?StringAlignmentCenter:StringAlignmentNear);
 fmt.SetLineAlignment(StringAlignmentCenter);
 RectF bounds;
 if(!paint){
  g->MeasureString(value,-1,font,RectF(0,0,float(max(1,w)),8192),&fmt,&bounds);
  measuredW=int(ceil(bounds.Width));measuredH=int(ceil(bounds.Height));return;
 }
 SolidBrush b(rgb(fg));g->DrawString(value,-1,font,RectF(float(x),float(y),float(max(w,1)),float(h)),&fmt,&b);
}
static double luminance(int c){
 auto linear=[](int v){double x=(v&255)/255.;return x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);};
 return .2126*linear(c>>16)+.7152*linear(c>>8)+.0722*linear(c);
}
static void warn(Node& n,const char* code){
 warnings++;printf("warning %s node=%s width=%d theme=%d\n",code,n.id,W,theme);
}
static void rounded(GraphicsPath& path,int x,int y,int w,int h,int radius){
 int d=min(min(w,h),2*radius);
 if(!d){path.AddRectangle(Rect(x,y,w,h));return;}
 path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);
 path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
}
static int minimumWidth(int i){
 auto& n=nodes[i];auto s=resolved(n);
 int need=64;
 if(n.is("button")||n.is("label")){
  wchar_t value[2049]={};caption(n,value);
  if(automatic){int h;typography(n,value,0,0,8192,0,s.px,0,need,h,false);need=min(420,need+4);}
  else need=min(420,int(wcslen(value))*(s.px*3/5+1));
 }else for(int j=n.first;j;j=nodes[j].next)if(visible(j))need=max(need,minimumWidth(j));
 return need+2*s.pad;
}
static int layout(int i,int x,int y,int w);
static int measureNode(int i,int x,int y,int w){
 auto& n=nodes[i];auto s=resolved(n);n.x=x;n.y=y;n.w=w;
 if(n.is("vector"))return n.h=s.minH?s.minH:96;
 if(automatic&&n.is("label")){
  int mw,mh;wchar_t value[2049]={};caption(n,value);
  typography(n,value,0,0,w-2*s.pad,0,s.px,0,mw,mh,false);
  return n.h=max(mh+2,s.px*3/2)+2*s.pad;
 }
 if(n.is("edit")||(automatic&&n.is("button")))return n.h=max(40+4*density,s.px*3/2+2*s.pad);
 if(n.is("label")||n.is("button"))return n.h=max(n.is("button")?36:0,s.px*3/2+2*s.pad);
 if(n.is("each"))return n.h=cells[n.bound].len*(s.px*3/2+s.gap)+2*s.pad;
 if(n.is("meter"))return n.h=max(6,s.px);
 s.pad=min(s.pad,(w-1)/2);
 int inner=max(1,w-2*s.pad),cols=1,num=0;
 for(int j=n.first;j;j=nodes[j].next)if(visible(j))num++;
 if(n.is("row")&&num&&inner>=(96+s.gap)*num-s.gap){
  int weights[16],k=0,sum=0;
  auto p=n.label;
  for(int j=n.first;j;j=nodes[j].next){
   int v=atoi(p);if(visible(j)){weights[k++]=v;sum+=v;}
   p=strchr(p,',');if(p)++p;
  }
  bool fit=true;k=0;
  for(int j=n.first;j;j=nodes[j].next)if(visible(j)){
   if((inner-s.gap*(num-1))*weights[k++]/sum<minimumWidth(j))fit=false;
  }
  if(fit){
  int left=x+s.pad,remain=inner-s.gap*(num-1),high=0;k=0;
  for(int j=n.first;j;j=nodes[j].next)if(visible(j)){
   int weight=weights[k++],cw=max(1,remain*weight/sum);
   high=max(high,layout(j,left,y+s.pad,cw));left+=cw+s.gap;remain-=cw;sum-=weight;
  }
  return n.h=high+2*s.pad;
  }
 }
 if(n.is("grid"))cols=max(1,min(num,(inner+s.gap)/(atoi(n.label)+s.gap)));
 int previous=-1;
 int cw=(inner+s.gap)/cols-s.gap,row=0,col=0,cy=y+s.pad;
 for(int j=n.first;j;j=nodes[j].next)if(visible(j)){
  if(col==cols){
   int gap=s.gap;
   if(automatic&&cols==1&&previous>=0){
    if(nodes[previous].style==role_title||nodes[previous].style==role_heading)gap=4;
    if(nodes[j].style==role_columns)gap=24+density*4;
   }
   cy+=row+gap;col=row=0;
  }
  row=max(row,layout(j,x+s.pad+col*(cw+s.gap),cy,cw));col++;previous=j;
 }
 return n.h=cy-y+row+s.pad;
}
static int layout(int i,int x,int y,int w){
 int measured=measureNode(i,x,y,w);
 return nodes[i].h=max(measured,styles[nodes[i].style].minH);
}
static void outline(GraphicsPath& path,int x,int y,int w,int h,const Style& s){
 if(!s.corners){rounded(path,x,y,w,h,s.radius);return;}
 for(int j=0;j<4;j++){
  int d=min(min(w,h),2*s.r[j]);
  int a=x+((j==1||j==2)?w-d:0),b=y+(j>1?h-d:0);
  if(d)path.AddArc(a,b,d,d,180+j*90,90);
  else path.AddLine(a,b,a,b);
 }
 path.CloseFigure();
}
static void vectorPath(const char* src,int x,int y,int w,int h,Style s,int fg){
 GraphicsPath path;PointF cur;
 float pad=float(s.pad)+s.width*.5f;
 float sx=max(0.f,w-2*pad)/1000.f,sy=max(0.f,h-2*pad)/1000.f;
 while(*src){
  char op=*src++;PointF pt[3];
  for(int i=0;i<(op=='C'?3:op=='Z'?0:1);i++){
   char* tail;long a=strtol(src+1,&tail,10),b=strtol(tail+1,&tail,10);src=tail;
   pt[i]=PointF(x+pad+a*sx,y+pad+b*sy);
  }
  if(op=='M'){path.StartFigure();cur=pt[0];}
  if(op=='L'){path.AddLine(cur,pt[0]);cur=pt[0];}
  if(op=='C'){path.AddBezier(cur,pt[0],pt[1],pt[2]);cur=pt[2];}
  if(op=='Z')path.CloseFigure();
  if(*src==';')src++;
 }
 if(s.width){
  Pen pen(rgb(fg),float(s.width));pen.SetLineJoin(LineJoinRound);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g->DrawPath(&pen,&path);
 }else{SolidBrush brush(rgb(fg));g->FillPath(&brush,&path);}
}
static void draw(int i,int dy){
 auto& n=nodes[i];int x=n.x,y=n.y+dy,w=n.w,h=n.h;
 if(!audit&&(y+h<=0||y>=H||w<1))return;
 auto s=resolved(n);bool btn=n.is("button"),edit=n.is("edit");
 int bg=s.bg<0?-1:color(s.bg),fg=color(s.fg);
 if(btn&&!blocked(n)){
  if(hover==i)bg=blend(bg<0?color(paper):bg,fg,.08f);
  if(pressed==i)bg=blend(bg<0?color(paper):bg,fg,.18f);
  if(lastClick==i&&progress<1)bg=blend(bg<0?color(paper):bg,fg,.14f*(1-progress));
 }
 if(blocked(n)){bg=automatic?color(7):color(paper);fg=automatic?color(14):color(ink);}
 if(s.shadow){
  for(int k=s.shadow;k>0;k--){
   GraphicsPath shade;outline(shade,x-k,y+2,w+2*k,h+k,s);
   SolidBrush brush(rgb(0x101528,6));g->FillPath(&brush,&shade);
  }
 }
 if(automatic&&(n.style==role_card||n.style==role_dialog)){
  for(int k=3;k>=1;k--){
   GraphicsPath shadow;rounded(shadow,x-k,y+2,w+2*k,h+k,s.radius+k);
   SolidBrush shade(rgb(0x121931,4+k));g->FillPath(&shade,&shadow);
  }
 }
 if(s.custom){
  GraphicsPath path;outline(path,x,y,w,h,s);
  if(bg>=0){
   if(s.end&&s.angle){LinearGradientBrush brush(Rect(x,y,w,h),rgb(bg,s.alpha),rgb(color(s.end-1),s.alpha),float(s.angle-1));g->FillPath(&brush,&path);}
   else if(s.end){LinearGradientBrush brush(Point(x,y),Point(x+w,y+h),rgb(bg,s.alpha),rgb(color(s.end-1),s.alpha));g->FillPath(&brush,&path);}
   else{SolidBrush brush(rgb(bg,s.alpha));g->FillPath(&brush,&path);}
  }
  if(s.stroke&&s.width){Pen line(rgb(color(s.stroke-1)),float(s.width));line.SetAlignment(PenAlignmentInset);g->DrawPath(&line,&path);}
 }else if(bg>=0)box(x,y,w,h,s.radius,bg);
 if(n.is("vector"))vectorPath(n.label,x,y,w,h,s,fg);
 if(n.is("each")){
  auto& c=cells[n.bound];wchar_t item[32];
  for(int j=0;j<c.len;j++){
   swprintf(item,32,L"%d",c.items[j]);
   text(item,x+s.pad,y+s.pad+j*(s.px*3/2+s.gap),w-2*s.pad,s.px*3/2,s.px,fg);
  }
 }
 if(btn||edit||n.is("label")){
  wchar_t str[2049]={};caption(n,str);
  if(edit){
   if(*cells[n.bound].str)MultiByteToWideChar(CP_UTF8,0,cells[n.bound].str,-1,str,2049);
   else if(automatic)fg=color(3);
  }
  int mw=0,mh=0;
  if(automatic||edit)typography(n,str,x+s.pad,y,w-2*s.pad,h,s.px,fg,mw,mh,true);
  else text(str,x+s.pad,y,w-2*s.pad,h,s.px,fg,btn||s.px>=20,btn?1:0);
  if(edit&&focus==i){
   if(*cells[n.bound].str)typography(n,str,0,0,8192,0,s.px,fg,mw,mh,false);
   int caret=x+min(w-s.pad,s.pad+mw+2);
   box(caret,y+(h-s.px-4)/2,2,s.px+4,1,color(accent));
  }
  if(audit){
   int parent=n.parent,base=bg;
   while(base<0&&parent>=0){int token=styles[nodes[parent].style].bg;if(token>=0)base=color(token);parent=nodes[parent].parent;}
   double l=luminance(base<0?color(paper):base),f=luminance(fg);
   if((max(l,f)+.05)/(min(l,f)+.05)<(s.px>=24?3.:4.5))warn(n,"low-contrast");
   typography(n,str,0,0,8192,0,s.px,fg,mw,mh,false);
   if((btn||edit||!automatic)&&mw>w-2*s.pad)warn(n,"text-overflow");
   if((btn||edit)&&(w<36||h<36))warn(n,"small-target");
  }
  if((btn||edit)&&!blocked(n)){
   hits[nh++]=i;
   if(i==focus){
    GraphicsPath ring;rounded(ring,x-3,y-3,w+6,h+6,s.radius+3);
    Pen p(rgb(color(accent)),2);g->DrawPath(&p,&ring);
   }
  }
 }else if(n.is("meter")){
  int v=min(atoi(n.label),nodes[n.owner].state);
  float value=v;
  if(n.owner==priorOwner&&progress<1)value=v*progress+min(atoi(n.label),priorValue)*(1-progress);
  box(x,y,int(w*value/atoi(n.label)),h,s.radius,fg);
 }
 for(int j=n.first;j;j=nodes[j].next)if(visible(j))draw(j,dy);
}
static void render(Graphics& gfx){
 applyVariants(W<640);g=&gfx;nh=0;gfx.SetSmoothingMode(SmoothingModeAntiAlias);gfx.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 gfx.Clear(rgb(color(paper)));
 int h=layout(0,0,0,W);
 if(modal)h=layout(modal,0,0,min(460,W-32));
 limit=max(0,h-H+(modal?32:0));scroll=min(scroll,limit);
 draw(0,modal?0:-scroll);
 if(modal){
  SolidBrush shade(Color(145,10,12,22));g->FillRectangle(&shade,0,0,W,H);
  nh=0;layout(modal,(W-nodes[modal].w)/2,max(16,(H-h)/2),nodes[modal].w);
  draw(modal,-scroll+int(14*(1-progress)));
 }
 if(limit)box(W-5,int((long long)scroll*H/(H+limit)),4,max(8,int((long long)H*H/(H+limit))),2,color(accent));
}
static int target(int x,int y){
 for(int k=nh-1;k>=0;k--){
  auto& n=nodes[hits[k]];int top=n.y-scroll+(modal?int(14*(1-progress)):0);
  if(x>=n.x&&x<n.x+n.w&&y>=top&&y<top+n.h)return hits[k];
 }
 return 0;
}
static void act(int i){
 if(!i||blocked(nodes[i])||nodes[i].is("edit"))return;
 lastClick=i;priorOwner=nodes[i].owner;priorValue=nodes[priorOwner].state;
 auto& n=nodes[i];dispatch(n);auto st=styles[n.style];duration=st.custom?st.ms:180;int& v=nodes[n.owner].state;auto a=n.action;
 for(int j=0;j<32;j++)old[j]=color(j);
 if(!strcmp(a,"inc"))v=min(9999,v+1);
 if(!strcmp(a,"dec"))v=max(0,v-1);
 if(!strcmp(a,"toggle"))v=!v;
 if(!strcmp(a,"theme"))theme=(theme+1)%T;
 if(!strcmp(a,"close")){modal=focus=scroll=0;}
 if(!strncmp(a,"open:",5))for(int j=1;j<N;j++)if(nodes[j].is("overlay")&&!strcmp(nodes[j].id,a+5)){modal=j;focus=scroll=0;}
 hover=0;nh=0;animated=n.owner;progress=duration?0:1;start=GetTickCount();
}
static void update(HWND h,int id){
 act(id);if(id)SetTimer(h,1,16,nullptr);InvalidateRect(h,nullptr,FALSE);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM a,LPARAM b){
 int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);
 switch(m){
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={340,320};return 0;
 case WM_SIZE:if(a!=SIZE_MINIMIZED){W=LOWORD(b);H=HIWORD(b);InvalidateRect(h,nullptr,FALSE);}return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);
  if(W>=32&&H){
   if(!buffer||buffer->GetWidth()!=unsigned(W)||buffer->GetHeight()!=unsigned(H)){
    delete buffer;buffer=new Bitmap(W,H,PixelFormat32bppPARGB);
   }
   {Graphics gfx(buffer);render(gfx);}
   Graphics screen(dc);screen.DrawImage(buffer,0,0);
  }
  EndPaint(h,&ps);return 0;
 }
 case WM_TIMER:{
  float t=min(1.f,(GetTickCount()-start)/float(max(1,duration)));progress=1-(1-t)*(1-t)*(1-t);
  if(t>=1)KillTimer(h,1);if(!IsIconic(h))InvalidateRect(h,nullptr,FALSE);return 0;
 }
 case WM_MOUSEMOVE:{
  int id=target(x,y);if(id!=hover){hover=id;InvalidateRect(h,nullptr,FALSE);}
  // Only subscribe for a physical pointer over this client. Windows immediately
  // posts WM_MOUSELEAVE for an off-window automation or replay message.
  POINT cursor;
  if(GetCursorPos(&cursor)&&WindowFromPoint(cursor)==h){
   TRACKMOUSEEVENT watch={sizeof(watch),TME_LEAVE,h,0};TrackMouseEvent(&watch);
  }
  SetCursor(LoadCursor(nullptr,id?(nodes[id].is("edit")?IDC_IBEAM:IDC_HAND):IDC_ARROW));return 0;
 }
 case WM_MOUSELEAVE:hover=0;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_LBUTTONDOWN:pressed=target(x,y);SetCapture(h);InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_CAPTURECHANGED:pressed=0;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_LBUTTONUP:{
  int id=target(x,y);bool ok=id&&id==pressed;ReleaseCapture();
  if(ok){focus=id;update(h,id);}return 0;
 }
 case WM_MOUSEWHEEL:scroll=max(0,min(limit,scroll-GET_WHEEL_DELTA_WPARAM(a)*2/3));InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_CHAR:{
  if(!focus||!nodes[focus].is("edit")||std::find(hits,hits+nh,focus)==hits+nh)return 0;
  char* str=cells[nodes[focus].bound].str;int len=strlen(str);
  if(a==8&&len){do{len--;}while(len&&(str[len]&0xc0)==0x80);str[len]=0;}
  else if(a>=32&&a<=65535&&!(a>=0xd800&&a<=0xdfff)){
   wchar_t wc=wchar_t(a);char bytes[4];int n=WideCharToMultiByte(CP_UTF8,0,&wc,1,bytes,4,nullptr,nullptr);
   if(n&&len+n<=255){memcpy(str+len,bytes,n);str[len+n]=0;}
  }
  InvalidateRect(h,nullptr,FALSE);return 0;
 }
 case WM_KEYDOWN:
  if(a==VK_ESCAPE){modal=scroll=focus=0;nh=0;}
  if(a==VK_F5&&!reload())MessageBoxW(h,L"Invalid data. Previous values retained.",L"Reload",MB_OK);
  if(a==VK_TAB&&nh){int k=0;while(k<nh&&hits[k]!=focus)k++;focus=hits[k==nh?0:(k+nh+(GetKeyState(VK_SHIFT)<0?-1:1))%nh];}
  if(a==VK_NEXT||a==VK_PRIOR)scroll=max(0,min(limit,scroll+(a==VK_NEXT?1:-1)*H*3/4));
  if(a==VK_RETURN||a==VK_SPACE)for(int k=0;k<nh;k++)if(hits[k]==focus){update(h,focus);break;}
  InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,a,b);
}
static int proof(bool save){
 bool captured=false;
 CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
 for(int width:{1160,390}){
  W=width;H=width==390?1450:800;
  Bitmap bitmap(W,H,PixelFormat32bppPARGB);
  auto t=GetTickCount();
  for(int i=0;i<(audit?1:6);i++){Graphics gfx(&bitmap);render(gfx);}
  printf("%d pixels: six paints %lu ms, %d controls, height %d\n",W,GetTickCount()-t,nh,nodes[0].h);
  for(int k=0;k<nh;k++){
   auto& n=nodes[hits[k]];if(n.x<0||n.x+n.w>W||target(n.x+n.w/2,n.y+n.h/2)!=hits[k])return 3;
  }
  for(int j=0;j<N;j++)if(nodes[j].is("row")){
   for(int child=nodes[j].first;child;child=nodes[child].next)if(visible(child))
    printf("layout %d %s %d %d %d\n",W,nodes[child].id,nodes[child].x,nodes[child].y,nodes[child].w);
  }
  if(save&&bitmap.Save(width==390?L"mobile.png":L"wide.png",&png,nullptr)!=Ok)return 4;
 }
 for(int i=1;i<N;i++)if(nodes[i].is("button")){
  auto& n=nodes[i];auto a=n.action;int owner=n.owner;
  int before[N];for(int j=0;j<N;j++)before[j]=nodes[j].state;
  int prev=theme;
  act(i);progress=1;
  if(n.length)for(auto& c:cells)if(c.owner>=0){
   char v[513]={};boundText(nodes[c.owner],c.name,c.name+strlen(c.name),v);
   printf("cell %s.%s=%s\n",nodes[c.owner].id,c.name,v);
  }
  for(int j=0;j<N;j++)if(j!=owner&&before[j]!=nodes[j].state)return 5;
  if(!strcmp(a,"inc")&&nodes[owner].state!=min(before[owner]+1,9999))return 6;
  if(!strcmp(a,"dec")&&nodes[owner].state!=max(0,before[owner]-1))return 13;
  if(!strcmp(a,"toggle")&&nodes[owner].state!=!before[owner])return 7;
  if(!strcmp(a,"theme")&&theme==prev)return 8;
  if(!strncmp(a,"open:",5)&&!modal)return 9;
  if(!strcmp(a,"close")&&modal)return 10;
  Bitmap bitmap(W,H,PixelFormat32bppPARGB);Graphics gfx(&bitmap);render(gfx);
  if(save&&n.length&&!captured){
   captured=true;
   if(bitmap.Save(L"changed.png",&png,nullptr)!=Ok)return 14;
  }
 }
 printf("%d nodes, %d themes, %d fields\n",N,T,nf);return 0;
}
int main(){
 int argc;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
 bool smoke=false,save=false;
 for(int i=1;i<argc;i++){
  if(!wcscmp(argv[i],L"--audit-ui"))audit=true;
  else if(!wcscmp(argv[i],L"--smoke"))smoke=true;
  else if(!wcscmp(argv[i],L"--snapshot"))save=true;
  else if(!wcscmp(argv[i],L"--data")&&i+1<argc)file=argv[++i];else return 11;
 }
 if(!reload())return 12;
 for(int i=0;cells[i].owner>=0;i++){
  auto& c=cells[i];auto& owner=nodes[c.owner];
  if(!owner.fieldEnd)owner.fieldStart=i;
  owner.fieldEnd=i+1;
  if(!strcmp(c.type,"text"))c.str=textStorage[c.index];
  if(!strcmp(c.type,"int[]"))c.items=arrayStorage[c.index];
  c.set(c.initial);
 }
 for(int i=1;i<N;i++){
  auto& p=nodes[nodes[i].parent];if(!p.first)p.first=i;else nodes[p.last].next=i;p.last=i;
 }
 SetProcessDPIAware();ULONG_PTR token;GdiplusStartupInput input;if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
 if(audit||save){
  CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
  for(theme=0;theme<(audit?T:min(2,T));theme++)for(int width:{1160,390}){
   W=width;H=W==390?1450:800;Bitmap image(W,H,PixelFormat32bppPARGB);
   {Graphics gfx(&image);render(gfx);}
   if(theme==1&&save&&image.Save(W==390?L"dark-mobile.png":L"dark.png",&png,nullptr)!=Ok)return 4;
  }
  theme=0;if(audit){printf("UI audit: %d warnings\n",warnings);return warnings?20:0;}
 }
 if(smoke||save)return proof(save);
 WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandle(nullptr);wc.lpszClassName=L"VaySurface";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 if(!RegisterClassW(&wc))return 2;
 wchar_t title[2049]={};caption(nodes[0],title);
 HWND h=CreateWindowW(wc.lpszClassName,title,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1176,840,nullptr,nullptr,wc.hInstance,nullptr);
 if(!h)return 3;ShowWindow(h,SW_SHOW);
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 delete buffer;LocalFree(argv);GdiplusShutdown(token);return 0;
}
