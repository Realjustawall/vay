#define UNICODE
#include <windows.h>
#ifdef FOLDERS
#include <shobjidl.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef const char *Str;
typedef struct {int parent;Str tag,cls,title,value;RECT hit;int on;} Node;
static Node n[]={{-1,"root","@","",""},/*nodes*/};
static struct {Str target,condition,style;} rules[]={/*rules*/{0}};
#define N (int)(sizeof(n)/sizeof(n[0]))
#define eq(a,b) (!strcmp(a,b))
static int W,H,scroll,limit;
static HDC dc;
static int matches(Str list,Str name,char delim){
 size_t len=strlen(name);
 while(list&&*list){
  if(!strncmp(list,name,len)&&(!list[len]||list[len]==delim))return 1;
  list=strchr(list,delim);if(list)list++;
 }
 return 0;
}
static int applies(int i,Str target,Str cond){
 if(!strncmp(cond,"motion&",7))cond+=7;
 if(*cond){
  if(!strncmp(cond,"<=",2)){if(W>atoi(cond+2))return 0;}
  else if(!strncmp(cond,"when=",5)){
   int ok=0;
   for(int j=1;j<N;j++)if(n[j].on&&matches(cond+5,n[j].cls,':'))ok=1;
   if(!ok)return 0;
  }else return 0;
 }
 char key[530];Str p=n[i].cls;
 while(*p){
  int len=strcspn(p," ");memcpy(key,p,len);key[len]=0;
  if(matches(target,key,','))return 1;
  if(i&&strchr(target,'>')){
   char child[1050];snprintf(child,sizeof child,"%s>%s",n[n[i].parent].cls,key);
   if(matches(target,child,','))return 1;
  }
  p+=len;if(*p)p++;
 }
 return 0;
}
static char pool[64][514];static unsigned cursor;
#define RULES (sizeof rules/sizeof rules[0])
static unsigned char active[N][RULES];
static Str originalClass[N];
static void matchStyles(void){
 static int oldW=-1,states[N];int dirty=oldW!=W;
 for(int j=0;j<N;j++)if(states[j]!=n[j].on){dirty=1;states[j]=n[j].on;}
 if(!dirty)return;
 oldW=W;
 for(int i=0;i<N;i++){
  originalClass[i]=n[i].cls;
  for(int r=0;rules[r].target;r++)active[i][r]=applies(i,rules[r].target,rules[r].condition);
 }
}
static Str prop(int i,Str key,Str fallback){
 size_t len=strlen(key);
 for(int r=(int)(sizeof rules/sizeof rules[0])-2;r>=0;r--){
  if(!(originalClass[i]==n[i].cls?active[i][r]:applies(i,rules[r].target,rules[r].condition)))continue;
  Str p=rules[r].style;
  while(*p){
   while(*p==' ')p++;
   if(!strncmp(p,key,len)&&p[len]==':'){
    p+=len+1;while(*p==' ')p++;
    char *s=pool[cursor++%64];size_t k=strcspn(p,";");memcpy(s,p,k);s[k]=0;return s;
   }
   p+=strcspn(p,";");if(*p)p++;
  }
 }
 return fallback;
}
static int unit(Str s,int size){
 char *tail;double v=strtod(s,&tail);if(!(v>=-10000&&v<=10000))return 0;
 return *tail=='%'?v*size/100:!strncmp(tail,"vw",2)?v*W/100:!strncmp(tail,"vh",2)?v*H/100:v;
}
static int dim(int i,Str key,int size,int def){
 Str s=prop(i,key,"");if(!*s)return def;
 if(!strncmp(s,"clamp(",6)){
  Str p=strchr(s,','),q=strrchr(s,',');
  if(p&&p!=q)return max(unit(s+6,size),min(unit(p+1,size),unit(q+1,size)));
 }
 if(!strncmp(s,"min(",4))return min(size,unit(s+4,size));
 return max(-32768,min(32768,unit(s,size)));
}
static COLORREF color(Str s){
 unsigned c=0;if(*s=='#')sscanf(s+1,"%6x",&c);
 return RGB(c>>16,c>>8,c);
}
static void box(int x,int y,int w,int h,int r,COLORREF c){
 HBRUSH b=CreateSolidBrush(c);HGDIOBJ old=SelectObject(dc,b);
 RoundRect(dc,x,y,x+w,y+h,r*2,r*2);SelectObject(dc,old);DeleteObject(b);
}
static void bg(Str s,int x,int y,int w,int h){
 COLORREF colors[12];int k=0,stop[12]={0};
 int horizontal=strstr(s,"90deg")!=NULL,extent=horizontal?w:h;
 while((s=strchr(s,'#'))&&k<12){
  colors[k]=color(s);s++;s+=strspn(s,"0123456789abcdefABCDEF");
  stop[k]=*s==' '?max(0,min(100,unit(s+1,100))):k?100:0;k++;
 }
 if(!k)return;
 if(k==1){box(x,y,w,h,0,colors[0]);return;}
 if(extent<=0||extent>65536)return;
 static unsigned strip[65536];
 for(int t=0;t<extent;t++){
  int u=t*10000/max(1,extent-1),j=1;while(j<k-1&&100*stop[j]<u)j++;
  int f=max(0,min(100,(u-100*stop[j-1])/max(1,stop[j]-stop[j-1])));
  COLORREF a=colors[j-1],b=colors[j];
#define MIX(c) ((c(a)*(100-f)+c(b)*f)/100)
  strip[t]=RGB(MIX(GetBValue),MIX(GetGValue),MIX(GetRValue));
 }
 BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
 int sw=horizontal?w:1,sh=horizontal?1:h;
 bi.bmiHeader.biWidth=sw;bi.bmiHeader.biHeight=-sh;
 bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 StretchDIBits(dc,x,y,w,h,0,0,sw,sh,strip,&bi,DIB_RGB_COLORS,SRCCOPY);
}
typedef struct {int size,weight,serif;HFONT handle;} Font;
static Font fonts[24];
static HFONT getfont(int px,int weight,int serif){
 static unsigned next;
 for(int k=0;k<24;k++)if(fonts[k].handle&&fonts[k].size==px&&fonts[k].weight==weight&&fonts[k].serif==serif)return fonts[k].handle;
 Font *f=&fonts[next++%24];if(f->handle)DeleteObject(f->handle);
 *f=(Font){px,weight,serif,CreateFontW(-px,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,serif?L"Georgia":L"Segoe UI")};
 return f->handle;
}
static void label(Str s,int x,int y,int w,int h,int px,int weight,COLORREF c,int serif){
 WCHAR buf[520]={0};MultiByteToWideChar(CP_UTF8,0,s,-1,buf,520);
 HFONT font=getfont(px,weight,serif);
 HGDIOBJ old=SelectObject(dc,font);SetTextColor(dc,c);RECT r={x,y,x+w,y+h};
 DrawTextW(dc,buf,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
 SelectObject(dc,old);
}
static int focusIndex;
static Str choices[16]={/*choices*/};
static struct {int key,mode;Str value;} linkState[N]={/*bindings*/};
static int visibleNode(int i){
 for(;i>0;i=n[i].parent)if(linkState[i].mode==2&&!eq(choices[linkState[i].key],linkState[i].value))return 0;
 return 1;
}
static void choose(HWND hwnd,int i){
 choices[linkState[i].key]=linkState[i].value;focusIndex=i;
 if(hwnd)InvalidateRect(hwnd,NULL,FALSE);
}
/*widgets*/
static int heights[N];
static int measure(int i);
static int height(int i){
 if(!heights[i])heights[i]=measure(i);
 return heights[i];
}
static int measure(int i){
 Str t=n[i].tag;
#ifdef WIDGETS
 if(*t==':')return min(32768,max(1,dim(i,"height",H,widgetHeight(i))));
#endif
 int def=eq(t,"bars")?240:eq(t,"hero")?120:eq(t,"progress")?100:dim(i,"font-size",H,16)+14;
 if(eq(t,"folder")||eq(t,"heading")||eq(t,"notice"))return 86;
 if(eq(t,"disclosure")&&!n[i].on)return 42;
 int row=eq(prop(i,"display",""),"flex"),sum=0,count=0;
 Str grid=prop(i,"grid-template-columns","");
 int columns=row?N:!strncmp(grid,"repeat(",7)?min(32,max(1,atoi(grid+7))):1;
 int rowMax=0,rows=0;
 for(int j=i+1;j<N;j++)if(n[j].parent==i&&visibleNode(j)&&!eq(prop(j,"position",""),"absolute")){
  int a=height(j);rowMax=max(rowMax,a);count++;
  if(count%columns==0){sum+=rowMax;rows++;rowMax=0;}
 }
 if(rowMax){sum+=rowMax;rows++;}
 if(count)def=sum+2*dim(i,"padding",W,0)+(rows-1)*max(0,min(1000,dim(i,"gap",W,8)));
 return min(32768,max(1,dim(i,"height",H,def)))+(eq(t,"disclosure")?42:0);
}
/*effects*/
/*folder*/
static void draw(int i,int x,int y,int w,int h){
 if(w<=0||h<=0||w>65536||h>65536||eq(prop(i,"opacity","1"),"0"))return;
 Str transform=prop(i,"transform","");
 int tx,ty;double scale;
 if(sscanf(transform,"translate(%dpx,%dpx) scale(%lf)",&tx,&ty,&scale)==3&&scale>0&&scale<=2&&abs(tx)<1000&&abs(ty)<1000){
  x+=tx+w*(1-scale)/2;y+=ty+h*(1-scale)/2;w*=scale;h*=scale;
 }
 halo(i,x,y,w,h);
 int saved=SaveDC(dc);
 int radius=min(min(w,h)/2,dim(i,"border-radius",w,*n[i].tag==':'?14:0));
 if(radius>0){
  HRGN clip=CreateRoundRectRgn(x,y,x+w+1,y+h+1,radius*2,radius*2);
  ExtSelectClipRgn(dc,clip,RGN_AND);DeleteObject(clip);
 }
 Str polygon=prop(i,"clip-path","");
 if(!strncmp(polygon,"polygon(",8)){
  POINT pts[48];int k=0,flip=strstr(prop(i,"transform",""),"scaleX(-1)")!=NULL;
  Str p=polygon+8;
  while(p&&k<48){
   while(*p==' ')p++;
   int a=unit(p,w);p=strchr(p,' ');if(!p)break;
   pts[k++]=(POINT){x+(flip?w-a:a),y+unit(p+1,h)};
   p=strchr(p,',');if(p)p++;
  }
  if(k>=3){HRGN clip=CreatePolygonRgn(pts,k,WINDING);ExtSelectClipRgn(dc,clip,RGN_AND);DeleteObject(clip);}
 }
 Str tag=n[i].tag;
 int widget=eq(tag,"hero")||eq(tag,"bars")||eq(tag,"progress");
 Str background=prop(i,"background",(widget||*tag==':')?"#20242c":i?"":"#111317");
 bg(background,x,y,w,h);
 if(i&&strlen(n[i].cls)<490){
  char before[520];snprintf(before,sizeof before,"%s/before",n[i].cls);
  Str cls=n[i].cls;n[i].cls=before;
  if(eq(prop(i,"opacity","0"),"1"))bg(prop(i,"background",""),x,y,w,h);
  n[i].cls=cls;
 }
 COLORREF ink=color(prop(i,"color",prop(0,"color","#f6f7fc")));
 COLORREF accent=color(prop(i,"accent-color",prop(0,"accent-color","#78bcff")));
#ifdef WIDGETS
 if(*tag==':')widgetDraw(i,x,y,w,h,ink,accent);
 else
#endif
 if(linkState[i].mode==1){
  n[i].hit=(RECT){x,y,x+w,y+h};
  box(x,y,w,h,5,accent);label(n[i].title,x+12,y,w-24,h,16,600,RGB(255,255,255),0);
  if(i==focusIndex)DrawFocusRect(dc,&n[i].hit);
 }else if(eq(tag,"folder")){
  n[i].hit=(RECT){x,y,x+w,y+80};
  box(x,y,w,42,6,accent);
  label(n[i].title,x+16,y,w-32,42,17,600,RGB(255,255,255),0);
  label(n[i].value,x,y+46,w,32,15,400,ink,0);
 }else if(eq(tag,"heading")||eq(tag,"notice")){
  int head=eq(tag,"heading");
  box(x,y+6,5,66,2,!head&&eq(n[i].cls,"2")?RGB(238,154,71):accent);
  label(n[i].title,x+20,y,w-24,43,head?28:20,600,ink,0);
  label(n[i].value,x+20,y+42,w-24,32,16,400,ink,0);
 }else if(eq(tag,"disclosure")){
  n[i].hit=(RECT){x,y,x+w,y+42};
  label(n[i].on?"-":"+",x,y,24,40,24,600,accent,0);
  label(n[i].title,x+28,y,w-28,40,18,600,accent,0);
  if(!n[i].on){RestoreDC(dc,saved);return;}
  y+=42;h-=42;
 }else if(eq(tag,"symbol")){
  box(x,y,22,22,5,accent);label(n[i].title,x+30,y,w-30,h,16,400,ink,0);
 }else if(widget){
  int hero=eq(tag,"hero");
  label(n[i].title,x+24,y+12,w-48,hero?56:36,hero?36:19,600,ink,0);
  if(hero)label(n[i].value,x+24,y+68,w-48,30,16,400,RGB(170,182,201),0);
  else if(eq(tag,"bars")){
   int count=1;for(Str p=n[i].value;*p;p++)count+=*p==',';
   int step=(w-48)/count,k=0;
   for(Str p=n[i].value;p;k++){
    int v=atoi(p),bar=(h-90)*v/100;
    int left=x+24+k*step;
    if(bar>0)box(left,y+h-20-bar,max(1,step-9),bar,7,accent);
    char buf[16];sprintf(buf,"%d",v);label(buf,left,y+h-43-bar,step,22,13,500,ink,0);
    p=strchr(p,',');if(p)p++;
   }
  }else{
   box(x+24,y+60,w-48,12,6,RGB(55,62,77));
   box(x+24,y+60,(w-48)*atoi(n[i].value)/100,12,6,accent);
   char s[16];snprintf(s,sizeof s,"%s%%",n[i].value);label(s,x+w-72,y+12,60,36,16,600,accent,0);
  }
 }else if(eq(tag,"checkbox")){
  n[i].hit=(RECT){x,y,x+w,y+h};
  int a=x+w-50,b=y+h/2-12;
  box(a,b,44,24,12,n[i].on?accent:RGB(78,82,93));
  box(a+3+n[i].on*20,b+3,18,18,9,n[i].on?RGB(22,24,30):RGB(244,244,248));
  if(i==focusIndex)DrawFocusRect(dc,&n[i].hit);
 }else if(*n[i].title){
  label(n[i].title,x,y,w,h,dim(i,"font-size",W,eq(tag,"h1")?34:16),
    dim(i,"font-weight",W,eq(tag,"strong")?600:400),ink,*prop(i,"font-family","")!=0);
 }
 int padding=max(0,min(w/2,dim(i,"padding",w,0))),gap=max(0,min(1000,dim(i,"gap",w,8)));
 int flex=eq(prop(i,"display",""),"flex"),count=0;
 Str grid=prop(i,"grid-template-columns","");
 for(int j=i+1;j<N;j++)if(n[j].parent==i&&visibleNode(j)&&!eq(prop(j,"position",""),"absolute"))count++;
 int cols=flex?max(1,count):!strncmp(grid,"repeat(",7)?max(1,min(32,atoi(grid+7))):1;
 int avail=w-2*padding,cell=(avail-gap*(cols-1))/cols;
 int top=y+padding,col=0,rowH=0,overlaid=0;
 if(i==0&&eq(prop(i,"place-items",""),"center"))top=y+max(12,(h-height(i)+2*padding)/2);
 if(!i){limit=max(0,height(0)-H+24);scroll=min(scroll,limit);top-=scroll;}
 for(int j=i+1;j<N;j++)if(n[j].parent==i&&visibleNode(j)){
  if(!overlaid&&*prop(j,"z-index","")){overlay(i,x,y,w,h,radius);overlaid=1;}
  int ch=height(j),cw=dim(j,"width",cell,cell);
  if(eq(prop(j,"position",""),"absolute")){
   int dy=dim(j,"top",h,dim(j,"inset",h,0)),dx=dim(j,"left",w,0);
   cw=dim(j,"width",w,w-dx);
   if(*prop(j,"right",""))dx=w-cw-dim(j,"right",w,0);
   if(*prop(j,"aspect-ratio",""))ch=cw;
   else if(*prop(j,"inset",""))ch=h-dy;
   if(*prop(j,"bottom",""))dy=h-ch-dim(j,"bottom",h,0);
   draw(j,x+dx,y+dy,cw,ch);
  }else{
   int left=x+padding+col*(cell+gap)+(cell-cw)/2;
   if(flex&&!eq(n[j].tag,"checkbox")&&col==cols-1&&col&&*n[j].title)left+=max(0,cw-(int)strlen(n[j].title)*8);
   draw(j,left,top,cw,flex?h-padding*2:ch);
   if(flex&&count==2&&eq(n[j].tag,"checkbox"))n[j].hit=(RECT){x,y,x+w,y+h};
   rowH=max(rowH,ch);
   if(++col==cols){top+=rowH+gap;col=0;rowH=0;}
  }
 }
 if(!overlaid)overlay(i,x,y,w,h,radius);
 RestoreDC(dc,saved);
}
static unsigned render(HDC screen,int test){
 BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
 info.bmiHeader.biWidth=W;info.bmiHeader.biHeight=-H;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
 static unsigned *pixels;
 static HBITMAP bitmap;
 static HGDIOBJ old;
 static int width,heightPx;
 if(W<1||H<1||W>16384||H>16384)return 0;
 if(!dc)dc=CreateCompatibleDC(screen);
 if(!dc)return 0;
 if(!bitmap||width!=W||heightPx!=H){
  if(bitmap){SelectObject(dc,old);DeleteObject(bitmap);}
  bitmap=CreateDIBSection(screen,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
  if(!bitmap)return 0;
  old=SelectObject(dc,bitmap);width=W;heightPx=H;
  SelectObject(dc,GetStockObject(NULL_PEN));SetBkMode(dc,TRANSPARENT);
 }
 matchStyles();memset(heights,0,sizeof heights);
 if(!strchr(prop(0,"background",""),'#'))PatBlt(dc,0,0,W,H,BLACKNESS);
 for(int i=0;i<N;i++)SetRectEmpty(&n[i].hit);
 frame=pixels;animated=0;testing=test;draw(0,0,0,W,H);
 unsigned hash=2166136261u;
 if(test){
  GdiFlush();int changed=0;
  for(int j=0;j<W*H;j++){hash=(hash^pixels[j])*16777619u;changed+=pixels[j]!=pixels[0];}
  if(!changed)hash=0;
 }else BitBlt(screen,0,0,W,H,dc,0,0,SRCCOPY);
 return hash;
}
static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM a,LPARAM b){
 switch(m){
#ifdef WIDGETS
 case WM_CTLCOLOREDIT:
  SetTextColor((HDC)a,RGB(244,246,255));SetBkColor((HDC)a,RGB(53,62,79));
  if(!fieldBrush)fieldBrush=CreateSolidBrush(RGB(53,62,79));return (LRESULT)fieldBrush;
 case WM_LBUTTONDOWN:{
  POINT p={(short)LOWORD(b),(short)HIWORD(b)};
  for(int i=1;i<N;i++)if(eq(n[i].tag,":slider")&&PtInRect(&n[i].hit,p)){
   slider=i;SetCapture(hwnd);activate(hwnd,i,p);break;
  }return 0;}
 case WM_CAPTURECHANGED:slider=0;return 0;
 case WM_MOUSEMOVE:if(slider)activate(hwnd,slider,(POINT){(short)LOWORD(b),(short)HIWORD(b)});return 0;
#endif
 case WM_TIMER:if(!IsIconic(hwnd)){InvalidateRect(hwnd,NULL,FALSE);}return 0;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC screen=BeginPaint(hwnd,&ps);RECT r;GetClientRect(hwnd,&r);
  W=r.right;H=r.bottom;if(W&&H)render(screen,0);EndPaint(hwnd,&ps);
#ifdef WIDGETS
  syncInputs(hwnd);
#endif
  BOOL motion=FALSE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motion,0);
  if(animated&&motion&&GetForegroundWindow()==GetAncestor(hwnd,GA_ROOT))SetTimer(hwnd,1,160,NULL);else KillTimer(hwnd,1);
  return 0;}
 case WM_SETFOCUS:InvalidateRect(hwnd,NULL,FALSE);return 0;
 case WM_KILLFOCUS:KillTimer(hwnd,1);return 0;
 case WM_MOUSEWHEEL:scroll=max(0,min(limit,scroll-GET_WHEEL_DELTA_WPARAM(a)/2));InvalidateRect(hwnd,NULL,FALSE);return 0;
 case WM_LBUTTONUP:{
#ifdef WIDGETS
  if(slider){ReleaseCapture();return 0;}
#endif
  POINT p={LOWORD(b),HIWORD(b)};
  for(int i=1;i<N;i++)if(visibleNode(i)&&PtInRect(&n[i].hit,p)){
   if(linkState[i].mode==1){choose(hwnd,i);return 0;}
#ifdef FOLDERS
   if(eq(n[i].tag,"folder")){inspectFile(hwnd,i);return 0;}
#endif
#ifdef WIDGETS
   activate(hwnd,i,p);
#else
   n[i].on^=1;focusIndex=i;InvalidateRect(hwnd,NULL,FALSE);
#endif
   break;}return 0;}
 case WM_KEYDOWN:
  if(a==VK_TAB)for(int j=1;j<=N;j++){int i=(focusIndex+j)%N;if(!visibleNode(i))continue;if(linkState[i].mode==1||eq(n[i].tag,"folder")||eq(n[i].tag,"checkbox")||eq(n[i].tag,"disclosure")||eq(n[i].tag,":switch")||eq(n[i].tag,":checklist")){focusIndex=i;break;}}
#ifdef FOLDERS
  if((a==VK_SPACE||a==VK_RETURN)&&focusIndex&&eq(n[focusIndex].tag,"folder")){inspectFile(hwnd,focusIndex);return 0;}
#endif
  if((a==VK_RETURN||a==VK_SPACE)&&focusIndex&&linkState[focusIndex].mode==1){choose(hwnd,focusIndex);return 0;}
  if(a==VK_SPACE&&focusIndex)n[focusIndex].on^=1;
  InvalidateRect(hwnd,NULL,FALSE);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(hwnd,m,a,b);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE prev,LPSTR line,int show){
 SetProcessDPIAware();
#ifdef WIDGETS
 initWidgets();
#endif
 for(int j=1;j<N;j++)n[j].on=eq(n[j].tag,"checkbox")&&eq(n[j].value,"true");
 if(!strcmp(line,"--bench")){
  HDC screen=GetDC(NULL);W=1120;H=800;
  HDC mem=CreateCompatibleDC(screen);HBITMAP dest=CreateCompatibleBitmap(screen,W,H);
  HGDIOBJ old=SelectObject(mem,dest);
  LARGE_INTEGER freq,start,end;QueryPerformanceFrequency(&freq);
  for(int k=0;k<5;k++)render(mem,0);
  for(int run=0;run<3;run++){
   GdiFlush();QueryPerformanceCounter(&start);
   for(int k=0;k<50;k++)render(mem,0);
   GdiFlush();QueryPerformanceCounter(&end);
   printf("%.3f ms/frame\n",1000.0*(end.QuadPart-start.QuadPart)/freq.QuadPart/50);
  }
  SelectObject(mem,old);DeleteObject(dest);DeleteDC(mem);ReleaseDC(NULL,screen);return 0;
 }
 if(!strcmp(line,"--state-test")){
  for(int i=1;i<N;i++)if(linkState[i].mode==1){
   choose(NULL,i);
   for(int j=1;j<N;j++)if(linkState[j].mode==2&&visibleNode(j))
    for(int k=j+1;k<N;k++)if(n[k].parent==j)printf("%s %s\n",n[i].cls,n[k].title);
  }
  return 0;
 }
 if(!strcmp(line,"--smoke")){
#ifdef FOLDERS
  if(FAILED(browseLocal(NULL,0,1)))return 8;
#endif
  HDC screen=GetDC(NULL);
  for(int t=0;t<2;t++){
   scroll=0;W=t?520:1120;H=800;unsigned base=render(screen,1);if(!base)return 2;
   printf("%dx%d baseline %08x\n",W,H,base);
   for(int i=1;i<N;i++)if(eq(n[i].tag,"checkbox")||eq(n[i].tag,"disclosure")||eq(n[i].tag,":switch")||eq(n[i].tag,":checklist")){
    unsigned before=base;
    if(n[i].hit.bottom>H){scroll=min(limit,max(0,n[i].hit.top-H/2));before=render(screen,1);}
    if(!before||n[i].hit.top>=H||n[i].hit.bottom<=0)return 4;
    n[i].on^=1;unsigned after=render(screen,1);n[i].on^=1;
    printf("%s %08x\n",n[i].cls,after);
    if(!after||after==before||IsRectEmpty(&n[i].hit))return 3;
    scroll=0;if(render(screen,1)!=base)return 5;
   }
  }
  ReleaseDC(NULL,screen);return 0;
 }
 WNDCLASSW wc={0};wc.style=CS_HREDRAW|CS_VREDRAW;wc.lpfnWndProc=proc;wc.hInstance=instance;
 wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.lpszClassName=L"VayGraphics";RegisterClassW(&wc);
 HWND host=NULL;
 RECT area={0,0,1120,840};
 if(!strncmp(line,"--embed ",8)){
  host=(HWND)(UINT_PTR)strtoull(line+8,NULL,10);
  WCHAR klass[32]={0};GetClassNameW(host,klass,32);
  if(wcscmp(klass,L"VayNative")||!GetClientRect(host,&area))return 4;
 }
 HWND hwnd=CreateWindowW(wc.lpszClassName,L"VAY Native",WS_CLIPCHILDREN|(host?WS_CHILD:WS_OVERLAPPEDWINDOW),host?0:CW_USEDEFAULT,host?0:CW_USEDEFAULT,host?1:1120,host?1:840,host,NULL,instance,NULL);
 if(!hwnd)return 1;
 if(!host)ShowWindow(hwnd,show);MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
}
