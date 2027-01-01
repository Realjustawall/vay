#include <mfplay.h>
#include <gdiplus.h>
static IMFPMediaPlayer *player;
static HWND preview;
static W scratch;
static HBITMAP image;
static int mediaIndex=-1;
static void closeMedia(){
 if(player){player->Shutdown();player->Release();player=nullptr;}
 if(image){if(IsWindow(preview))SendMessageW(preview,STM_SETIMAGE,IMAGE_BITMAP,0);DeleteObject(image);image=nullptr;}
 if(!scratch.empty()){DeleteFileW(scratch.c_str());scratch.clear();}
 mediaIndex=-1;
}
static W materialize(int i,int poster=0){
 auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(1002+i*2+poster),MAKEINTRESOURCEW(10));
 guard(res,L"Missing embedded media");auto len=SizeofResource(nullptr,res);
 auto bytes=LockResource(LoadResource(nullptr,res));guard(len&&bytes,L"Empty embedded media");
 wchar_t temp[MAX_PATH];auto n=GetTempPathW(MAX_PATH,temp);guard(n&&n<MAX_PATH,L"Cannot find temporary folder");
 GUID id;guard(SUCCEEDED(CoCreateGuid(&id)),L"Cannot create media name");
 wchar_t guid[64];StringFromGUID2(id,guid,64);
 W path=wide(poster?code[i].extra:code[i].text);
 W dest=W(temp)+guid+path.substr(path.rfind('.'));
 auto f=CreateFileW(dest.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,nullptr);
 guard(f!=INVALID_HANDLE_VALUE,L"Cannot create temporary media");
 DWORD got=0;BOOL ok=WriteFile(f,bytes,len,&got,nullptr);CloseHandle(f);
 if(!ok||got!=len){DeleteFileW(dest.c_str());throw L"Cannot prepare media";}
 return dest;
}
static void media(int i,int action){
 auto &p=code[i];
 if(action==1){
  W path;
  if(p.op=="Ms"||p.op=="Fb"){
   wchar_t name[32768]={};OPENFILENAMEW f={sizeof(f)};
   f.hwndOwner=root;f.lpstrFile=name;f.nMaxFile=32768;f.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
   f.lpstrFilter=p.op=="Fb"?L"All files\0*.*\0":L"Local media\0*.wav;*.mp3;*.m4a;*.mp4;*.wmv;*.jpg;*.jpeg;*.png;*.bmp;*.gif\0";
   if(!GetOpenFileNameW(&f))return;
   if(p.op=="Fb"){
    WIN32_FILE_ATTRIBUTE_DATA data;guard(GetFileAttributesExW(name,GetFileExInfoStandard,&data),L"File unavailable");
    MessageBoxW(root,name,(num((I(data.nFileSizeHigh)<<32)+data.nFileSizeLow)+L" bytes").c_str(),MB_OK);return;
   }
   path=name;
  }
  closeMedia();preview=outputs[i];
  if(path.empty())scratch=path=materialize(i);
  auto dot=path.rfind('.');guard(dot!=W::npos,L"Missing media type");
  W ext=path.substr(dot);for(auto &c:ext)c=towlower(c);
  if(ext==L".png"||ext==L".bmp"||ext==L".gif"||ext==L".jpg"||ext==L".jpeg"){
   Gdiplus::Bitmap source(path.c_str());guard(source.GetLastStatus()==Gdiplus::Ok,L"Cannot decode image");
   RECT rect;GetClientRect(preview,&rect);int w=rect.right,h=rect.bottom;
   Gdiplus::Bitmap bitmap(w,h);Gdiplus::Graphics g(&bitmap);g.Clear(Gdiplus::Color(255,30,30,30));
   double scale=min(double(w)/source.GetWidth(),double(h)/source.GetHeight());
   int x=source.GetWidth()*scale,y=source.GetHeight()*scale;
   g.DrawImage(&source,(w-x)/2,(h-y)/2,x,y);
   guard(bitmap.GetHBITMAP(Gdiplus::Color(0,0,0),&image)==Gdiplus::Ok,L"Cannot render image");
   SendMessageW(preview,STM_SETIMAGE,IMAGE_BITMAP,(LPARAM)image);
  }else{
   guard(SUCCEEDED(MFPCreateMediaPlayer(path.c_str(),TRUE,0,nullptr,preview,&player)),L"Media Foundation cannot play this file");
   mediaIndex=i;
  }
 }else{
  guard(player&&mediaIndex==i,L"Choose a track first");
  if(action==2){MFP_MEDIAPLAYER_STATE state;player->GetState(&state);if(state==MFP_MEDIAPLAYER_STATE_PLAYING)player->Pause();else player->Play();}
  if(action==3)closeMedia();
  if(action==4){float rate=1;player->GetRate(&rate);guard(SUCCEEDED(player->SetRate(rate>=2?0.5f:rate+0.5f)),L"Playback speed unsupported");}
 }
}
static void matrix(int i,bool exportCsv){
 int n=code[i].a;
 vector<float> a(n*n),b(n*n),c(n*n);
 for(int j=0;j<n*n;j++){
  a[j]=(j*13+j/n*3)%17-8;b[j%n*n+j/n]=(j*7+j/n*5+2)%19-9;
 }
 for(int r=0;r<n;r++)for(int col=0;col<n;col++){
  double sum=0;for(int j=0;j<n;j++)sum+=double(a[r*n+j])*b[col*n+j];
  c[r*n+col]=sum;
 }
 W result=num(n)+L" x "+num(n)+L" CPU     [0,0] = "+num((I)c.front())+L"    [last] = "+num((I)c.back());
 SetWindowTextW(outputs[i],result.c_str());
 if(exportCsv){
  wchar_t name[MAX_PATH]={};OPENFILENAMEW f={sizeof(f)};f.hwndOwner=root;f.lpstrFile=name;f.nMaxFile=MAX_PATH;
  f.lpstrDefExt=L"csv";f.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
  if(!GetSaveFileNameW(&f))return;
  auto fp=_wfopen(name,L"wbx");guard(fp,L"Choose a new output file");
  for(int j=0;j<n*n;j++)fprintf(fp,"%.9g%c",c[j],(j+1)%n?',':'\n');
  bool ok=!ferror(fp);guard(!fclose(fp)&&ok,L"Matrix export failed");
 }
}
