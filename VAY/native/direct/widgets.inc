#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
static HWND hostWindow,inputs[N];
static HBRUSH fieldBrush;
static int amount[N],slider;
static COLORREF chosen[N];
static int field(Str t){return eq(t,"email")||eq(t,"notes")||eq(t,"date")||eq(t,"search");}
static int widgetHeight(int i){
 Str t=n[i].tag;
 if(*t!=':')return 0;
 t++;
 if(eq(t,"receipt")){int h=82;for(Str p=n[i].value;*p;p++)if(*p=='|')h+=29;return h;}
 if(eq(t,"banner")||eq(t,"quote"))return 126;
 return eq(t,"checklist")?112:102;
}
static void initWidgets(void){
 for(int i=1;i<N;i++)if(n[i].tag[0]==':'){
  Str t=n[i].tag+1;
  if(eq(t,"counter")||eq(t,"slider"))amount[i]=atoi(n[i].value);
  if(eq(t,"swatch"))chosen[i]=color(n[i].value);
 }
}
static void syncInputs(HWND hwnd){
 for(int i=1;i<N;i++)if(*n[i].tag==':'&&field(n[i].tag+1)){
  RECT r=n[i].hit;
  if(IsRectEmpty(&r)||r.top>=H||r.bottom<=0){if(inputs[i])ShowWindow(inputs[i],SW_HIDE);continue;}
  if(!inputs[i]){
   WCHAR value[520]={0};MultiByteToWideChar(CP_UTF8,0,n[i].value,-1,value,520);
   if(eq(n[i].tag,":date")){
    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_DATE_CLASSES};InitCommonControlsEx(&ic);
    inputs[i]=CreateWindowExW(0,DATETIMEPICK_CLASSW,NULL,WS_CHILD|WS_TABSTOP|DTS_SHORTDATEFORMAT,0,0,0,0,hwnd,NULL,NULL,NULL);
    unsigned y,m,d;
    if(swscanf(value,L"%4u-%2u-%2u",&y,&m,&d)==3){
     SYSTEMTIME dt={0};dt.wYear=y;dt.wMonth=m;dt.wDay=d;
     SendMessageW(inputs[i],DTM_SETSYSTEMTIME,GDT_VALID,(LPARAM)&dt);
    }
   }else{
    inputs[i]=CreateWindowExW(0,L"EDIT",value,WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,0,0,hwnd,NULL,NULL,NULL);
    SendMessageW(inputs[i],EM_SETLIMITTEXT,512,0);
   }
   SendMessageW(inputs[i],WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),0);
  }
  SetWindowPos(inputs[i],NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
 }
}
static void widgetDraw(int i,int x,int y,int w,int h,COLORREF ink,COLORREF accent){
 Str t=n[i].tag+1,title=n[i].title,v=n[i].value;
 COLORREF muted=RGB(156,170,191),track=RGB(53,62,79),white=RGB(247,249,255);
 int a=x+18,q=w-36;
 if(q<10)return;
 if(eq(t,"checklist")){
  for(int j=0;j<2;j++){
   int row=y+16+j*40,yes=n[i].on&(1<<j);
   box(a,row+6,19,19,5,yes?accent:track);
   if(yes)label("+",a+4,row,18,29,16,700,RGB(19,23,32),0);
   label(j?v:title,a+32,row,q-32,30,16,500,ink,0);
  }
  n[i].hit=(RECT){x,y,x+w,y+h};return;
 }
 if(eq(t,"profile")||eq(t,"event")||eq(t,"timeline")||eq(t,"notice")){
  int size=eq(t,"profile")?44:12;
  box(a,y+(h-size)/2,size,size,size/2,accent);
  if(size==44){
   char initial[5]={0};int len=1;while(len<4&&(title[len]&192)==128)len++;
   memcpy(initial,title,len);label(initial,a+14,y,27,h,21,600,RGB(24,28,36),0);
  }
  a+=size+14;q-=size+14;
 }
 int large=eq(t,"quote")||eq(t,"banner");
 label(title,a,y+10,q,large?54:32,large?27:16,600,ink,eq(t,"quote"));
 int row=y+47;
 if(field(t)){
  box(a,row-3,q,36,7,track);
  n[i].hit=(RECT){a+8,row+3,a+q-8,row+28};
 }else if(eq(t,"steps")||eq(t,"initials")||eq(t,"receipt")){
  int count=1;for(Str p=v;*p;p++)if(*p=='|')count++;
  int k=0;
  while(*v){
   char word[514]={0};int length=strcspn(v,"|");memcpy(word,v,length);
   if(eq(t,"receipt"))label(word,a,row+k*29,q,25,15,k==count-1?700:400,k==count-1?accent:ink,0);
   else{
    int step=q/count,start=a+step*k;
    box(start,row,step-5,32,10,track);
    label(word,start+8,row,step-15,32,14,500,white,0);
   }
   k++;v+=length;if(*v)v++;
  }
 }else if(eq(t,"counter")){
  char number[32];sprintf(number,"%d",amount[i]);
  box(a,row,36,34,7,track);box(a+q-36,row,36,34,7,track);
  label("-",a+12,row,24,33,22,600,white,0);label("+",a+q-26,row,24,33,22,600,white,0);
  label(number,a+q/2-17,row,q/2,33,22,600,accent,0);
  n[i].hit=(RECT){a,row,a+q,row+34};
 }else if(eq(t,"slider")){
  int pos=(q-16)*amount[i]/100;
  box(a,row+13,q,6,3,track);box(a,row+13,pos+8,6,3,accent);
  box(a+pos,row+8,16,16,8,white);
  n[i].hit=(RECT){a,row,a+q,row+34};
 }else if(eq(t,"switch")){
  int yes=n[i].on;box(a+q-46,row,46,26,13,yes?accent:track);
  box(a+q-43+yes*20,row+3,20,20,10,yes?RGB(23,28,34):white);
  label(v,a,row,q-56,27,15,400,muted,0);
  n[i].hit=(RECT){x,y,x+w,y+h};
 }else if(eq(t,"swatch")){
  char code[16];COLORREF c=chosen[i];sprintf(code,"#%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c));
  box(a,row,74,32,7,c);label(code,a+90,row,q-90,32,16,600,ink,0);
  n[i].hit=(RECT){a,row,a+q,row+32};
 }else if(eq(t,"link")){
  label(v,a,row,q,30,15,400,accent,0);n[i].hit=(RECT){x,y,x+w,y+h};
 }else if(eq(t,"badge")){
  box(a,row+10,10,10,5,accent);label(v,a+20,row,q-20,30,16,600,accent,0);
 }else{
  int metric=eq(t,"metric")||eq(t,"stats")||eq(t,"price");
  label(v,a,row+large*16,q,39,metric?28:16,metric?600:400,metric?accent:muted,0);
 }
}
static void activate(HWND hwnd,int i,POINT p){
 Str t=n[i].tag;RECT r=n[i].hit;
 if(eq(t,":counter")){int step=p.x<r.left+37?-1:p.x>=r.right-37?1:0;amount[i]=max(-99999,min(99999,amount[i]+step));}
 else if(eq(t,":slider"))amount[i]=max(0,min(100,(p.x-r.left-8)*100/max(1,r.right-r.left-16)));
 else if(eq(t,":checklist"))n[i].on^=p.y<(r.top+r.bottom)/2?1:2;
 else if(eq(t,":swatch")){
  static COLORREF custom[16];CHOOSECOLORW cc={sizeof(cc)};cc.hwndOwner=hwnd;cc.rgbResult=chosen[i];cc.lpCustColors=custom;cc.Flags=CC_FULLOPEN|CC_RGBINIT;
  if(ChooseColorW(&cc))chosen[i]=cc.rgbResult;
 }else if(eq(t,":link")){
  WCHAR url[520]={0};MultiByteToWideChar(CP_UTF8,0,n[i].value,-1,url,520);
  if(MessageBoxW(hwnd,url,L"Open in your default browser?",MB_YESNO|MB_DEFBUTTON2)==IDYES)ShellExecuteW(hwnd,L"open",url,NULL,NULL,SW_SHOW);
 }else n[i].on^=1;
 focusIndex=i;InvalidateRect(hwnd,NULL,FALSE);
}
