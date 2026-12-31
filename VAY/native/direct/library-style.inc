static void rounded(GraphicsPath&,RectF,float);
static const Color libBg(255,18,18,20),libMuted(255,175,175,185),paper(255,250,250,252),mint(255,65,225,129);
static void block(Graphics& g,int x,int y,int w,int h,int r,Color c){
 GraphicsPath path;rounded(path,RectF(x,y,w,h),r);SolidBrush b(c);g.FillPath(&b,&path);
}
static void caption(Graphics& g,int x,int y,int w,int h,int px,const Text& t,Color c,bool bold=false,bool center=false,bool icon=false){
 if(w<2)return;
 SolidBrush ink(c);Font f(icon?L"Segoe Fluent Icons":L"Segoe UI",float(px),bold?FontStyleBold:FontStyleRegular,UnitPixel);
 StringFormat fmt(StringFormat::GenericTypographic());
 fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);
 fmt.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);fmt.SetLineAlignment(StringAlignmentCenter);
 g.DrawString(t.c_str(),-1,&f,RectF(x,y,w,h),&fmt,&ink);
}
static void cover(Graphics& g,int index,int x,int y,int size,int radius,float angle){
 if(!atlas||COLUMNS_V*ROWS_V<1)return;
 GraphicsState old=g.Save();g.TranslateTransform(x+size*.5f,y+size*.5f);g.RotateTransform(angle);
 g.TranslateTransform(-size*.5f,-size*.5f);
 index%=COLUMNS_V*ROWS_V;
 float w=atlas->GetWidth()/float(COLUMNS_V),h=atlas->GetHeight()/float(ROWS_V);
 GraphicsPath clip;rounded(clip,RectF(0,0,size,size),radius);
 g.SetClip(&clip,CombineModeIntersect);
 g.DrawImage(atlas,RectF(0,0,size,size),index%COLUMNS_V*w+2,index/COLUMNS_V*h+2,max(1.f,w-4),max(1.f,h-4),UnitPixel);
 g.Restore(old);
}
static int colX(int w,int i){int x[]={0,int(w*.37),int(w*.57),int(w*.75),w-94,w-16};return x[i];}
static int hotRow=-1;
static void libPaint(HWND h,HDC dc){
 RECT r;GetClientRect(h,&r);int w=r.right,height=r.bottom;
 Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 SolidBrush bg(libBg);g.FillRectangle(&bg,0,0,w,height);
 LinearGradientBrush wash(Rect(0,0,w,186),Color(255,61,39,93),libBg,52.f);
 g.FillRectangle(&wash,0,0,w,186);
 caption(g,30,15,w-60,21,12,L"V A Y     /     O F F L I N E",Color(255,214,200,242),true);
 caption(g,28,40,w-80,56,40,L"Your library",paper,true);
 int numFolders=max(0,(int)SendMessageW(folders,CB_GETCOUNT,0,0)-1);
 Text stats=songs.empty()?L"Keep your music on this computer.":std::to_wstring(songs.size())+L" tracks     •     "+std::to_wstring(numFolders)+L" folders";
 caption(g,31,99,w-100,25,15,stats,Color(255,211,205,223));
 if(!atlas)decodeAtlas(600);
 if(w>650){
  GraphicsState saved=g.Save();g.SetClip(Rect(0,0,w,186));
  cover(g,4,w-351,44,151,9,-14);cover(g,1,w-249,21,174,9,5);cover(g,2,w-139,53,154,9,15);
  LinearGradientBrush fade(Rect(0,120,w,67),Color(0,18,18,20),libBg,LinearGradientModeVertical);
  g.FillRectangle(&fade,0,120,w,67);g.Restore(saved);
 }
 block(g,26,201,w-347,39,18,Color(255,38,38,42));
 caption(g,34,201,31,38,17,L"\ue721",libMuted,false,true,true);
 caption(g,w-309,201,62,38,14,L"Folder",libMuted,true);
 if(!shownSongs.empty()){
  const WCHAR *names[]={L"TITLE",L"ARTIST",L"ALBUM",L"FOLDER",L"TIME"};
  for(int i=0;i<5;i++){
   int x=colX(w-52,i);
   caption(g,26+x+(i?6:13),252,colX(w-52,i+1)-x-14,31,12,Text(names[i])+(sortColumn==i?(reverseOrder?L"  ↓":L"  ↑"):L""),libMuted,true);
  }
  block(g,26,284,w-52,1,0,Color(255,50,50,54));
 }else{
  int y=250+max(0,(height-485)/2);
  caption(g,24,y,w-48,54,34,L"\ue8d6",mint,false,true,true);
  caption(g,24,y+59,w-48,40,22,songs.empty()?L"Find your music":L"No matches",paper,true,true);
  caption(g,24,y+105,w-48,30,15,songs.empty()?L"Choose a folder or scan this PC for MP3 and WAV files longer than 10 seconds.":L"Try another folder or a shorter search.",libMuted,false,true);
 }
 block(g,26,height-65,w-52,1,0,Color(255,44,44,48));
}
static void libRow(HWND list,NMLVCUSTOMDRAW* d){
 int i=int(d->nmcd.dwItemSpec);if(i<0||i>=(int)shownSongs.size())return;
 Song& s=songs[shownSongs[i]];RECT r,client;GetClientRect(list,&client);ListView_GetItemRect(list,i,&r,LVIR_BOUNDS);
 int w=client.right,y=r.top,h=r.bottom-r.top;bool selected=ListView_GetItemState(list,i,LVIS_SELECTED);
 Graphics g(d->nmcd.hdc);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);g.SetSmoothingMode(SmoothingModeAntiAlias);
 block(g,0,y,w,h-1,7,selected?Color(255,49,47,60):hotRow==i?Color(255,34,34,38):libBg);
 WCHAR duration[32];clockText(duration,s.seconds*10000000);
 int full=w+(GetWindowLongW(list,GWL_STYLE)&WS_VSCROLL?GetSystemMetrics(SM_CXVSCROLL):0);
 unsigned id=0;for(auto c:s.path)id=id*31+c;
 cover(g,id%16,10,y+7,38,5,0);
 caption(g,59,y,colX(full,1)-65,h,15,s.title,selected?mint:paper,true);
 Text folder=baseName(directory(s.path));
 Text cells[]={L"",s.artist.empty()?L"Unknown artist":s.artist,s.album.empty()?L"—":s.album,folder,duration};
 for(int c=1;c<5;c++)caption(g,colX(full,c)+6,y,colX(full,c+1)-colX(full,c)-8,h,14,cells[c],libMuted);
}
static void libButton(DRAWITEMSTRUCT* d){
 RECT r=d->rcItem;WCHAR s[64];GetWindowTextW(d->hwndItem,s,64);
 Graphics g(d->hDC);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 bool bright=d->CtlID==1||d->CtlID==4;int w=r.right,h=r.bottom;
 SolidBrush background(libBg);g.FillRectangle(&background,0,0,w,h);
 block(g,0,0,w,h,h/2,(d->itemState&ODS_SELECTED)?Color(255,116,141,147):bright?mint:Color(255,45,45,50));
 Color c=bright?libBg:paper;
 const WCHAR* glyphs[]={L"",L"\ue8b7",L"\ue7f8",L"\ue72c",L"\ue768",L"\ue8e5"};
 caption(g,10,0,26,h,15,glyphs[d->CtlID],c,false,true,true);
 caption(g,36,0,w-40,h,14,s,c,true);
}
