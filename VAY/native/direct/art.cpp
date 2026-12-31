#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
using namespace Gdiplus;using std::min;using std::max;
enum Kind{DONE,BOX,FADE,IMAGECELL,ICONIC,TEXTUAL,TAP,COND,FIN,METER,VIEW,INITVAL};
struct Layer {Kind kind;int x,y,w,h,a,b;unsigned color;const char *text;};
extern Layer items[];
static int state[1040],hover=-1,drag=-1,focus=-1;
static bool visible[1025],dirty=true;
static Bitmap *atlas,*surface;
static HRSRC sourceImage;
static HINSTANCE application;
static int atlasClass;
#ifdef WEBP_V
extern "C" unsigned char* WebPDecodeBGRA(const unsigned char*,size_t,int*,int*);
extern "C" int WebPGetInfo(const unsigned char*,size_t,int*,int*);
extern "C" void WebPFree(void*);
#endif
static bool decodeAtlas(int width){
 int cls=width<850?1:2;
#ifdef AUDIO_V
 cls=1;
#endif
 if(cls==atlasClass)return true;
#ifdef ATLAS_NAME
 WCHAR file[MAX_PATH]={};
 if(GetModuleFileNameW(NULL,file,MAX_PATH)>=MAX_PATH)return false;
 auto end=wcsrchr(file,L'\\');
 if(!end||end-file+1+wcslen(ATLAS_NAME)>=MAX_PATH)return false;
 wcscpy(end+1,ATLAS_NAME);
 FILE* input=_wfopen(file,L"rb");if(!input)return false;
 fseek(input,0,SEEK_END);long bytes=ftell(input);rewind(input);
 if(bytes<25||bytes>16777216){fclose(input);return false;}
 auto data=(unsigned char*)malloc(bytes);
 bool read=data&&fread(data,1,bytes,input)==size_t(bytes);fclose(input);
 int iw=0,ih=0;
 if(!read||!WebPGetInfo(data,bytes,&iw,&ih)||iw>4096||ih>4096){free(data);return false;}
#else
 if(!sourceImage)return true;
 DWORD bytes=SizeofResource(application,sourceImage);auto data=LoadResource(application,sourceImage);
#endif
#ifdef WEBP_V
 int dw=0,dh=0;
#ifdef ATLAS_NAME
 auto pixels=WebPDecodeBGRA(data,bytes,&dw,&dh);free(data);
#else
 auto pixels=WebPDecodeBGRA((const unsigned char*)LockResource(data),bytes,&dw,&dh);
#endif
 if(!pixels)return false;
 auto src=new Bitmap(dw,dh,4*dw,PixelFormat32bppARGB,pixels);
 if(src->GetLastStatus()!=Ok){delete src;WebPFree(pixels);return false;}
#else
 IStream *stream=nullptr;
 if(CreateStreamOnHGlobal(NULL,TRUE,&stream)!=S_OK)return false;
 stream->Write(LockResource(data),bytes,NULL);LARGE_INTEGER start={};stream->Seek(start,STREAM_SEEK_SET,NULL);
 Bitmap* src=Bitmap::FromStream(stream);
 if(!src||src->GetLastStatus()!=Ok){delete src;stream->Release();return false;}
#endif
 int sw=src->GetWidth(),sh=src->GetHeight();
 double scale=cls==1&&COLUMNS_V*ROWS_V>1&&sw/COLUMNS_V!=WIDTH_V?fmin(1.0,704.0/max(sw,sh)):1.0;
 int w=max(1,int(sw*scale)),h=max(1,int(sh*scale));
#if defined(AUDIO_V) && defined(ATLAS_NAME)
 Bitmap* next=new Bitmap(w,h,PixelFormat24bppRGB);
#else
 Bitmap* next=new Bitmap(w,h,PixelFormat32bppPARGB);
#endif
 {
  Graphics copy(next);copy.SetCompositingMode(CompositingModeSourceCopy);
  copy.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  copy.DrawImage(src,0,0,w,h);
 }
 delete src;
#ifdef WEBP_V
 WebPFree(pixels);
#else
 stream->Release();
#endif
 delete atlas;atlas=next;atlasClass=cls;
 return true;
}

static int prevHover=-1,prevFocus=-1,previous[sizeof(state)/sizeof(*state)];
static float zoomY=1,zoom=1,ox,oy;
static int vw,vh;
static int key(int i){
 for(int j=0;j<i;j++)if((items[j].kind==INITVAL||items[j].kind==TAP||items[j].kind==METER||items[j].kind==COND)&&!strcmp(items[j].text,items[i].text))return j;
 return i;
}
static int keys[1025];
#ifdef AUDIO_V
/*audio*/
#endif
static WINDOWPLACEMENT placement={sizeof(placement)};
static void full(HWND hwnd){
 if(GetWindowLongW(hwnd,GWL_STYLE)&WS_CHILD){PostMessageW(GetParent(hwnd),WM_APP+15,0,0);return;}
 DWORD style=GetWindowLongW(hwnd,GWL_STYLE);
 if(style&WS_CAPTION){
  MONITORINFO mi={sizeof(mi)};GetWindowPlacement(hwnd,&placement);GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&mi);
  RECT r=mi.rcMonitor;SetWindowLongW(hwnd,GWL_STYLE,style&~WS_OVERLAPPEDWINDOW);
  SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
 }else{
  SetWindowLongW(hwnd,GWL_STYLE,style|WS_OVERLAPPEDWINDOW);SetWindowPlacement(hwnd,&placement);
  SetWindowPos(hwnd,NULL,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);
 }
}
static void rounded(GraphicsPath &path,RectF area,float r){
 r=fmin(r,fmin(area.Width,area.Height)/2);
 if(r<1){path.AddRectangle(area);return;}
 float d=r*2,x=area.X,y=area.Y,l=x+area.Width-d,t=y+area.Height-d;
 path.AddArc(x,y,d,d,180,90);path.AddArc(l,y,d,d,270,90);
 path.AddArc(l,t,d,d,0,90);path.AddArc(x,t,d,d,90,90);path.CloseFigure();
}
static void draw(int w,int h,int band=-1){
 int bh=band<0?h:min(h,128);
 if(band<0&&!dirty&&vw==w&&vh==h)return;
 bool reset=band>=0||!surface||vw!=w||vh!=h;
 if(reset){
  decodeAtlas(w);
  if(!surface||w>int(surface->GetWidth())||bh>int(surface->GetHeight())||int(surface->GetWidth())>w+256||int(surface->GetHeight())>bh+256){
   delete surface;surface=new Bitmap((w+7)&~7,(bh+7)&~7,
#ifdef AUDIO_V
 PixelFormat24bppRGB
#else
 PixelFormat32bppPARGB
#endif
 );
  }
  vw=w;vh=h;
 }
 dirty=false;
 Graphics g(surface);if(reset)g.Clear(Color(255,8,8,8));
 int layout=-1,width=WIDTH_V,height=HEIGHT_V,threshold=99999;
 for(int j=0;items[j].kind!=DONE;j++)if(items[j].kind==VIEW&&w<=items[j].x&&items[j].x<threshold){
  layout=j;threshold=items[j].x;width=items[j].w;height=items[j].h;
 }
 int active=-1;
#ifdef AUDIO_V

 if(trackRevision!=lastTrackRevision||reset){
  for(int j=0;j<8;j++){
   char keyName[]="row0";keyName[3]+=j;
   int k=channel(keyName);if(k!=1024)state[k]=queuePage*8+j<trackCount;
  }
  int k=channel("hasNext");if(k!=1024)state[k]=queuePage*8+8<trackCount;
  k=channel("hasPrev");if(k!=1024)state[k]=queuePage>0;
 }
#endif
 zoom=fminf(float(w)/width,float(h)/height);
 ox=(w-width*zoom)/2;oy=(h-height*zoom)/2;
 zoomY=zoom;
#ifdef AUDIO_V
 zoom=float(w)/width;zoomY=float(h)/height;ox=oy=0;
#endif
 g.TranslateTransform(ox,oy-max(0,band));g.ScaleTransform(zoom,zoomY);
 g.SetSmoothingMode(SmoothingModeAntiAlias);
 g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
 bool show[18]={true};int depth=0;
 Region damage;damage.MakeEmpty();
 for(int i=0;items[i].kind!=DONE;i++){
  auto &v=items[i];int k=keys[i];
  if(v.kind==VIEW){active=i;visible[i]=false;continue;}
  if(active!=layout){visible[i]=false;continue;}
  if(v.kind==FIN){depth--;continue;}
  if(v.kind==COND){
   show[depth+1]=show[depth]&&(v.a==-1?(hover==i-1&&hover>=0&&keys[hover]==k):state[k]==v.a);depth++;continue;
  }
  bool repaint=visible[i]!=show[depth]||((v.kind==TAP||v.kind==METER)&&(focus==i||prevFocus==i||hover==i||prevHover==i||(v.kind==METER&&previous[k]!=state[k])));
#ifdef AUDIO_V
  if(v.kind==TEXTUAL&&v.text[0]=='$'&&show[depth]&&
     ((revision!=shown&&!strcmp(v.text,"$time"))||trackRevision!=lastTrackRevision))repaint=true;
#endif
  visible[i]=show[depth];
#ifdef AUDIO_V
  if(v.kind==TAP){
   bool enabled=true;
   if(!strcmp(v.text,"track"))enabled=queuePage*8+v.a<=trackCount;
   if(!strcmp(v.text,"older"))enabled=queuePage*8+8<trackCount;
   if(!strcmp(v.text,"newer"))enabled=queuePage>0;
   
   if(!enabled)visible[i]=false;
  }
#endif
  if(repaint&&!reset)damage.Union(RectF(v.x-3,v.y-3,v.w+6,v.h+6));
 }
#ifdef AUDIO_V
 shown=revision;lastTrackRevision=trackRevision;
#endif
 memcpy(previous,state,sizeof state);prevFocus=focus;prevHover=hover;
 if(!reset){
  g.SetClip(&damage);SolidBrush background(Color(255,8,8,8));g.FillRectangle(&background,0,0,width,height);
 }
 for(int i=0;items[i].kind!=DONE;i++){
  Layer &v=items[i];int k=keys[i];
  if(!visible[i]||(!reset&&!damage.IsVisible(RectF(v.x-3,v.y-3,v.w+6,v.h+6))))continue;
  if(band>=0&&((v.y+v.h+5)*zoomY+oy<band||(v.y-5)*zoomY+oy>=band+bh))continue;
  RectF r(v.x,v.y,v.w,v.h);
  SolidBrush ink(Color(v.color));
  if(v.kind==BOX||v.kind==FADE||v.kind==IMAGECELL){
#ifdef AUDIO_V
   if(r.Width==r.Height){
    float side=min(zoom,zoomY)*r.Width;
    r.X+=(r.Width-side/zoom)*.5f;r.Y+=(r.Height-side/zoomY)*.5f;
    r.Width=side/zoom;r.Height=side/zoomY;
   }
#endif
   GraphicsPath path;if(v.w==v.h&&v.a*2>=v.w)path.AddEllipse(r);else rounded(path,r,v.a);
   if(v.kind==BOX)g.FillPath(&ink,&path);
   else if(v.kind==FADE){
    LinearGradientBrush bg(r,Color(v.color),Color(0xff000000u|v.b),LinearGradientModeVertical);g.FillPath(&bg,&path);
   }else if(atlas){
    float sw=atlas->GetWidth()/float(COLUMNS_V),sh=atlas->GetHeight()/float(ROWS_V);
    if(sw==r.Width&&sh==r.Height&&v.a==0){
     g.DrawImage(atlas,r,(v.b%COLUMNS_V)*sw,(v.b/COLUMNS_V)*sh,sw,sh,UnitPixel);
    }else{
    float aspect=fminf((sw>6?sw-5:sw)/r.Width,(sh>6?sh-5:sh)/r.Height);
    float x=(v.b%COLUMNS_V+0.5f)*sw,y=(v.b/COLUMNS_V+0.5f)*sh;
    GraphicsState save=g.Save();g.SetClip(&path,CombineModeIntersect);
    g.DrawImage(atlas,r,x-r.Width*aspect/2,y-r.Height*aspect/2,r.Width*aspect,r.Height*aspect,UnitPixel);
    g.Restore(save);}
   }
  }else if(v.kind==TEXTUAL||v.kind==ICONIC){
   WCHAR text[520]={};bool icon=v.kind==ICONIC;
   if(icon)text[0]=(WCHAR)strtol(v.text,nullptr,16);else MultiByteToWideChar(CP_UTF8,0,v.text,-1,text,520);
#ifdef AUDIO_V
   if(!icon&&v.text[0]=='$')musicText(v.text,text);
#endif
   auto fontState=g.Save();
#ifdef AUDIO_V
   float em=min(zoom,zoomY);
   float size=max(em*v.a,min(12.f,v.h*zoomY*.80f));
   if(icon)size=em*v.a;
   g.ResetTransform();if(band>=0)g.TranslateTransform(0.f,-float(band));r=RectF(round(v.x*zoom),round(v.y*zoomY),round(v.w*zoom),round(v.h*zoomY));
#else
   float size=v.a;
#endif
#ifdef AUDIO_V
   if(icon&&(text[0]==0xe768||text[0]==0xe769||text[0]==0xe892||text[0]==0xe893)){
    auto code=text[0];
    g.TranslateTransform(r.X+r.Width/2,r.Y+r.Height/2);
    float scale=size/18.f;
    g.ScaleTransform(code==0xe892?-scale:scale,scale);
    if(code==0xe769){
     g.FillRectangle(&ink,-6,-8,4,16);g.FillRectangle(&ink,2,-8,4,16);
    }else{
     bool skip=code!=0xe768;
     if(skip)g.FillRectangle(&ink,6,-8,2,16);
     int left=skip?-8:-5;
     Point pts[]={{left,-8},{skip?6:9,0},{left,8}};
     g.FillPolygon(&ink,pts,3);
    }
    g.Restore(fontState);continue;
   }
   Font font(icon?L"Segoe Fluent Icons":textFace(v.b>=600),size,!icon&&(v.b>=700||(faceId&&v.b>=600))?FontStyleBold:FontStyleRegular,UnitPixel);
#else
   Font font(icon?L"Segoe Fluent Icons":v.b==600?L"Segoe UI Semibold":L"Segoe UI",size,v.b>=700?FontStyleBold:FontStyleRegular,UnitPixel);
#endif
   StringFormat fmt(StringFormat::GenericTypographic());fmt.SetFormatFlags(StringFormatFlagsNoWrap);
   fmt.SetTrimming(StringTrimmingEllipsisCharacter);fmt.SetAlignment((icon||!strcmp(v.text,"VF"))?StringAlignmentCenter:StringAlignmentNear);
   fmt.SetLineAlignment(StringAlignmentCenter);
   g.DrawString(text,-1,&font,r,&fmt,&ink);g.Restore(fontState);
  }else if(v.kind==METER){
   float y=v.y+v.h/2,end=v.x+v.w*state[k]/100.f;
   Pen track(Color(255,77,77,77),4),fill(hover==i?Color(255,30,215,96):Color(255,245,245,245),4);
   track.SetLineCap(LineCapRound,LineCapRound,DashCapFlat);fill.SetLineCap(LineCapRound,LineCapRound,DashCapFlat);
   g.DrawLine(&track,float(v.x),y,float(v.x+v.w),y);g.DrawLine(&fill,float(v.x),y,end,y);
   if(hover==i||drag==i){
    SolidBrush handle(Color(255,255,255,255));
    float rx=6*min(zoom,zoomY)/zoom,ry=6*min(zoom,zoomY)/zoomY;
    g.FillEllipse(&handle,end-rx,y-ry,2*rx,2*ry);
   }
  }
#ifdef AUDIO_V
  if(v.kind==TAP&&hover==i&&v.w>100&&v.h>=44){GraphicsPath p;rounded(p,r,v.h==48?24:6);SolidBrush tint(Color(14,255,255,255));g.FillPath(&tint,&p);}
#endif
  if(focus==i){Pen p(Color(255,30,215,96),2.f);g.DrawLine(&p,r.X+4,r.GetBottom()-2,r.GetRight()-4,r.GetBottom()-2);}
 }
}
static int hit(float x,float y){
 x=(x-ox)/zoom;y=(y-oy)/zoomY;int picked=-1;
 for(int i=0;items[i].kind!=DONE;i++){
  Layer &v=items[i];if(visible[i]&&(v.kind==TAP||v.kind==METER)&&x>=v.x&&y>=v.y&&x<v.x+v.w&&y<v.y+v.h)picked=i;
 }
 return picked;
}
static void refresh(HWND hwnd){
#ifdef AUDIO_V
 static int oldTrack=-1,oldMode=-1;
 if(oldTrack!=trackRevision||oldMode!=state[playing]){
  oldTrack=trackRevision;oldMode=state[playing];syncButtons();
 }
#endif
 dirty=true;InvalidateRect(hwnd,NULL,FALSE);
}
#ifdef AUDIO_V
static void compactLibrary(){
 int k=channel("compact");if(k==1024)return;
 state[k]^=1;
 WritePrivateProfileStringW(L"Display",L"Compact",state[k]?L"1":L"0",preferences.c_str());
 if(!library||!IsWindowVisible(library))visitPage(0);
 fitLibrary();refresh(owner);
}
static Text selectionText(){
 Text out;
 if(results&&IsWindowVisible(results))for(int i=ListView_GetNextItem(results,-1,LVNI_SELECTED);i>=0&&i<int(shownSongs.size());i=ListView_GetNextItem(results,i,LVNI_SELECTED))
  out+=atSong(shownSongs[i]).path+L"\r\n";
 return out;
}
static void copyTracks(){
 auto text=selectionText();if(text.empty())return;
 size_t bytes=(text.size()+1)*sizeof(WCHAR);
 HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!mem)return;
 void* data=GlobalLock(mem);if(!data){GlobalFree(mem);return;}
 memcpy(data,text.c_str(),bytes);GlobalUnlock(mem);
 if(OpenClipboard(owner)){if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem))mem=NULL;CloseClipboard();}
 if(mem)GlobalFree(mem);
}
static void playlist(bool save,bool album=false){
 Text text;
 if(save){
  text=selectionText();
  if(text.empty()){MessageBoxW(owner,L"Select tracks first. Ctrl+A selects all results.",L"New playlist",MB_OK);return;}
 }
 WCHAR file[1024]={};OPENFILENAMEW of={sizeof(of)};of.hwndOwner=owner;of.lpstrFile=file;of.nMaxFile=1024;
 of.lpstrTitle=album?(save?L"Create local album from selection":L"Browse local album"):(save?L"Create playlist from selection":L"Play playlist");
 of.lpstrFilter=L"UTF-8 playlist\0*.m3u8\0\0";of.lpstrDefExt=L"m3u8";
 of.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 if(!(save?GetSaveFileNameW(&of):GetOpenFileNameW(&of)))return;
 if(wcslen(file)<6||_wcsicmp(file+wcslen(file)-5,L".m3u8")){MessageBoxW(owner,L"Choose an .m3u8 file.",L"Playlist",MB_OK);return;}
 if(save){
  int size=WideCharToMultiByte(CP_UTF8,0,text.data(),text.size(),NULL,0,NULL,NULL);
  std::string bytes(size,0);WideCharToMultiByte(CP_UTF8,0,text.data(),text.size(),bytes.data(),size,NULL,NULL);
  Text tmp=Text(file)+L".tmp";
  HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  if(f!=INVALID_HANDLE_VALUE){
   DWORD n=0;bool ok=size&&WriteFile(f,bytes.data(),size,&n,NULL)&&n==size;CloseHandle(f);
   if(ok&&MoveFileExW(tmp.c_str(),file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return;
   DeleteFileW(tmp.c_str());
  }
  MessageBoxW(owner,L"Cannot save playlist.",L"VayFy",MB_ICONWARNING);return;
 }
 FILE* f=_wfopen(file,L"rb");if(!f)return;
 std::vector<Text> list;char line[4096];WCHAR path[4096];
 while(fgets(line,sizeof(line),f)&&list.size()<100000){
  line[strcspn(line,"\r\n")]=0;
  if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,line,-1,path,4096))continue;
  auto it=songIndex.find(lower(path+(*path==0xfeff)));
  if(it!=songIndex.end())list.push_back(songs[it->second].path);
 }
 fclose(f);
 if(list.empty()){MessageBoxW(owner,L"No indexed tracks found. Add the music folder first.",L"Playlist",MB_OK);return;}
 if(album){
  albumName=baseName(file);albumName.resize(albumName.size()-5);
  albumTracks.clear();
  for(auto& path:list)albumTracks.emplace(path,int(albumTracks.size()));
  visitPage(4);return;
 }
 paths.swap(list);trackCount=paths.size();
 if(loadTrack(0)){libraryQueue=false;visitPage(-1);}
 else{paths.swap(list);trackCount=paths.size();}
}
static void musicMenu(HWND hwnd,bool settings){
 HMENU menu=CreatePopupMenu();
 if(!settings){
  AppendMenuW(menu,MF_STRING,1,L"Open audio...\tCtrl+O");
  AppendMenuW(menu,MF_STRING,2,L"Your Library\tCtrl+L");
  AppendMenuW(menu,MF_STRING,3,L"Liked Songs");
  AppendMenuW(menu,MF_STRING,4,L"Recently played");
  AppendMenuW(menu,MF_SEPARATOR,0,NULL);
 }
 AppendMenuW(menu,MF_STRING|(state[shuffleKey]?MF_CHECKED:0),5,L"Shuffle");
 AppendMenuW(menu,MF_STRING|(state[repeatKey]?MF_CHECKED:0),6,L"Repeat track");
 AppendMenuW(menu,MF_STRING|(state[volumeKey]==0?MF_CHECKED:0),7,L"Mute");
 AppendMenuW(menu,MF_STRING,8,L"Full screen\tF11");
 AppendMenuW(menu,MF_STRING,9,L"Clear listening history");
 HMENU eq=CreatePopupMenu();
 for(int i=0;i<5;++i)AppendMenuW(eq,MF_STRING|(i==eqMode?MF_CHECKED:0),40+i,presets[i]);
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)eq,L"Equalizer (WAV, MP3, OGG)");
 AppendMenuW(menu,MF_STRING,31,L"Compact library\tCtrl+B");
 AppendMenuW(menu,MF_STRING,32,L"Save selection as playlist...\tCtrl+N");
 AppendMenuW(menu,MF_STRING,33,L"Play saved playlist...");
 HMENU duration=CreatePopupMenu();
 for(int n:{0,5,10,30,60,120})AppendMenuW(duration,MF_STRING|(minimumSeconds==n?MF_CHECKED:0),300+n,n?(std::to_wstring(n)+L" seconds").c_str():L"Any length");
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)duration,L"Minimum length (rescan for shorter tracks)");
 HMENU fonts=CreatePopupMenu(),sync=CreatePopupMenu();
 for(int i=0;i<5;i++)AppendMenuW(fonts,MF_STRING|(i==faceId?MF_CHECKED:0),20+i,faces[i]);
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)fonts,L"Interface font");
 for(int i:{0,40,120})AppendMenuW(sync,MF_STRING|(interval==i?MF_CHECKED:0),100+i,i==0?L"Off":i==40?L"40 seconds":L"2 minutes");
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)sync,L"Check saved library for updates");
 POINT pt;GetCursorPos(&pt);stylePopup(menu);int pick=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,NULL);DestroyMenu(menu);
 if(pick>=40&&pick<=44&&eqMode!=pick-40){
  if(player&&!supportsEQ(paths[trackIndex].c_str())){eqMode=pick-40;return;}
  int previous=eqMode;eqMode=pick-40;
  if(player){
   bool running=state[playing];auto position=current100ns;
   if(!loadTrack(trackIndex,false,true)){
    eqMode=previous;MessageBoxW(hwnd,L"This format or audio device cannot use the selected equalizer.",L"VayFy",MB_ICONINFORMATION);return;
   }
   if(!running)play(false);jump(position);
  }
  return;
 }
 if(pick==31){compactLibrary();return;}
 if(pick==32||pick==33){playlist(pick==32);return;}
 if(pick>=300&&pick<=420){
  if(!WritePrivateProfileStringW(L"Library",L"MinimumSeconds",std::to_wstring(pick-300).c_str(),preferences.c_str())){MessageBoxW(hwnd,L"Cannot save minimum length.",L"VayFy",MB_ICONWARNING);return;}
  minimumSeconds=pick-300;if(library)filterSongs(false);return;
 }
 if(pick>=20&&pick<=24){
  if(!WritePrivateProfileStringW(L"Display",L"Font",std::to_wstring(pick-20).c_str(),preferences.c_str())){
   MessageBoxW(hwnd,L"Cannot save font in this folder.",L"VayFy",MB_ICONWARNING);return;
  }
  faceId=pick-20;
  if(library){
   HFONT next=CreateFontW(-15,0,0,0,500,0,0,0,DEFAULT_CHARSET,0,0,5,0,textFace(false));
   if(next){
    for(HWND child=GetWindow(library,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))
     SendMessageW(child,WM_SETFONT,(WPARAM)next,TRUE);
    if(globalEdit)SendMessageW(globalEdit,WM_SETFONT,(WPARAM)next,TRUE);DeleteObject(libraryFont);libraryFont=next;
   }
   RedrawWindow(library,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
  }
  vw=0;dirty=true;InvalidateRect(hwnd,NULL,FALSE);return;
 }
 if(pick==100||pick==140||pick==220){
  if(!WritePrivateProfileStringW(L"Library",L"MergeSeconds",std::to_wstring(pick-100).c_str(),preferences.c_str())){
   MessageBoxW(hwnd,L"Cannot save interval.",L"VayFy",MB_ICONWARNING);return;
  }
  interval=pick-100;KillTimer(hwnd,73);if(interval)SetTimer(hwnd,73,interval*1000,NULL);
  return;
 }
 switch(pick){
 case 1:choose();break;
 case 2:case 3:case 4:visitPage(pick-2);break;
 case 5:state[shuffleKey]^=1;break;
 case 6:state[repeatKey]^=1;break;
 case 7:state[volumeKey]=state[volumeKey]?0:68;level();break;
 case 8:full(hwnd);break;
 case 9:if(MessageBoxW(hwnd,L"Clear recent plays? Your files and likes are kept.",L"VayFy",MB_YESNO)==IDYES){recent.clear();history(true);if(library)filterSongs(false);}break;
 }
}
#endif
static void trigger(HWND hwnd,int i,float x){
 auto &v=items[i];int &value=state[keys[i]];
 if(!strcmp(v.text,"fullscreen")){full(hwnd);return;}
#ifdef AUDIO_V
 if(!strcmp(v.text,"menu")||!strcmp(v.text,"settings")){musicMenu(hwnd,v.text[0]=='s');return;}
 if(!strcmp(v.text,"like")){if(player)likeTrack();else showLibrary(1);return;}
 if(!strcmp(v.text,"mute")){static int saved=68;int& vol=state[volumeKey];if(vol){saved=vol;vol=0;}else vol=saved;level();return;}
 if(!strcmp(v.text,"backPage")||!strcmp(v.text,"forwardPage")){navigatePage(v.text[0]=='f');return;}
 if(!strcmp(v.text,"liked")){visitPage(1);return;}
 if(!strcmp(v.text,"recent")){visitPage(2);return;}
 if(!strcmp(v.text,"artists")||!strcmp(v.text,"albums")){visitPage(0,v.text[1]=='r'?1:2);return;}
 if(!strcmp(v.text,"queueView")){if(trackCount)visitPage(-1);else visitPage(0);return;}
 if(!strcmp(v.text,"home")){visitPage(3);return;}
 if(!strcmp(v.text,"compact")){compactLibrary();return;}
 if(!strcmp(v.text,"create")){
  HMENU menu=CreatePopupMenu();
  AppendMenuW(menu,MF_STRING,1,L"Add audio files...");
  AppendMenuW(menu,MF_STRING,4,L"Add or create folder...");
  AppendMenuW(menu,MF_STRING,5,L"Create local album from selection...");
  AppendMenuW(menu,MF_STRING,6,L"Browse local album...");
  AppendMenuW(menu,MF_STRING,2,L"Save selection as playlist...\tCtrl+N");
  AppendMenuW(menu,MF_STRING,3,L"Play saved playlist...");
  POINT pt;GetCursorPos(&pt);stylePopup(menu);int pick=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,NULL);DestroyMenu(menu);
  if(pick==1){if(!library||!IsWindowVisible(library))visitPage(0);choose(false);}
  if(pick==5||pick==6)playlist(pick==5,true);
  if(pick==4){if(!library||!IsWindowVisible(library))visitPage(0);folderPicker();}
  if(pick==2||pick==3)playlist(pick==2);
  return;
 }
 if(!strcmp(v.text,"add")){if(!library||!IsWindowVisible(library))showLibrary();choose(false);return;}
 if(trackCount&&(!strcmp(v.text,"older")||!strcmp(v.text,"newer"))){
  queuePage=max(0,min((trackCount-1)/8,queuePage+(!strcmp(v.text,"older")?1:-1)));
  trackRevision++;return;
 }
 if(trackCount&&!strcmp(v.text,"track")&&v.a>0){int id=queuePage*8+v.a-1;if(id<trackCount){if(player&&id==trackIndex)toggle();else loadTrack(id);}return;}
 if(trackCount&&!strcmp(v.text,"song")&&v.a>0){loadTrack((v.a-1)%trackCount);return;}
 if(!strcmp(v.text,"search")){
  if(!library||!IsWindowVisible(library))visitPage(0);
  filterSongs(false);
  HWND target=IsWindowVisible(globalEdit)?globalEdit:searchField;SetFocus(target);SendMessageW(target,EM_SETSEL,0,-1);return;
 }
 if(!strcmp(v.text,"library")||!strcmp(v.text,"playlists")){visitPage(0);return;}
 if(!strcmp(v.text,"open")){choose();return;}
 if(!strcmp(v.text,"playing")){
  if(!player&&library&&IsWindowVisible(library)&&!shownSongs.empty())playSelection();
  else toggle();return;
 }
 if(!strcmp(v.text,"next")||!strcmp(v.text,"previous")){advance(!strcmp(v.text,"next")?1:-1);return;}
#endif
 if(v.kind==METER)value=(int)fmax(0,fmin(100,((x-ox)/zoom-v.x)*100/v.w));
 else if(v.kind==TAP){
  if(v.a<0)value=(value+v.b+(v.a==-1?1:-1))%v.b;
  else value=v.a?v.a:value^1;
 }
}
static void commit(int i){
#ifdef AUDIO_V
 if(i>=0&&keys[i]==seekKey)jump(state[seekKey]*length100ns/100);
 if(i>=0&&keys[i]==volumeKey)level();
#endif
}
static void updateHover(HWND hwnd,int next){
 int before=hover;hover=next;
#ifdef AUDIO_V
 dirty=true;
 for(int i:{before,next})if(i>=0){
  auto &v=items[i];
  RECT r={LONG(ox+v.x*zoom)-6,LONG(oy+v.y*zoomY)-6,LONG(ox+(v.x+v.w)*zoom)+6,LONG(oy+(v.y+v.h)*zoomY)+6};
  InvalidateRect(hwnd,&r,FALSE);
 }
#else
 refresh(hwnd);
#endif
}
static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM a,LPARAM b){
 switch(msg){
#ifdef AUDIO_V
 case WM_DRAWITEM:case WM_MEASUREITEM:if(popupMessage(msg,b))return TRUE;break;
 case WM_GETMINMAXINFO:if(library&&(GetWindowLongW(library,GWL_STYLE)&WS_CHILD)){((MINMAXINFO*)b)->ptMinTrackSize={710,535};return 0;}break;
 case WM_CLOSE:if(scanner&&library){cancelled=true;publishTracks();if(accepted&&activeScan)rememberSource(activeScan->source);persistLibrary();}break;
 case WM_SIZE:fitLibrary();fitSearch();break;
 case WM_CTLCOLOREDIT:if(globalEdit&&(HWND)b==globalEdit){
  SetBkColor((HDC)a,RGB(32,32,32));SetTextColor((HDC)a,RGB(250,250,250));
  SetDCBrushColor((HDC)a,RGB(32,32,32));return (LRESULT)GetStockObject(DC_BRUSH);
 }break;
 case WM_COMMAND:if(globalEdit&&(HWND)b==globalEdit&&HIWORD(a)==EN_CHANGE&&!copyingQuery){
  WCHAR value[512]={};GetWindowTextW(globalEdit,value,512);
  copyingQuery=true;
  if(!library||!IsWindowVisible(library))visitPage(0);
  SetWindowTextW(searchField,value);
  copyingQuery=false;SetFocus(globalEdit);return 0;
 }break;
 case WM_TIMER:if(a==73){
  if(!scanner&&library&&cacheStamp!=fileStamp(cache)&&mergeLatest())filterSongs(true);
  return 0;
 }if(a==32&&drag<0){
  int last=state[seekKey],old=revision,mode=state[playing],songRevision=trackRevision;tick();
  if(mode!=state[playing]||songRevision!=trackRevision||vw<850)refresh(hwnd);
    else if(last!=state[seekKey]||old!=revision){
     RECT bar={0,MulDiv(vh,805,900),vw,vh};dirty=true;InvalidateRect(hwnd,&bar,FALSE);
    }
 }return 0;
 case WM_DROPFILES:{
  HDROP drop=(HDROP)a;std::vector<Text> chosen;Text folder;
  UINT count=DragQueryFileW(drop,0xffffffff,NULL,0);
  for(UINT i=0;i<count;i++){
   WCHAR path[MAX_PATH]={};
   if(DragQueryFileW(drop,i,NULL,0)>=MAX_PATH||!DragQueryFileW(drop,i,path,MAX_PATH))continue;
   DWORD attrs=GetFileAttributesW(path);if(attrs==INVALID_FILE_ATTRIBUTES)continue;
   if(attrs&FILE_ATTRIBUTE_DIRECTORY){if(!folder.empty())folder+=L"|";folder+=path;}
   else chosen.emplace_back(path);
  }
  DragFinish(drop);
  if(!chosen.empty())importFiles(std::move(chosen),false);
  if(!folder.empty()){showLibrary();startScan(folder);}
  refresh(hwnd);return 0;}
 case WM_APPCOMMAND:
  switch(GET_APPCOMMAND_LPARAM(b)){
   case APPCOMMAND_MEDIA_PLAY_PAUSE:toggle();break;
   case APPCOMMAND_MEDIA_NEXTTRACK:advance(1);break;
   case APPCOMMAND_MEDIA_PREVIOUSTRACK:advance(-1);break;
   default:return DefWindowProcW(hwnd,msg,a,b);
  }refresh(hwnd);return TRUE;
#endif
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);RECT r;GetClientRect(hwnd,&r);
#ifdef AUDIO_V
  if(r.right&&r.bottom){
   Graphics screen(dc);
   for(int top=ps.rcPaint.top;top<ps.rcPaint.bottom;top+=128){
    int height=min(128,int(ps.rcPaint.bottom)-top);
    draw(r.right,r.bottom,top);
    screen.DrawImage(surface,0,top,0,0,int(r.right),height,UnitPixel);
   }
  }
#else
  if(r.right&&r.bottom){draw(r.right,r.bottom);Graphics g(dc);g.DrawImage(surface,int(ps.rcPaint.left),ps.rcPaint.top,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,UnitPixel);}
#endif
  EndPaint(hwnd,&ps);return 0;}
 case WM_MOUSEMOVE:{
  int x=GET_X_LPARAM(b),i=hit(x,GET_Y_LPARAM(b));
  if(i>=0)SetCursor(LoadCursorW(NULL,IDC_HAND));
  if(drag>=0){trigger(hwnd,drag,x);refresh(hwnd);}
  if(i!=hover){updateHover(hwnd,i);TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,hwnd};TrackMouseEvent(&e);}
  return 0;}
 case WM_MOUSELEAVE:updateHover(hwnd,-1);return 0;
 case WM_LBUTTONDOWN:{
  int i=hit(GET_X_LPARAM(b),GET_Y_LPARAM(b));SetFocus(hwnd);focus=-1;
  if(i>=0){trigger(hwnd,i,GET_X_LPARAM(b));if(items[i].kind==METER){drag=i;SetCapture(hwnd);}refresh(hwnd);}return 0;}
 case WM_LBUTTONUP:if(drag>=0){commit(drag);ReleaseCapture();}return 0;
 case WM_CAPTURECHANGED:drag=-1;refresh(hwnd);return 0;
 case WM_KEYDOWN:
  if(a==VK_F11||(a==VK_ESCAPE&&!(GetWindowLongW(hwnd,GWL_STYLE)&WS_CAPTION))){full(hwnd);return 0;}
#ifdef AUDIO_V
  if(a=='L'&&GetKeyState(VK_CONTROL)<0){showLibrary();return 0;}
  if(a=='O'&&GetKeyState(VK_CONTROL)<0){choose();refresh(hwnd);return 0;}
  if(a==VK_SPACE&&focus<0){if(player)toggle();else playFirstAvailable();refresh(hwnd);return 0;}
  if((a==VK_LEFT||a==VK_RIGHT)&&focus<0){jump(current100ns+(a==VK_RIGHT?50000000:-50000000));refresh(hwnd);return 0;}
#endif
  if(a==VK_TAB){
   int j=focus+1;
   for(int attempts=0;attempts<1026;attempts++){
    if(items[j].kind==DONE)j=0;
    if(visible[j]&&(items[j].kind==TAP||items[j].kind==METER)){focus=j;break;}j++;
   }
  }else if(focus>=0&&visible[focus]){
   if(items[focus].kind==METER){int &val=state[keys[focus]];val=max(0,min(100,val+(a==VK_RIGHT?5:a==VK_LEFT?-5:0)));commit(focus);}
   else if(a==VK_SPACE||a==VK_RETURN)trigger(hwnd,focus,0);
  }
  refresh(hwnd);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(hwnd,msg,a,b);
}
static unsigned checksum(){
 Rect region(0,0,vw,vh);BitmapData buffer={};unsigned h=2166136261u;
 if(surface->LockBits(&region,ImageLockModeRead,PixelFormat32bppPARGB,&buffer)!=Ok)return 0;
 for(int j=0;j<vh;j++){
  unsigned* row=(unsigned*)((BYTE*)buffer.Scan0+j*buffer.Stride);
  for(int i=0;i<vw;i++)h=(h^row[i])*16777619u;
 }
 surface->UnlockBits(&buffer);return h;
}
static int mainView(HINSTANCE inst,LPSTR line,int show){
 application=inst;sourceImage=FindResourceW(inst,MAKEINTRESOURCEW(111),RT_RCDATA);
#ifdef ATLAS_NAME
 if(!decodeAtlas(WIDTH_V)){
  if(!strcmp(line,"--smoke"))return 4;
  MessageBoxW(NULL,L"Extract the artwork file beside the player and try again.",L"Missing or invalid artwork",MB_ICONERROR);return 4;
 }
#endif
 if(sourceImage&&line[0]&&!strncmp(line,"--smoke",7)&&!decodeAtlas(WIDTH_V))return 4;
 int controls=0;
 for(int i=0;items[i].kind!=DONE;i++){
  keys[i]=key(i);if(items[i].kind==INITVAL||items[i].kind==METER)state[keys[i]]=items[i].a;
  if(items[i].kind==TAP||items[i].kind==METER)controls++;
 }
#ifdef AUDIO_V
 playing=channel("playing");volumeKey=channel("volume");seekKey=channel("seek");repeatKey=channel("repeat");shuffleKey=channel("shuffle");
 if(playing==1024)playing=1025;
 if(volumeKey==1024){volumeKey=1026;state[volumeKey]=68;}
 if(seekKey==1024)seekKey=1027;
 if(repeatKey==1024)repeatKey=1028;
 if(shuffleKey==1024)shuffleKey=1029;
 cacheLocation();loadPreferences();
 if(!strncmp(line,"--scan-test ",12)){
  int count;LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&count);if(count!=3)return 40;
  Scan job{args[2]};LocalFree(args);scanDirectory(job);
  printf("Examined %u accepted %u\n",checkedFiles.load(),accepted.load());
  cache+=L".test";if(!storeLibrary(job)||!restoreLibrary()||songs.size()!=job.found.size())return 41;
  for(auto& s:songs)printf("time %llu\n",s.seconds);
  return 0;
 }
 if(!strncmp(line,"--eq-test ",10))eqMode=1;
 if(eqMode||!strncmp(line,"--audio-test ",13)){
  int count;LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&count);
  int code=count==3?testAudio(args[2]):31;LocalFree(args);return code;
 }
#endif
 if(!strcmp(line,"--bench")){
  draw(WIDTH_V,HEIGHT_V);
  LARGE_INTEGER f,a,b;QueryPerformanceFrequency(&f);
  int meter=-1;for(int i=0;items[i].kind!=DONE;i++)if(items[i].kind==METER){meter=i;break;}
  if(meter<0)return 8;
  QueryPerformanceCounter(&a);
  for(int j=0;j<100;j++){state[keys[meter]]=j;dirty=true;draw(WIDTH_V,HEIGHT_V);}
  QueryPerformanceCounter(&b);printf("Slider repaint %.3f ms\n",10.0*(b.QuadPart-a.QuadPart)/f.QuadPart);return 0;
 }
 if(!strcmp(line,"--smoke")){
  draw(WIDTH_V,HEIGHT_V);
  if(surface->GetLastStatus()!=Ok)return 5;
  unsigned base=checksum();int checked=0;
  for(int i=1;items[i].kind!=DONE;i++)if(items[i].kind==COND&&items[i].a==-1&&visible[i-1]){
   hover=i-1;dirty=true;draw(WIDTH_V,HEIGHT_V);unsigned after=checksum();
   if(after==base||!after){printf("Missing hover response %d\n",i);return 9;}
   hover=-1;dirty=true;draw(WIDTH_V,HEIGHT_V);
   if(checksum()!=base){printf("Failed restore %d\n",i);return 10;}
   checked++;
  }
  for(int i=0;items[i].kind!=DONE;i++)if(items[i].kind==VIEW){
   draw(items[i].w,items[i].h);if(!checksum())return 11;
  }
  printf("Hover cycles %d\n",checked);
  printf("Native canvas %d x %d, %d controls, %u atlas pixels\n",WIDTH_V,HEIGHT_V,controls,atlas?atlas->GetWidth()*atlas->GetHeight():0);
  return 0;
 }
 WNDCLASSW wc={};wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.style=CS_HREDRAW|CS_VREDRAW;wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.lpszClassName=L"VayGraphics";RegisterClassW(&wc);
 HWND host=NULL;
 if(!strncmp(line,"--embed ",8)){
  host=(HWND)(UINT_PTR)strtoull(line+8,NULL,10);WCHAR klass[32]={};GetClassNameW(host,klass,32);
  if(wcscmp(klass,L"VayNative"))return 4;
 }
 HWND hwnd=CreateWindowW(wc.lpszClassName,L"VAY  /  Canvas",WS_CLIPCHILDREN|(host?WS_CHILD:WS_OVERLAPPEDWINDOW),host?0:CW_USEDEFAULT,host?0:CW_USEDEFAULT,host?1:min(GetSystemMetrics(SM_CXSCREEN)-40,WIDTH_V+16),host?1:min(GetSystemMetrics(SM_CYSCREEN)-80,HEIGHT_V+39),host,NULL,inst,NULL);
 if(!hwnd)return 1;
#ifdef AUDIO_V
 for(int type:{ICON_SMALL,ICON_BIG}){
  int side=GetSystemMetrics(type==ICON_SMALL?SM_CXSMICON:SM_CXICON);
  auto icon=LoadImageW(inst,MAKEINTRESOURCEW(1),IMAGE_ICON,side,side,LR_SHARED);
  if(icon)SendMessageW(hwnd,WM_SETICON,type,(LPARAM)icon);
 }
 SetWindowTextW(hwnd,L"VayFy");owner=hwnd;if(interval)SetTimer(hwnd,73,interval*1000,NULL);history(false);DragAcceptFiles(hwnd,TRUE);
 if(!host&&channel("row0")!=1024){
  globalEdit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,hwnd,(HMENU)740,inst,NULL);
  SendMessageW(globalEdit,EM_SETLIMITTEXT,511,0);
  SendMessageW(globalEdit,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
  SetWindowSubclass(globalEdit,searchProc,3,0);fitSearch();
 }
#endif
 if(!host)ShowWindow(hwnd,show);
#ifdef AUDIO_V
 if(!*line){restoreLibrary();if(channel("loaded")!=1024&&channel("row0")!=1024)showLibrary();}
 if(host||*line)restoreLibrary();
 if(!host&&*line){
  int count=0;LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&count);
  if(args){
   if(count==3&&!wcscmp(args[1],L"--folder")){showLibrary();startScan(args[2]);}
   else{
    bool queue=count>1&&!wcscmp(args[1],L"--enqueue");
    bool add=count>1&&!wcscmp(args[1],L"--add");
    for(int j=(queue||add||(count>1&&!wcscmp(args[1],L"--play")))?2:1;j<count;j++){
     WCHAR path[MAX_PATH]={};DWORD n=GetFullPathNameW(args[j],MAX_PATH,path,NULL);
     if(n&&n<MAX_PATH)addTrack(path);
    }
    if(add&&trackCount){showLibrary();importFiles(paths,false);}
    if(queue||add){showLibrary();refresh(hwnd);}
    else if(trackCount){loadTrack(0);refresh(hwnd);}
   }
   LocalFree(args);
  }
 }
#endif
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){
#ifdef AUDIO_V
 if(msg.message==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0){
  if(msg.wParam=='B'){compactLibrary();continue;}
  if(msg.wParam=='N'){playlist(true);continue;}
  if(msg.wParam=='L'){visitPage(0);continue;}
  if(msg.wParam=='O'){choose();refresh(owner);continue;}
  if(msg.wParam=='A'){
   if(msg.hwnd==globalEdit||msg.hwnd==searchField){SendMessageW(msg.hwnd,EM_SETSEL,0,-1);continue;}
   if(results&&IsWindowVisible(results)){SetFocus(results);ListView_SetItemState(results,-1,LVIS_SELECTED,LVIS_SELECTED);continue;}
  }
  if(msg.wParam=='C'&&msg.hwnd==results){copyTracks();continue;}
 }
 if(globalEdit&&msg.hwnd==globalEdit&&msg.message==WM_KEYDOWN){
  if(msg.wParam==VK_ESCAPE){SetWindowTextW(globalEdit,L"");SetFocus(hwnd);continue;}
  if(msg.wParam==VK_RETURN){
   if(!library||!IsWindowVisible(library))visitPage(0);
   KillTimer(library,2);filterSongs(false);
   if(!shownSongs.empty()){
    ListView_SetItemState(results,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_EnsureVisible(results,0,FALSE);SetFocus(results);
   }
   continue;
  }
 }
 if(msg.message==WM_KEYDOWN&&msg.wParam=='F' &&GetKeyState(VK_CONTROL)<0){
  if(!library||!IsWindowVisible(library))visitPage(0);
  filterSongs(false);HWND target=IsWindowVisible(globalEdit)?globalEdit:searchField;SetFocus(target);SendMessageW(target,EM_SETSEL,0,-1);continue;
 }
 if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE&&msg.hwnd==searchField&&GetWindowTextLengthW(searchField)){SetWindowTextW(searchField,L"");continue;}
 if(msg.message==WM_SYSKEYDOWN&&GetKeyState(VK_MENU)<0&&(msg.wParam==VK_LEFT||msg.wParam==VK_RIGHT)){navigatePage(msg.wParam==VK_RIGHT);continue;}
 if(library&&IsWindowVisible(library)&&(msg.hwnd==library||IsChild(library,msg.hwnd))){
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_F11){full(hwnd);continue;}
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){ShowWindow(library,SW_HIDE);SetFocus(owner);continue;}
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_SPACE&&msg.hwnd==results){if(player)toggle();else playSelection();refresh(owner);continue;}
  if(msg.message==WM_KEYDOWN&&msg.wParam=='O'&&GetKeyState(VK_CONTROL)<0){choose();refresh(owner);continue;}
  if(msg.message==WM_KEYDOWN&&msg.wParam=='F'&&GetKeyState(VK_CONTROL)<0){HWND target=IsWindowVisible(globalEdit)?globalEdit:searchField;SetFocus(target);SendMessageW(target,EM_SETSEL,0,-1);continue;}
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN&&msg.hwnd==searchField){
   filterSongs(false);if(!shownSongs.empty()){ListView_SetItemState(results,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);SetFocus(results);}continue;
  }
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN&&msg.hwnd==results){playSelection();continue;}
  if(IsDialogMessageW(library,&msg))continue;
 }
#endif
 TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR line,int show){
 SetProcessDPIAware();GdiplusStartupInput settings;ULONG_PTR token;
 if(GdiplusStartup(&token,&settings,NULL)!=Ok)return 1;
 CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
 int rc=mainView(inst,line,show);
#ifdef AUDIO_V
 cancelled=true;if(scanner){WaitForSingleObject(scanner,INFINITE);CloseHandle(scanner);}
 unload();
#endif
 delete atlas;delete surface;GdiplusShutdown(token);CoUninitialize();return rc;
}






