#include <shobjidl.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <shlobj.h>
#include <propkey.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <commctrl.h>
#include <algorithm>
#include <atomic>
#include <string>
#include <vector>
#include <map>
#include <cstdio>
using Text=std::wstring;
struct Song{Text path,artist,album,title;unsigned long long time=0,seconds=0;};
static const WCHAR* faces[]={L"Segoe UI",L"Arial",L"Verdana",L"Tahoma",L"Calibri"};
static std::atomic<int> minimumSeconds{10};
static int faceId=0,interval=40;
static Text preferences;
static Text where,cache;
static const WCHAR* textFace(bool strong){
 return faceId?faces[faceId]:strong?L"Segoe UI Semibold":L"Segoe UI";
}
static void loadPreferences(){
 preferences=cache;preferences+=L".vayfy.ini";
 minimumSeconds=min(600u,GetPrivateProfileIntW(L"Library",L"MinimumSeconds",10,preferences.c_str()));
 if(channel("compact")!=1024)state[channel("compact")]=!!GetPrivateProfileIntW(L"Display",L"Compact",0,preferences.c_str());
 int id=GetPrivateProfileIntW(L"Display",L"Font",0,preferences.c_str());
 faceId=id>=0&&id<5?id:0;
 int seconds=GetPrivateProfileIntW(L"Library",L"MergeSeconds",40,preferences.c_str());
 interval=seconds==0||seconds==120?seconds:40;
}
static Text searchable(Text v){
 if(!v.empty())CharLowerBuffW(v.data(),v.size());
 for(auto& ch:v){
  if(ch==0x64a||ch==0x649)ch=0x6cc;
  if(ch==0x643)ch=0x6a9;
  if(ch==0x200c||ch==L'-'||ch==L'_'||ch==L'.'||ch==L'/'||ch==L'\\'||ch==L'\t')ch=L' ';
 }
 return v;
}
static std::vector<Song> songs;
static std::vector<Text> searchKeys;
static std::vector<int> shownSongs;
static int sortColumn=-1;static bool reverseOrder=false;
static HWND globalEdit;
static bool copyingQuery;
static HWND library,searchField,folders,results,statusLabel,scanButton;
static HFONT libraryFont,heading;
static HBRUSH pane,field;
static HANDLE scanner;
static std::atomic<bool> cancelled;
static std::atomic<unsigned> checkedFiles,accepted,skipped;
static const UINT readyMsg=WM_APP+66;
struct Scan{
 Text source;
 std::vector<Song> found;
 bool stopped=false,stream=false;
 std::map<Text,ULONGLONG> known;
 SRWLOCK guard=SRWLOCK_INIT;
};
static Scan* activeScan;
static std::map<Text,int> songIndex;
static bool libraryQueue=false;
static int viewMode;
static void filterSongs(bool);
static void syncButtons();
static void showLibrary(int view=0,int column=-1);
static void visitPage(int,int=-1);
static Text baseName(const Text& s){return s.substr(s.find_last_of(L"\\/")+1);}
static Text directory(const Text& s){return s.substr(0,s.find_last_of(L"\\/"));}
static Text lower(Text t){CharLowerBuffW(t.data(),t.size());return t;}
static bool audioName(Text path){
 auto dot=path.find_last_of(L'.');if(dot==Text::npos)return false;
 return musicExtension(path.c_str()+dot);
}
static void trackMetadata(const Text& path,bool artist,WCHAR* output){
 auto it=songIndex.find(lower(path));
 if(artist)wcscpy(output,L"Unknown artist");
 if(it==songIndex.end())return;
 auto& song=songs[it->second];
 auto& value=artist?song.artist:song.title;
 if(!value.empty()){wcsncpy(output,value.c_str(),510);output[510]=0;}
}
static void cacheLocation(){
 WCHAR path[MAX_PATH]={};GetModuleFileNameW(NULL,path,MAX_PATH);
 Text home=directory(path);if(baseName(home)==L"Builds")home=directory(home);
 if(GetFileAttributesW((home+L"\\VAY-Music.shared").c_str())!=INVALID_FILE_ATTRIBUTES){
  Text shared=directory(home)+L"\\MusicData";DWORD attrs=GetFileAttributesW(shared.c_str());
  if(attrs!=INVALID_FILE_ATTRIBUTES&&(attrs&FILE_ATTRIBUTE_DIRECTORY)&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT))home=shared;
 }
 cache=home+L"\\VAY-Music.library";
}
static bool writeRecords(const Text& root,const std::vector<Song>& records){
 if(root.size()>8192)return false;
 Text tmp=cache+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
 int fd=_wopen(tmp.c_str(),_O_CREAT|_O_EXCL|_O_BINARY|_O_WRONLY,_S_IREAD|_S_IWRITE);
 if(fd<0)return false;
 FILE* f=_fdopen(fd,"wb");
 if(!f){_close(fd);DeleteFileW(tmp.c_str());return false;}
 setvbuf(f,NULL,_IOFBF,128*1024);
 bool ok=true;
 auto write=[&](const void* data,DWORD len){if(ok&&len&&fwrite(data,1,len,f)!=len)ok=false;};
 auto string=[&](const Text& s){DWORD size=s.size();write(&size,4);write(s.data(),size*2);};
 write("VML2",4);string(root);
 for(auto &s:records){string(s.path);write(&s.time,8);write(&s.seconds,8);string(s.title);string(s.artist);string(s.album);}
 if(ftell(f)>67108864)ok=false;
 if(fclose(f)!=0)ok=false;
 if(ok&&MoveFileExW(tmp.c_str(),cache.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
 DeleteFileW(tmp.c_str());return false;
}
static bool storeLibrary(Scan& job){return writeRecords(job.source,job.found);}
static void indexSongs(){
 searchKeys.clear();songIndex.clear();for(int i=0;i<(int)songs.size();++i)songIndex[lower(songs[i].path)]=i;
}
static bool upsert(Song s){
 auto key=lower(s.path);auto it=songIndex.find(key);
 if(it!=songIndex.end()){
  if(s.time>songs[it->second].time||!songs[it->second].seconds){songs[it->second]=std::move(s);if(it->second<int(searchKeys.size()))searchKeys[it->second].clear();}
  return false;
 }
 songIndex[key]=int(songs.size());songs.push_back(std::move(s));return true;
}
static ULONGLONG cacheStamp;
static ULONGLONG fileStamp(const Text& file){
 WIN32_FILE_ATTRIBUTE_DATA a={};
 if(!GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&a))return 0;
 return (ULONGLONG(a.ftLastWriteTime.dwHighDateTime)<<32)|a.ftLastWriteTime.dwLowDateTime;
}
static bool readRecords(Text& where,std::vector<Song>& songs){
 FILE* f=_wfopen(cache.c_str(),L"rb");if(!f)return false;
 fseek(f,0,SEEK_END);long len=ftell(f);rewind(f);
 if(len<8||len>67108864){fclose(f);return false;}
 bool ok=true;
 auto read=[&](void* d,size_t size){if(ok&&fread(d,1,size,f)!=size)ok=false;};
 auto string=[&](){unsigned size=0;read(&size,4);Text t;if(size>8192){ok=false;return t;}t.resize(size);read(t.data(),size*2);return t;};
 char magic[4]={};read(magic,4);if(memcmp(magic,"VML2",4))ok=false;
 where=string();songs.clear();
 while(ok&&ftell(f)<len){
  Song s;s.path=string();read(&s.time,8);read(&s.seconds,8);s.title=string();s.artist=string();s.album=string();
  if(!audioName(s.path)||s.path.size()>=MAX_PATH||s.path[1]!=L':'||s.path[2]!=L'\\'){ok=false;break;}
  songs.push_back(std::move(s));
 }
 fclose(f);if(!ok){where.clear();songs.clear();}return ok;
}
static bool restoreLibrary(){
 cacheStamp=fileStamp(cache);
 bool ok=readRecords(where,songs);indexSongs();return ok;
}
// Xing/Info duration uses encoded sample count minus encoder delay and padding.
static ULONGLONG mp3Duration(const Text& path){
 if(_wcsicmp(path.c_str()+path.size()-4,L".mp3"))return 0;
 FILE* f=_wfopen(path.c_str(),L"rb");if(!f)return 0;
 unsigned char buf[2048]={};
 size_t size=fread(buf,1,10,f);
 if(size!=10){fclose(f);return 0;}
 long off=0;
 if(!memcmp(buf,"ID3",3)){
  off=10;for(int j=6;j<10;j++)off+=long(buf[j]&127)<<(7*(9-j));
  if(buf[5]&16)off+=10;
 }
 fseek(f,off,SEEK_SET);size=fread(buf,1,sizeof(buf),f);fclose(f);
 if(size<48||buf[0]!=255||(buf[1]&0xe6)!=0xe2)return 0;
 int ver=(buf[1]>>3)&3,sample=(buf[2]>>2)&3;
 if(ver==1||sample==3)return 0;
 int rates[]={44100,48000,32000};
 int rate=rates[sample]/(ver==3?1:ver==2?2:4);
 bool mono=(buf[3]&192)==192;
 size_t pos=4+(ver==3?(mono?17:32):(mono?9:17));
 if(memcmp(buf+pos,"Xing",4)&&memcmp(buf+pos,"Info",4))return 0;
 auto read32=[&](size_t p){return (unsigned(buf[p])<<24)|(buf[p+1]<<16)|(buf[p+2]<<8)|buf[p+3];};
 unsigned flags=read32(pos+4);if(!(flags&1))return 0;
 ULONGLONG samples=ULONGLONG(read32(pos+8))*(ver==3?1152:576);
 pos+=12+((flags&2)?4:0)+((flags&4)?100:0)+((flags&8)?4:0);
 if(pos+24<=size&&(!memcmp(buf+pos,"LAME",4)||!memcmp(buf+pos,"Lav",3))){
  unsigned cut=(buf[pos+21]<<4)+(buf[pos+22]>>4)+((buf[pos+22]&15)<<8)+buf[pos+23];
  if(samples>cut)samples-=cut;
 }
 return samples>ULONGLONG(rate)*86400*7?0:samples*10000000ULL/rate;
}

struct DurationProbe{
 HMODULE platform=nullptr,readers=nullptr;
 decltype(&MFCreateSourceReaderFromURL) create=nullptr;
 decltype(&MFShutdown) shutdown=nullptr;
 bool attempted=false;
 ULONGLONG duration(const Text& path){
  if(!attempted){
   attempted=true;
   platform=LoadLibraryExW(L"mfplat.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
   readers=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
   if(platform&&readers){
    auto startup=(decltype(&MFStartup))GetProcAddress(platform,"MFStartup");
    if(startup&&SUCCEEDED(startup(MF_VERSION,MFSTARTUP_LITE))){
     shutdown=(decltype(&MFShutdown))GetProcAddress(platform,"MFShutdown");
     create=(decltype(&MFCreateSourceReaderFromURL))GetProcAddress(readers,"MFCreateSourceReaderFromURL");
    }
   }
  }
  IMFSourceReader* reader=nullptr;
  if(!create||FAILED(create(path.c_str(),nullptr,&reader)))return 0;
  PROPVARIANT v={};ULONGLONG length=0;
  if(SUCCEEDED(reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,MF_PD_DURATION,&v))&&v.vt==VT_UI8)length=v.uhVal.QuadPart;
  PropVariantClear(&v);reader->Release();return length;
 }
 ~DurationProbe(){if(shutdown)shutdown();if(readers)FreeLibrary(readers);if(platform)FreeLibrary(platform);}
};
// Only accept canonical, untagged PCM. Leave extended or tagged files to the shell.
static ULONGLONG pcmDuration(const Text& path){
 if(path.size()<5||_wcsicmp(path.c_str()+path.size()-4,L".wav"))return 0;
 HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return 0;
 struct Header{char riff[4];DWORD length;char format[8];DWORD fmt;WORD encoding,channels;DWORD rate,bytes;WORD align,bits;char data[4];DWORD count;} h;
 static_assert(sizeof(Header)==44);
 LARGE_INTEGER size;DWORD n;
 bool ok=GetFileSizeEx(f,&size)&&ReadFile(f,&h,sizeof(h),&n,NULL)&&n==sizeof(h);
 CloseHandle(f);
 if(!ok||memcmp(h.riff,"RIFF",4)||memcmp(h.format,"WAVEfmt ",8)||memcmp(h.data,"data",4)||
    h.length+8ULL!=size.QuadPart||h.count+44ULL!=size.QuadPart||h.encoding!=1||h.fmt!=16||
    !h.channels||!h.bits||!h.align||h.bits%8||h.align!=unsigned(h.channels)*(h.bits/8)||
    !h.bytes||h.bytes!=ULONGLONG(h.rate)*h.align||h.count%h.align)return 0;
 return 10000000ULL*h.count/h.bytes;
}
static bool metadata(Song& s,DurationProbe& probe,bool direct=false){
 if(auto ticks=pcmDuration(s.path)){
  if(!direct&&ticks<=minimumSeconds.load()*10000000ULL)return false;
  s.seconds=ticks/10000000+(ticks%10000000!=0);
  s.title=baseName(s.path);s.title.resize(s.title.size()-4);return true;
 }
 IShellItem2* item=nullptr;
 if(FAILED(SHCreateItemFromParsingName(s.path.c_str(),nullptr,IID_PPV_ARGS(&item))))return false;
 ULONGLONG ticks=0;
 const PROPERTYKEY duration={{0x64440490,0x4c8b,0x11d1,{0x8b,0x70,0x08,0x00,0x36,0xb1,0x1a,0x03}},3};
 ULONGLONG exact=mp3Duration(s.path);if(exact)ticks=exact;else item->GetUInt64(duration,&ticks);
 if(!exact&&ticks<=minimumSeconds.load()*10000000ULL)ticks=probe.duration(s.path);
 if(!ticks||(!direct&&ticks<=minimumSeconds.load()*10000000ULL)){item->Release();return false;}
 s.seconds=ticks/10000000+(ticks%10000000!=0);
 auto tag=[&](const PROPERTYKEY &key){PWSTR v=nullptr;Text value;if(SUCCEEDED(item->GetString(key,&v))&&v){value.assign(v,min(size_t(512),wcslen(v)));CoTaskMemFree(v);}return value;};
 s.title=tag(PKEY_Title);s.album=tag(PKEY_Music_AlbumTitle);s.artist=tag(PKEY_Music_AlbumArtist);
 if(s.title.empty()){s.title=baseName(s.path);s.title.resize(s.title.find_last_of(L'.'));}
 item->Release();return true;
}
static void scanDirectory(Scan& job){
 std::replace(job.source.begin(),job.source.end(),L'/',L'\\');
 DurationProbe probe;

 std::vector<Text> stack;
 if(job.source==L"*"){
  DWORD drives=GetLogicalDrives();
  for(int i=25;i>=0;i--)if(drives&(1u<<i)){
   Text root=L"A:\\";root[0]+=i;if(GetDriveTypeW(root.c_str())==DRIVE_FIXED)stack.push_back(root.substr(0,2));
  }
 }else{
  size_t start=0;
  while(start<job.source.size()){
   auto end=job.source.find(L'|',start);
   Text src=job.source.substr(start,end-start);
   if(src.size()>=2&&src[1]==L':'&&src.size()<MAX_PATH)stack.push_back(src);
   if(end==Text::npos)break;
   start=end+1;
  }
 }
 while(!stack.empty()&&!cancelled){
  Text folder=stack.back();stack.pop_back();
  WIN32_FIND_DATAW item={};
  HANDLE find=FindFirstFileExW((folder+L"\\*").c_str(),FindExInfoBasic,&item,FindExSearchNameMatch,NULL,FIND_FIRST_EX_LARGE_FETCH);
  if(find==INVALID_HANDLE_VALUE){skipped++;continue;}
  do{
   if(cancelled)break;
   if(item.dwFileAttributes&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))continue;
   Text name=item.cFileName;if(name==L"."||name==L"..")continue;
   Text path=folder+L"\\"+name;
   if(path.size()>=MAX_PATH){skipped++;continue;}
   if(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
    if(_wcsicmp(name.c_str(),L"$Recycle.Bin")&&_wcsicmp(name.c_str(),L"System Volume Information"))stack.push_back(path);
   }else if(audioName(name)){
    ++checkedFiles;
    Song s;s.path=path;s.time=(ULONGLONG(item.ftLastWriteTime.dwHighDateTime)<<32)|item.ftLastWriteTime.dwLowDateTime;
    auto key=lower(path);
    auto last=job.known.find(key);
    if(last!=job.known.end()&&last->second==s.time){++accepted;continue;}
    if(!metadata(s,probe))continue;
    job.known[key]=s.time;
    if(job.stream)AcquireSRWLockExclusive(&job.guard);
    job.found.push_back(std::move(s));
    if(job.stream)ReleaseSRWLockExclusive(&job.guard);
    if(++accepted==1&&job.stream)PostMessageW(library,WM_APP+67,0,0);
   }
  }while(FindNextFileW(find,&item));
  FindClose(find);
 }
 job.stopped=cancelled;
 if(!job.stream&&!job.stopped)std::sort(job.found.begin(),job.found.end(),[](const Song&a,const Song&b){return _wcsicmp(a.path.c_str(),b.path.c_str())<0;});
}
static DWORD WINAPI doScan(void* arg){
 CoInitializeEx(NULL,COINIT_MULTITHREADED);
 SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
 auto job=(Scan*)arg;scanDirectory(*job);CoUninitialize();
 if(!PostMessageW(library,readyMsg,0,(LPARAM)job))delete job;
 return 0;
}
static void startScan(Text source){
 std::replace(source.begin(),source.end(),L'/',L'\\');
 if(scanner||source.empty()||(source!=L"*"&&(source.size()<2||source[1]!=L':')))return;
 if(source.back()==L'\\')source.pop_back();
 viewMode=0;sortColumn=-1;
 SetWindowTextW(searchField,L"");SendMessageW(folders,CB_SETCURSEL,0,0);filterSongs(false);
 for(int id=10;id<=12;id++)InvalidateRect(GetDlgItem(library,id),NULL,FALSE);
 checkedFiles=0;accepted=0;skipped=0;cancelled=false;
 auto job=new Scan{source};job->stream=true;
 for(const auto& s:songs)if(s.seconds&&s.time)job->known[lower(s.path)]=s.time;
 activeScan=job;
 scanner=CreateThread(NULL,0,doScan,job,0,NULL);
 if(!scanner){activeScan=nullptr;delete job;SetWindowTextW(statusLabel,L"Scan could not start.");return;}
 EnableWindow(GetDlgItem(library,1),FALSE);EnableWindow(GetDlgItem(library,2),FALSE);SetWindowTextW(scanButton,L"Stop");SetTimer(library,1,95,NULL);SetWindowTextW(statusLabel,L"Finding audio files…");
}
static void folderPicker(){
 if(scanner)return;
 IFileOpenDialog* dialog=NULL;
 if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return;
 DWORD flags;dialog->GetOptions(&flags);dialog->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
 if(SUCCEEDED(dialog->Show(library))){
  IShellItem* item=nullptr;if(SUCCEEDED(dialog->GetResult(&item))){
   PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){if(p[1]==L':')startScan(p);CoTaskMemFree(p);}
   item->Release();
  }
 }
 dialog->Release();
}

static std::vector<Text> recent;
static std::map<Text,int> liked;
static void filterSongs(bool);
static void history(bool save){
 Text file=cache+L".history";
 if(save){
  Text temp=file+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
  FILE* f=_wfopen(temp.c_str(),L"wb");if(!f)return;
  auto put=[&](const Text& path){fwrite(path.c_str(),sizeof(WCHAR),path.size()+1,f);};
  for(auto& entry:liked)put(entry.first);
  put(L"");for(auto& path:recent)put(path);
  bool ok=!ferror(f);if(fclose(f)||!ok||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING))DeleteFileW(temp.c_str());
 }else{
  FILE* f=_wfopen(file.c_str(),L"rb");if(!f)return;
  bool likes=true;Text path;WCHAR c;
  while(liked.size()<100000&&recent.size()<100&&fread(&c,sizeof(c),1,f)){
   if(c){if(path.size()>=MAX_PATH)break;path+=c;continue;}
   if(path.empty())likes=false;
   else if(localAudio(path.c_str())){if(likes)liked[path]=1;else recent.push_back(path);}
   path.clear();
  }fclose(f);
 }
}
static void rememberPlay(const Text& path){
 state[channel("like")]=liked.count(path);
 recent.erase(std::remove(recent.begin(),recent.end(),path),recent.end());
 recent.insert(recent.begin(),path);if(recent.size()>100)recent.pop_back();
 history(true);if(library&&viewMode==2)filterSongs(false);
}
static void likeTrack(){
 if(!player)return;
 auto& path=paths[trackIndex];
 if(!liked.erase(path))liked[path]=1;
 state[channel("like")]=liked.count(path);history(true);
 if(library&&viewMode==1)filterSongs(false);else if(results)InvalidateRect(results,NULL,FALSE);
}
static Text albumName;
static std::map<Text,int> albumTracks;
static std::vector<Song> extras;
static Song& atSong(int i){return i<(int)songs.size()?songs[i]:extras[i-songs.size()];}
static void sortSongs(){
 if(sortColumn<0)return;
 std::stable_sort(shownSongs.begin(),shownSongs.end(),[](int l,int r){
  auto& a=atSong(l);auto& b=atSong(r);
  if(sortColumn==4)return reverseOrder?a.seconds>b.seconds:a.seconds<b.seconds;
  auto pick=[](const Song& v)->const Text&{return sortColumn==0?v.title:sortColumn==1?v.artist:sortColumn==2?v.album:v.path;};
  int cmp=_wcsicmp(pick(a).c_str(),pick(b).c_str());return reverseOrder?cmp>0:cmp<0;
 });
}
static void filterSongs(bool rebuild){
 int oldSel=ListView_GetNextItem(results,-1,LVNI_SELECTED);
 Text selectedPath;
 if(oldSel>=0&&oldSel<(int)shownSongs.size()&&shownSongs[oldSel]<(int)songs.size())
  selectedPath=songs[shownSongs[oldSel]].path;
 if(rebuild){
  SendMessageW(folders,WM_SETREDRAW,FALSE,0);
  SendMessageW(folders,CB_RESETCONTENT,0,0);SendMessageW(folders,CB_ADDSTRING,0,(LPARAM)L"All folders");
  std::map<Text,int> unique;
  for(auto& s:songs){
   Text current=directory(s.path);
   if(unique.emplace(current,1).second)SendMessageW(folders,CB_ADDSTRING,0,(LPARAM)current.c_str());

  }
  SendMessageW(folders,CB_SETCURSEL,0,0);SendMessageW(folders,WM_SETREDRAW,TRUE,0);
  InvalidateRect(folders,NULL,TRUE);
 }
 WCHAR q[512]={},group[MAX_PATH+24]={};GetWindowTextW(searchField,q,512);
 int selected=SendMessageW(folders,CB_GETCURSEL,0,0);
 if(selected>0)SendMessageW(folders,CB_GETLBTEXT,selected,(LPARAM)group);
 Text query=searchable(q);
 std::vector<Text> terms;
 for(size_t i=0;i<query.size();){
  size_t end=query.find(L' ',i);
  if(end==Text::npos)end=query.size();
  if(end>i)terms.push_back(query.substr(i,end-i));
  i=end+1;
 }
 if(!terms.empty())searchKeys.resize(songs.size());
 shownSongs.clear();extras.clear();
 if(viewMode==1||viewMode==2){
  std::map<Text,int> missing;
  if(viewMode==1)missing=liked;else for(auto& path:recent)missing[path]=1;
  for(auto& s:songs)missing.erase(s.path);
  for(auto& v:missing){
   Song extra;extra.path=v.first;extra.title=baseName(extra.path);extras.push_back(std::move(extra));
  }
 }
 std::map<Text,int> rank;
 if(viewMode==2||viewMode==3)for(int j=0;j<(int)recent.size();j++)rank[recent[j]]=j;
 for(int i=0;i<int(songs.size()+extras.size());i++){
  auto& s=atSong(i);
  if(viewMode==4&&!albumTracks.count(s.path))continue;
  if(s.seconds&&s.seconds<=minimumSeconds.load())continue;
  if((viewMode==1&&!liked.count(s.path))||(viewMode==2&&!rank.count(s.path)))continue;
  if(selected>0&&directory(s.path)!=group)continue;
  if(!terms.empty()){
   Text extra;
   Text& key=i<int(songs.size())?searchKeys[i]:extra;
   if(key.empty())key=searchable(s.title+L" "+s.artist+L" "+s.album+L" "+s.path);
   bool match=true;
   for(const auto& term:terms)if(key.find(term)==Text::npos){match=false;break;}
   if(!match)continue;
  }
  shownSongs.push_back(i);
 }
 if(viewMode==4&&sortColumn<0)std::sort(shownSongs.begin(),shownSongs.end(),[](int l,int r){return albumTracks.at(atSong(l).path)<albumTracks.at(atSong(r).path);});
 if(viewMode==2&&sortColumn<0)std::sort(shownSongs.begin(),shownSongs.end(),[&](int l,int r){return rank.at(atSong(l).path)<rank.at(atSong(r).path);});
 if(viewMode==3&&sortColumn<0){
  std::vector<int> ordered(recent.size(),-1),favorites,other;
  for(int i:shownSongs){
   auto& path=atSong(i).path;auto pos=rank.find(path);
   if(pos!=rank.end())ordered[pos->second]=i;
   else if(liked.count(path))favorites.push_back(i);
   else other.push_back(i);
  }
  shownSongs.clear();
  for(int i:ordered)if(i>=0)shownSongs.push_back(i);
  shownSongs.insert(shownSongs.end(),favorites.begin(),favorites.end());
  shownSongs.insert(shownSongs.end(),other.rbegin(),other.rend());
 }
 sortSongs();ListView_SetItemState(results,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
 ListView_SetItemCountEx(results,shownSongs.size(),LVSICF_NOSCROLL|LVSICF_NOINVALIDATEALL);
 if(!selectedPath.empty())for(int i=0;i<(int)shownSongs.size();++i)if(atSong(shownSongs[i]).path==selectedPath){
  ListView_SetItemState(results,i,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);break;
 }
 ShowWindow(results,shownSongs.empty()?SW_HIDE:SW_SHOWNA);
 syncButtons();
 InvalidateRect(library,NULL,FALSE);
 InvalidateRect(results,NULL,FALSE);
 if(!scanner)SetWindowTextW(statusLabel,songs.empty()&&(viewMode==0||viewMode==3)?L"Choose a folder or scan local drives.":
  (std::to_wstring(shownSongs.size())+L" tracks    /    Click to play    ·    Right-click for more").c_str());
}
static void rememberSource(const Text& src){
 if(src.empty()||src==where||where==L"*")return;
 if(src==L"*"||where.empty()){where=src;return;}
 Text list=lower(L"|"+where+L"|");
 if(list.find(lower(L"|"+src+L"|"))==Text::npos&&where.size()+src.size()+1<=8192)where+=L"|"+src;
}
static bool mergeLatest(){
 auto stamp=fileStamp(cache);if(!stamp||stamp==cacheStamp)return true;
 std::vector<Song> disk;Text src;
 if(!readRecords(src,disk))return false;
 for(auto& s:disk)upsert(std::move(s));
 rememberSource(src);cacheStamp=stamp;return true;
}
static bool persistLibrary(){
 HANDLE lock=CreateMutexW(NULL,FALSE,L"Local\\VayMusicIndexWriteV2");
 if(!lock)return false;
 DWORD wait=WaitForSingleObject(lock,1500);
 bool ok=false;
 if(wait==WAIT_OBJECT_0||wait==WAIT_ABANDONED){
  if(mergeLatest()){
   ok=writeRecords(where,songs);
   if(ok)cacheStamp=fileStamp(cache);
  }
  ReleaseMutex(lock);
 }
 CloseHandle(lock);
 return ok;
}
static void updateLibraryView(){
 if(!library)return;
 WCHAR group[MAX_PATH+1]={};
 int id=SendMessageW(folders,CB_GETCURSEL,0,0);
 if(id>0)SendMessageW(folders,CB_GETLBTEXT,id,(LPARAM)group);
 filterSongs(true);
 if(*group){
  int row=SendMessageW(folders,CB_FINDSTRINGEXACT,-1,(LPARAM)group);
  if(row>0){SendMessageW(folders,CB_SETCURSEL,row,0);filterSongs(false);}
 }
}
static void publishTracks(){
 if(!activeScan)return;
 std::vector<Song> pending;
 AcquireSRWLockExclusive(&activeScan->guard);pending.swap(activeScan->found);ReleaseSRWLockExclusive(&activeScan->guard);
 if(pending.empty())return;
 size_t before=songs.size();
 for(auto& song:pending)upsert(std::move(song));
 updateLibraryView();
 if(libraryQueue&&player&&before<songs.size()){
  for(int j:shownSongs)if(j>=int(before)&&j<int(songs.size()))paths.push_back(songs[j].path);
  trackCount=int(paths.size());trackRevision++;dirty=true;InvalidateRect(owner,NULL,FALSE);
 }
}
static bool importFiles(std::vector<Text> chosen,bool playNow){
 std::map<Text,int> queued;
 for(int i=0;i<int(paths.size());++i)queued[lower(paths[i])]=i;
 int start=-1;size_t old=songs.size();
 std::vector<Text> fresh;
 DurationProbe probe;
 for(auto& path:chosen){
  std::replace(path.begin(),path.end(),L'/',L'\\');
  if(path.size()>=MAX_PATH||!localAudio(path.c_str()))continue;
  Text key=lower(path);
  auto it=queued.find(key);
  if(it==queued.end()){
   int index=paths.size();queued[key]=index;paths.push_back(path);if(start<0)start=index;
  }else if(start<0)start=it->second;
  if(!songIndex.count(key)){
   Song song;song.path=path;song.title=baseName(path);song.title.resize(song.title.find_last_of(L'.'));
   if(chosen.size()<=16){
    if(metadata(song,probe,true))song.time=fileStamp(path);
   }
   upsert(std::move(song));
   fresh.push_back(path);
  }
 }
 if(start<0){MessageBoxW(owner,L"Choose an available local audio file.",L"VayFy",MB_ICONINFORMATION);return false;}
 trackCount=int(paths.size());trackRevision++;
 if(!fresh.empty()){
  if(!persistLibrary())MessageBoxW(owner,L"Added for this session. The library folder is not writable.",L"VayFy",MB_ICONWARNING);
 }
 if(library){
  if(!playNow){viewMode=0;SetWindowTextW(searchField,L"");KillTimer(library,2);SendMessageW(folders,CB_SETCURSEL,0,0);}
  updateLibraryView();
  if(!playNow){
   for(int i=0;i<(int)shownSongs.size();i++)if(!_wcsicmp(atSong(shownSongs[i]).path.c_str(),paths[start].c_str())){
    ListView_SetItemState(results,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_SetItemState(results,i,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_EnsureVisible(results,i,FALSE);break;
   }
  }
  SetWindowTextW(statusLabel,(std::to_wstring(songs.size()-old)+L" added   /   "+std::to_wstring(songs.size())+L" total   /   "+std::to_wstring(trackCount)+L" in queue").c_str());
  for(int id=10;id<=12;++id)InvalidateRect(GetDlgItem(library,id),NULL,FALSE);
 }
 dirty=true;InvalidateRect(owner,NULL,FALSE);
 if(playNow){
  if(!loadTrack(start))return false;
  syncButtons();
  if(playNow&&library)ShowWindow(library,SW_HIDE);
 }
 return true;
}
static bool currentFile(const Text& path){
 return player&&trackIndex>=0&&trackIndex<(int)paths.size()&&!_wcsicmp(paths[trackIndex].c_str(),path.c_str());
}
static int selectedSong(){
 int sel=ListView_GetNextItem(results,-1,LVNI_SELECTED);
 return sel>=0?sel:shownSongs.empty()?-1:0;
}
static void syncButtons(){
 if(!library||!results)return;
 InvalidateRect(results,NULL,FALSE);
}
static void playSelection(int index=-1,bool toggleSame=true){
 if(index<0)index=ListView_GetNextItem(results,-1,LVNI_SELECTED);if(index<0&&!shownSongs.empty())index=0;
 if(index<0||index>=(int)shownSongs.size())return;
 if(currentFile(atSong(shownSongs[index]).path)){
  if(toggleSame)toggle();else if(!state[playing])play(true);
  syncButtons();dirty=true;InvalidateRect(owner,NULL,FALSE);return;
 }
 auto previousPaths=std::move(paths);paths.clear();paths.reserve(shownSongs.size());
 for(int j:shownSongs)paths.push_back(atSong(j).path);
 trackCount=(int)paths.size();
 if(loadTrack(index)){libraryQueue=true;SetFocus(results);}
 else{paths=std::move(previousPaths);trackCount=int(paths.size());}
 syncButtons();
 dirty=true;InvalidateRect(owner,NULL,FALSE);
}
static void stylePopup(HMENU menu){
 static HBRUSH background=CreateSolidBrush(RGB(32,32,32));
 MENUINFO info={sizeof(info)};info.fMask=MIM_BACKGROUND;info.hbrBack=background;SetMenuInfo(menu,&info);
 for(int i=0;i<GetMenuItemCount(menu);++i){
  MENUITEMINFOW item={sizeof(item)};item.fMask=MIIM_FTYPE|MIIM_SUBMENU;
  if(!GetMenuItemInfoW(menu,i,TRUE,&item))continue;
  if(item.hSubMenu)stylePopup(item.hSubMenu);
  if(item.fType&MFT_SEPARATOR)continue;
  item.fMask=MIIM_FTYPE;item.fType|=MFT_OWNERDRAW;SetMenuItemInfoW(menu,i,TRUE,&item);
 }
}
static bool popupMessage(UINT msg,LPARAM data){
 if(msg==WM_MEASUREITEM){
  auto m=(MEASUREITEMSTRUCT*)data;if(m->CtlType!=ODT_MENU)return false;
  m->itemHeight=36;m->itemWidth=302;return true;
 }
 if(msg!=WM_DRAWITEM)return false;
 auto d=(DRAWITEMSTRUCT*)data;if(d->CtlType!=ODT_MENU)return false;
 WCHAR label[160]={};HMENU menu=(HMENU)d->hwndItem;
 for(int i=0;i<GetMenuItemCount(menu);i++){
  MENUITEMINFOW it={sizeof(it)};it.fMask=MIIM_STRING|MIIM_ID|MIIM_SUBMENU;
  it.dwTypeData=label;it.cch=159;
  if(GetMenuItemInfoW(menu,i,TRUE,&it)&&(it.wID==d->itemID||(it.hSubMenu&&UINT(UINT_PTR(it.hSubMenu))==d->itemID)))break;
 }
 HDC dc=d->hDC;int save=SaveDC(dc);
 SetDCBrushColor(dc,d->itemState&ODS_SELECTED?RGB(57,57,57):RGB(32,32,32));
 FillRect(dc,&d->rcItem,(HBRUSH)GetStockObject(DC_BRUSH));
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,d->itemState&ODS_DISABLED?RGB(150,150,150):RGB(245,245,245));
 HFONT font=CreateFontW(-15,0,0,0,500,0,0,0,DEFAULT_CHARSET,0,0,5,0,textFace(true));
 SelectObject(dc,font);RECT r=d->rcItem;r.left+=10;
 UINT flags=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX;
 if(d->itemState&ODS_CHECKED)DrawTextW(dc,L"\x2713",1,&r,flags);
 r.left+=22;r.right-=18;
 WCHAR* shortcut=wcschr(label,L'\t');
 if(shortcut){*shortcut++=0;DrawTextW(dc,shortcut,-1,&r,flags|DT_RIGHT);}
 DrawTextW(dc,label,-1,&r,flags);
 RestoreDC(dc,save);DeleteObject(font);return true;
}
static void songMenu(int i){
 if(i<0||i>=(int)shownSongs.size())return;
 Text path=atSong(shownSongs[i]).path;
 bool same=currentFile(path);
 HMENU menu=CreatePopupMenu();
 AppendMenuW(menu,MF_STRING,1,same&&state[playing]?L"Pause":L"Play");
 AppendMenuW(menu,MF_STRING|(same?MF_GRAYED:0),2,L"Play next");
 AppendMenuW(menu,MF_STRING|(same?MF_GRAYED:0),3,L"Add to queue");
 AppendMenuW(menu,MF_STRING,4,liked.count(path)?L"Remove from Liked Songs":L"Save to Liked Songs");
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 AppendMenuW(menu,MF_STRING,5,L"Show in folder");
 POINT pt;GetCursorPos(&pt);
 stylePopup(menu);int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,library,NULL);DestroyMenu(menu);
 if(!choice)return;
 if(choice==1){
  for(int j=0;j<(int)shownSongs.size();j++)if(atSong(shownSongs[j]).path==path){playSelection(j);break;}
 }else if(choice==2||choice==3){
  if(currentFile(path))return;
  for(int j=(int)paths.size()-1;j>=0;j--)if(!_wcsicmp(paths[j].c_str(),path.c_str())){
   paths.erase(paths.begin()+j);if(j<trackIndex)trackIndex--;
  }
  int pos=choice==2?(player?trackIndex+1:0):int(paths.size());
  paths.insert(paths.begin()+pos,path);
  trackCount=paths.size();trackRevision++;
  if(!player)loadTrack(pos);
  SetWindowTextW(statusLabel,choice==2?L"Playing next":L"Added to the end of the queue");
 }else if(choice==4){
  if(!liked.erase(path))liked[path]=1;
  if(currentFile(path))state[channel("like")]=liked.count(path);
  history(true);if(viewMode==1)filterSongs(false);
 }else if(choice==5){
  if(localAudio(path.c_str())){
   PIDLIST_ABSOLUTE item=ILCreateFromPathW(path.c_str());
   if(item){SHOpenFolderAndSelectItems(item,0,NULL,0);CoTaskMemFree(item);}
  }else SetWindowTextW(statusLabel,L"This file is no longer available.");
 }
 syncButtons();dirty=true;InvalidateRect(owner,NULL,FALSE);
}
static void playFirstAvailable(){
 if(library&&IsWindowVisible(library)&&!shownSongs.empty()){playSelection();return;}
 if(paths.empty()&&!songs.empty()){
  for(const auto& s:songs)paths.push_back(s.path);
  trackCount=int(paths.size());libraryQueue=true;
 }
 if(paths.empty()){choose();return;}
 for(int i=0;i<min(32,trackCount);++i)if(loadTrack(i,false))return;
 loadTrack(0);
}
static void rounded(GraphicsPath&,RectF,float);
static const Color libBg(255,18,18,20),libMuted(255,175,175,185),paper(255,250,250,252),mint(255,65,225,129);
static void block(Graphics& g,int x,int y,int w,int h,int r,Color c){
 GraphicsPath path;rounded(path,RectF(x,y,w,h),r);SolidBrush b(c);g.FillPath(&b,&path);
}
static void caption(Graphics& g,int x,int y,int w,int h,int px,const Text& t,Color c,bool bold=false,bool center=false,bool icon=false){
 if(w<2)return;
 SolidBrush ink(c);Font f(icon?L"Segoe Fluent Icons":textFace(bold),float(px),bold&&(faceId||px>=22)?FontStyleBold:FontStyleRegular,UnitPixel);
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
static int colX(int w,int i){int x[]={0,int(w*.37),int(w*.57),int(w*.75),w-94,w-25};return x[i];}
static int hotRow=-1;
static void libPaint(HWND h,HDC dc){
 RECT r;GetClientRect(h,&r);int w=r.right,height=r.bottom;
 Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 SolidBrush bg(libBg);g.FillRectangle(&bg,0,0,w,height);
 LinearGradientBrush wash(Rect(0,0,w,186),viewMode==1?Color(255,83,58,156):Color(255,39,39,42),libBg,LinearGradientModeVertical);
 wash.SetWrapMode(WrapModeTileFlipXY);g.FillRectangle(&wash,0,0,w,186);
 caption(g,viewMode==1?120:26,53,w-164,53,viewMode==1?46:38,viewMode==1?L"Liked Songs":viewMode==2?L"Recently played":viewMode==3?L"Home":viewMode==4?albumName.c_str():sortColumn==1?L"Artists":sortColumn==2?L"Albums":L"Your library",paper,true);
 int numFolders=max(0,(int)SendMessageW(folders,CB_GETCOUNT,0,0)-1);
 Text stats=songs.empty()?L"Offline  ·  MP3 and WAV":std::to_wstring(songs.size())+L" tracks     •     "+std::to_wstring(numFolders)+L" folders";
 if(viewMode==1){
  LinearGradientBrush heart(Rect(28,53,76,76),Color(255,70,14,244),Color(255,192,234,222),48.f);
  GraphicsPath square;rounded(square,RectF(28,53,76,76),5);g.FillPath(&heart,&square);
  caption(g,28,53,76,76,32,L"\ueb52",paper,false,true,true);
  stats=std::to_wstring(liked.size())+L" saved tracks";
 }
 if(viewMode==4)stats=std::to_wstring(shownSongs.size())+L" tracks    /    Local album";
 if(viewMode==3)stats=L"Recent plays, favorites and latest additions";
 if(viewMode==2)stats=std::to_wstring(recent.size())+L" recent tracks";
 caption(g,viewMode==1?122:29,104,w-162,24,15,stats,Color(255,211,205,223));
 if(!atlas)decodeAtlas(600);
 if(w>680&&viewMode!=1){
  GraphicsState saved=g.Save();g.SetClip(Rect(0,0,w,186));
  if(w<950){cover(g,4,w-155,27,94,8,-13);cover(g,2,w-91,37,100,8,13);}else{
  cover(g,4,w-351,44,151,9,-14);cover(g,1,w-249,21,174,9,5);cover(g,2,w-139,53,154,9,15);}
  LinearGradientBrush fade(Rect(0,120,w,67),Color(0,18,18,18),libBg,LinearGradientModeVertical);
  fade.SetWrapMode(WrapModeTileFlipXY);g.FillRectangle(&fade,0,120,w,67);g.Restore(saved);
 }
 block(g,27,201,w-282,40,20,Color(255,38,38,42));
 caption(g,34,201,31,38,17,L"\ue721",libMuted,false,true,true);
 
 if(!shownSongs.empty()){
  const WCHAR *names[]={L"TITLE",L"ARTIST",L"ALBUM",L"FOLDER",L"TIME"};
  for(int i=0;i<5;i++){
   int x=colX(w-52,i);
   caption(g,26+x+(i?6:13),252,colX(w-52,i+1)-x-14,31,12,Text(names[i])+(sortColumn==i?(reverseOrder?L"  ↓":L"  ↑"):L""),libMuted,true);
  }
  block(g,26,284,w-52,1,0,Color(255,50,50,54));
 }else{
  int y=250+max(0,(height-485)/2);
  block(g,w/2-30,y-3,60,60,20,Color(255,28,49,38));
  caption(g,24,y,w-48,54,27,L"\ue8d6",mint,false,true,true);
  caption(g,24,y+66,w-48,38,24,scanner?L"Finding music…":viewMode==1&&liked.empty()?L"No liked songs yet":viewMode==2&&recent.empty()?L"No recent plays":songs.empty()&&(viewMode==0||viewMode==3)?L"Find your music":L"No matches",paper,true,true);
  caption(g,24,y+105,w-48,30,15,scanner?L"Tracks will appear as soon as they are ready.":viewMode==1&&liked.empty()?L"Right-click a track to save it here.":viewMode==2&&recent.empty()?L"Play a track to see it here.":songs.empty()&&(viewMode==0||viewMode==3)?L"Add files or scan a folder for music.":L"Try another folder or a shorter search.",libMuted,false,true);
 }
 block(g,26,height-65,w-52,1,0,Color(255,44,44,48));
}
static void libRow(HWND list,NMLVCUSTOMDRAW* d){
 int i=int(d->nmcd.dwItemSpec);if(i<0||i>=(int)shownSongs.size())return;
 Song& s=atSong(shownSongs[i]);RECT r,client;GetClientRect(list,&client);ListView_GetItemRect(list,i,&r,LVIR_BOUNDS);
 int w=client.right,y=r.top,h=r.bottom-r.top;bool selected=ListView_GetItemState(list,i,LVIS_SELECTED);
 Graphics g(d->nmcd.hdc);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);g.SetSmoothingMode(SmoothingModeAntiAlias);
 block(g,0,y,w,h-1,7,selected?Color(255,44,44,44):hotRow==i?Color(255,34,34,38):libBg);
 WCHAR duration[32];if(s.seconds)clockText(duration,s.seconds*10000000);else wcscpy(duration,L"—");
 int full=w+(GetWindowLongW(list,GWL_STYLE)&WS_VSCROLL?GetSystemMetrics(SM_CXVSCROLL):0);
 unsigned id=coverId(s.path);
 cover(g,id%16,10,y+7,38,5,0);
 bool now=currentFile(s.path);
 if(now||hotRow==i){
  block(g,10,y+7,38,38,5,Color(145,0,0,0));
  caption(g,10,y+7,38,38,16,now&&state[playing]?L"\ue769":L"\ue768",paper,false,true,true);
 }
 bool heart=liked.count(s.path)>0;
 caption(g,59,y,colX(full,1)-65-(heart?24:0),h,16,s.title,now?mint:paper,true);
 if(heart)caption(g,colX(full,1)-26,y,22,h,14,L"\ueb52",mint,false,true,true);
 Text folder=baseName(directory(s.path));
 Text cells[]={L"",s.artist.empty()?L"Unknown artist":s.artist,s.album.empty()?L"—":s.album,folder,duration};
 for(int c=1;c<5;c++)caption(g,colX(full,c)+6,y,colX(full,c+1)-colX(full,c)-8,h,15,cells[c],libMuted);
}
static LRESULT CALLBACK searchProc(HWND h,UINT msg,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 if((msg==WM_CHAR&&a==1)||(msg==WM_KEYDOWN&&a==65&&GetKeyState(VK_CONTROL)<0)){SendMessageW(h,EM_SETSEL,0,-1);return 0;}
 auto result=DefSubclassProc(h,msg,a,b);
 if((msg==WM_PAINT||msg==WM_PRINTCLIENT)&&!GetWindowTextLengthW(h)){
  HDC dc=msg==WM_PAINT?GetDC(h):(HDC)a;
  RECT r;GetClientRect(h,&r);
  {Graphics g(dc);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
   caption(g,13,0,r.right-16,r.bottom,15,r.right<390?L"Search music":L"Search tracks, artists, albums or folders",libMuted);}
  if(msg==WM_PAINT)ReleaseDC(h,dc);
 }
 return result;
}
static LRESULT CALLBACK rowProc(HWND h,UINT msg,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 static int pressed=-1;
 if(msg==WM_CHAR&&a==1){ListView_SetItemState(h,-1,LVIS_SELECTED,LVIS_SELECTED);return 0;}
 if((msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP)&&(a&(MK_CONTROL|MK_SHIFT))){
  pressed=-1;return DefSubclassProc(h,msg,a,b);
 }
 if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK||msg==WM_LBUTTONUP){
  LVHITTESTINFO hit={};hit.pt={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
  int row=ListView_HitTest(h,&hit);
  if(msg==WM_LBUTTONDOWN){
   pressed=row;
   if(row>=0){
    SetFocus(h);SetCapture(h);
    ListView_SetItemState(h,-1,0,LVIS_SELECTED);ListView_SetSelectionMark(h,row);
    ListView_SetItemState(h,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
   }
  }else if(msg==WM_LBUTTONUP){
   bool valid=pressed>=0&&row==pressed&&GetCapture()==h;
   pressed=-1;if(GetCapture()==h)ReleaseCapture();
   if(valid)PostMessageW(library,WM_APP+70,row,hit.pt.x<=52);
  }
  return 0;
 }
 if(msg==WM_CAPTURECHANGED)pressed=-1;
 if(msg==WM_MOUSEMOVE||msg==WM_MOUSELEAVE){
  LVHITTESTINFO hit={};hit.pt={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
  int next=msg==WM_MOUSELEAVE?-1:ListView_HitTest(h,&hit);
  if(next!=hotRow){
   if(hotRow>=0)ListView_RedrawItems(h,hotRow,hotRow);
   hotRow=next;
   if(next>=0){ListView_RedrawItems(h,next,next);TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,h};TrackMouseEvent(&e);}
  }
 }
 return DefSubclassProc(h,msg,a,b);
}
static HWND overControl;
static void paintControl(HWND h,HDC dc){
 RECT r;GetClientRect(h,&r);int w=r.right,height=r.bottom,id=GetDlgCtrlID(h);
 if(!w||!height)return;
 Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 g.SetSmoothingMode(SmoothingModeNone);
 POINT pt={};MapWindowPoints(h,library,&pt,1);
 SolidBrush bg(libBg);g.FillRectangle(&bg,0,0,w,height);
 if(pt.y<186){
  LinearGradientBrush wash(Rect(0,-pt.y,w,186),viewMode==1?Color(255,83,58,156):Color(255,39,39,42),libBg,LinearGradientModeVertical);
  wash.SetWrapMode(WrapModeTileFlipXY);g.FillRectangle(&wash,0,0,w,min(height,186-int(pt.y)));
 }
 g.SetSmoothingMode(SmoothingModeAntiAlias);
 bool hot=overControl==h,focus=GetFocus()==h,active=id==10+viewMode;
 bool primary=id==1||id==4,tab=id>=10,enabled=IsWindowEnabled(h);
 bool down=id==8?SendMessageW(h,CB_GETDROPPEDSTATE,0,0):(SendMessageW(h,BM_GETSTATE,0,0)&BST_PUSHED)!=0;
 Color fill=primary?mint:active?paper:tab?Color(25,255,255,255):Color(255,44,44,44);
 if(hot||down)fill=primary?(down?Color(255,41,191,102):Color(255,96,242,154)):active?Color(255,225,225,229):Color(255,63,62,70);
 if(!enabled)fill=Color(255,36,36,40);
 Color ink=!enabled?libMuted:primary||active?libBg:paper;
 WCHAR title[MAX_PATH+32]={};GetWindowTextW(h,title,MAX_PATH+32);
 if(tab){
  if(active||focus||hot)block(g,10,height-4,w-20,2,1,active?mint:Color(200,164,164,168));
  caption(g,0,down,w,height-2,15,title,active||focus||hot?paper:libMuted,true,true);return;
 }
 int pad=down?2:1,rad=id==8?10:9;
 block(g,pad,pad,w-pad*2,height-pad*2,rad,fill);
 GraphicsPath outline;rounded(outline,RectF(1,1,w-2,height-2),rad);
 if(focus&&!hot&&!(SendMessageW(h,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){Pen border(mint,1.f);g.DrawPath(&border,&outline);}

 if(id==8){
  caption(g,15,0,w-51,height,15,title,paper,true);
  caption(g,w-36,0,28,height,12,down?L"\ue70e":L"\ue70d",paper,false,true,true);return;
 }

 const WCHAR* icons[]={L"",L"\ue8b7",L"\ue7f8",L"\ue72c",L"\ue768",L"\ue8e5"};
 Font font(textFace(true),15,FontStyleRegular,UnitPixel);RectF bounds;
 g.MeasureString(title,-1,&font,PointF(0,0),StringFormat::GenericTypographic(),&bounds);
 int x=max(6,int((w-bounds.Width-26)/2));
 caption(g,x,down,18,height,16,id==4&&!wcscmp(title,L"Pause")?L"\ue769":id==3&&scanner?L"\ue711":icons[id],ink,false,true,true);
 caption(g,x+26,down,w-x-28,height,15,title,ink,true);
}
static LRESULT CALLBACK controlProc(HWND h,UINT msg,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_NCPAINT:if(GetDlgCtrlID(h)!=8)return 0;break;
 case WM_PRINT:case WM_PRINTCLIENT:paintControl(h,(HDC)a);return 0;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);paintControl(h,dc);EndPaint(h,&ps);return 0;}
 case WM_SETCURSOR:SetCursor(LoadCursor(NULL,IDC_HAND));return TRUE;
 case WM_MOUSEMOVE:if(overControl!=h){overControl=h;TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h};TrackMouseEvent(&t);InvalidateRect(h,NULL,FALSE);}break;
 case WM_MOUSELEAVE:if(overControl==h)overControl=NULL;InvalidateRect(h,NULL,FALSE);break;
 case WM_ENABLE:case WM_SETFOCUS:case WM_KILLFOCUS:case BM_SETSTATE:case CB_SETCURSEL:case CB_SHOWDROPDOWN:case WM_SETTEXT:
  {auto result=DefSubclassProc(h,msg,a,b);InvalidateRect(h,NULL,FALSE);return result;}
 }
 return DefSubclassProc(h,msg,a,b);
}
static LRESULT CALLBACK libraryProc(HWND h,UINT m,WPARAM a,LPARAM b){
 if(popupMessage(m,b))return TRUE;
 switch(m){
 case WM_DROPFILES:return SendMessageW(owner,m,a,b);
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
  RECT r=ps.rcPaint;int w=r.right-r.left,ht=r.bottom-r.top;
  if(w&&ht){
   HDC buf=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,w,ht);
   if(buf&&bmp){
    auto old=SelectObject(buf,bmp);SetViewportOrgEx(buf,-r.left,-r.top,NULL);
    libPaint(h,buf);SetViewportOrgEx(buf,0,0,NULL);BitBlt(dc,r.left,r.top,w,ht,buf,0,0,SRCCOPY);
    SelectObject(buf,old);
   }else libPaint(h,dc);
   DeleteObject(bmp);DeleteDC(buf);
  }EndPaint(h,&ps);return 0;}
 case WM_PRINTCLIENT:libPaint(h,(HDC)a);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_LBUTTONUP:{
  int x=GET_X_LPARAM(b)-26,y=GET_Y_LPARAM(b);
  RECT r;GetClientRect(h,&r);
  if(y>=252&&y<285&&x>=0&&!shownSongs.empty())for(int i=0;i<5;i++)if(x<colX(r.right-52,i+1)){
   reverseOrder=i==sortColumn?!reverseOrder:false;sortColumn=i;filterSongs(false);break;
  }
  return 0;}
 case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={710,525};return 0;
 case WM_APP+67:publishTracks();return 0;
 case WM_APP+70:if(a<shownSongs.size())playSelection((int)a,b!=0);return 0;
 case WM_TIMER:
  if(a==2){KillTimer(h,2);filterSongs(false);}
  else if(scanner){
   publishTracks();
   SetWindowTextW(statusLabel,(L"Scanning    /    "+std::to_wstring(checkedFiles.load())+L" checked    /    "+std::to_wstring(songs.size())+L" in library").c_str());
  }return 0;
 case readyMsg:{
  auto job=(Scan*)b;KillTimer(h,1);publishTracks();
  CloseHandle(scanner);scanner=NULL;activeScan=nullptr;
  EnableWindow(GetDlgItem(h,1),TRUE);EnableWindow(GetDlgItem(h,2),TRUE);SetWindowTextW(scanButton,L"Refresh");
  if(accepted)rememberSource(job->source);
  size_t previousSize=songs.size();bool saved=persistLibrary();if(songs.size()!=previousSize)updateLibraryView();
  Text status=std::to_wstring(songs.size())+L" tracks    /    ";
  if(!saved)status+=L"Unable to save index. Check write access.";
  else if(job->stopped)status+=L"Stopped. Imported tracks kept.";
  else if(!accepted)status+=L"No supported tracks found.";
  else status+=std::to_wstring(accepted.load())+L" matches    /    "+std::to_wstring(skipped.load())+L" skipped paths";
  SetWindowTextW(statusLabel,status.c_str());
  delete job;return 0;}
 case WM_COMMAND:
  if((HWND)b==searchField&&HIWORD(a)==EN_CHANGE){if(globalEdit&&!copyingQuery){
    WCHAR value[512]={};GetWindowTextW(searchField,value,512);
    copyingQuery=true;SetWindowTextW(globalEdit,value);copyingQuery=false;
   }
   SetTimer(h,2,25,NULL);return 0;}
  if((HWND)b==folders&&HIWORD(a)==CBN_SELCHANGE){InvalidateRect(folders,NULL,FALSE);filterSongs(false);return 0;}
  if(HIWORD(a)!=BN_CLICKED||!b||(HWND)b!=GetDlgItem(h,LOWORD(a)))return 0;
  switch(LOWORD(a)){
   case 10:case 11:case 12:
    visitPage(LOWORD(a)-10);
    for(int i=10;i<=12;i++)InvalidateRect(GetDlgItem(h,i),NULL,FALSE);break;
   case 13:visitPage(-1);break;
   case 1:folderPicker();break;
   case 2:if(!scanner)startScan(L"*");break;
   case 3:if(scanner)cancelled=true;else if(where.empty())folderPicker();else startScan(where);break;

   case 5:choose(false);dirty=true;InvalidateRect(owner,NULL,FALSE);break;
  }return 0;
 case WM_NOTIFY:{
  auto hdr=(NMHDR*)b;
  if(hdr->hwndFrom!=results)break;
  if(hdr->code==NM_CUSTOMDRAW){
   auto draw=(NMLVCUSTOMDRAW*)b;
   if(draw->nmcd.dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYITEMDRAW;
   if(draw->nmcd.dwDrawStage==CDDS_ITEMPREPAINT){libRow(results,draw);return CDRF_SKIPDEFAULT;}
   return CDRF_DODEFAULT;
  }
  if(hdr->code==LVN_GETDISPINFOW){
   auto& item=((NMLVDISPINFOW*)b)->item;
   if(item.iItem<0||item.iItem>=(int)shownSongs.size()||!(item.mask&LVIF_TEXT))return 0;
   auto& s=atSong(shownSongs[item.iItem]);
   WCHAR dur[32]={};clockText(dur,s.seconds*10000000);
   Text value=item.iSubItem==0?s.title:item.iSubItem==1?(s.artist.empty()?L"Unknown artist":s.artist):item.iSubItem==2?(s.album.empty()?baseName(directory(s.path)):s.album):item.iSubItem==3?baseName(directory(s.path)):Text(dur);
   lstrcpynW(item.pszText,value.c_str(),item.cchTextMax);return 0;
  }
  if(hdr->code==LVN_COLUMNCLICK){
   int by=((NMLISTVIEW*)b)->iSubItem;reverseOrder=by==sortColumn?!reverseOrder:false;sortColumn=by;filterSongs(false);return 0;
  }
  if(hdr->code==LVN_ITEMCHANGED)return 0;
  if(hdr->code==NM_RCLICK){
   auto hit=(NMITEMACTIVATE*)b;
   if(hit->iItem>=0){
    songMenu(hit->iItem);
   }
   return 0;
  }
  if(hdr->code==NM_RETURN)playSelection();
  return 0;}
 case WM_SIZE:if(results){
  int w=LOWORD(b),height=HIWORD(b);
  MoveWindow(searchField,61,211,w-330,22,TRUE);MoveWindow(folders,w-243,201,216,310,TRUE);
  MoveWindow(results,26,286,w-52,max(10,height-357),TRUE);
  MoveWindow(statusLabel,28,height-47,w-56,27,TRUE);
  for(int i=0;i<5;i++)ListView_SetColumnWidth(results,i,colX(w-52,i+1)-colX(w-52,i));
  InvalidateRect(h,NULL,FALSE);}return 0;
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
  if((HWND)b==folders){SetTextColor((HDC)a,RGB(13,18,25));SetBkColor((HDC)a,RGB(245,245,245));return (LRESULT)GetStockObject(WHITE_BRUSH);}
  SetTextColor((HDC)a,RGB(226,231,235));SetBkColor((HDC)a,m==WM_CTLCOLOREDIT?RGB(38,38,42):RGB(18,18,18));return (LRESULT)(m==WM_CTLCOLOREDIT?field:pane);
 case WM_MEASUREITEM:((MEASUREITEMSTRUCT*)b)->itemHeight=34;return TRUE;
 case WM_DRAWITEM:{
  auto d=(DRAWITEMSTRUCT*)b;
  if(d->hwndItem==folders){
   FillRect(d->hDC,&d->rcItem,(d->itemState&ODS_SELECTED)?(HBRUSH)GetStockObject(DKGRAY_BRUSH):field);
   if(d->itemID!=(UINT)-1){WCHAR path[MAX_PATH+24]={};SendMessageW(folders,CB_GETLBTEXT,d->itemID,(LPARAM)path);
    RECT r=d->rcItem;r.left+=8;SetTextColor(d->hDC,RGB(238,240,243));SetBkMode(d->hDC,TRANSPARENT);
    DrawTextW(d->hDC,path,-1,&r,DT_VCENTER|DT_SINGLELINE|DT_PATH_ELLIPSIS|DT_NOPREFIX);}
   return TRUE;
  }
  paintControl(d->hwndItem,d->hDC);return TRUE;}
 }
 return DefWindowProcW(h,m,a,b);
}
static void fitSearch(){
 if(!globalEdit)return;
 RECT r;GetClientRect(owner,&r);
 int height=MulDiv(r.bottom,64,900);
 if(r.right<850||height<26){ShowWindow(globalEdit,SW_HIDE);return;}
 SetWindowPos(globalEdit,HWND_TOP,MulDiv(r.right,584,1440),(height-22)/2,
  MulDiv(r.right,319,1440),22,SWP_SHOWWINDOW|SWP_NOACTIVATE);
}
static void fitLibrary(){
 if(!library||!(GetWindowLongW(library,GWL_STYLE)&WS_CHILD))return;
 RECT r;GetClientRect(owner,&r);int w=r.right,h=r.bottom;
 if(w<=0||h<=0)return;
 int left=w>=1270&&h>=635?MulDiv(w,state[channel("compact")]?84:318,1440):0;
 int edge=left?MulDiv(w,1103,1440):w;
 int top=w>=850?MulDiv(h,64,900):0;
 int bottom=w>=850&&h>=535?MulDiv(h,805,900):h;
 MoveWindow(library,left,top,edge-left,bottom-top,FALSE);
 RedrawWindow(library,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
static void showLibrary(int view,int column){
 viewMode=view;sortColumn=column;reverseOrder=false;
 mergeLatest();
 if(!library){
  INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&ic);
  pane=CreateSolidBrush(RGB(18,18,18));field=CreateSolidBrush(RGB(38,38,42));
  WNDCLASSW wc={};wc.style=CS_HREDRAW|CS_VREDRAW;wc.hInstance=application;wc.lpfnWndProc=libraryProc;wc.lpszClassName=L"VayLocalLibrary";
  wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=pane;RegisterClassW(&wc);
  RECT area;GetClientRect(owner,&area);bool dock=area.right>=850&&area.bottom>=550;
  library=CreateWindowW(wc.lpszClassName,L"VayFy  /  Offline library",(dock?WS_CHILD:WS_OVERLAPPEDWINDOW)|WS_CLIPCHILDREN,dock?0:CW_USEDEFAULT,dock?0:CW_USEDEFAULT,1050,min(790,GetSystemMetrics(SM_CYSCREEN)-85),dock?owner:GetAncestor(owner,GA_ROOT),NULL,application,NULL);
  DragAcceptFiles(library,TRUE);
  libraryFont=CreateFontW(-15,0,0,0,500,0,0,0,DEFAULT_CHARSET,0,0,5,0,textFace(false));
  heading=CreateFontW(-24,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,5,0,textFace(false));
  auto control=[](const WCHAR* cls,const WCHAR* label,int id,int x,int y,int w,int h,DWORD style){
   HWND c=CreateWindowW(cls,label,WS_CHILD|WS_VISIBLE|style,x,y,w,h,library,(HMENU)(INT_PTR)id,application,NULL);
   if(!wcscmp(cls,L"BUTTON")||id==8){
    SetWindowSubclass(c,controlProc,1,0);
    if(id!=8)SetWindowRgn(c,CreateRoundRectRgn(1,1,w,h,id>=10?1:18,id>=10?1:18),TRUE);
   }
   SendMessageW(c,WM_SETFONT,(WPARAM)libraryFont,0);return c;};
  control(L"BUTTON",L"Add folder",1,26,140,166,42,BS_OWNERDRAW|WS_TABSTOP);
  control(L"BUTTON",L"Scan PC",2,200,140,150,42,BS_OWNERDRAW|WS_TABSTOP);
  scanButton=control(L"BUTTON",L"Refresh",3,358,140,120,42,BS_OWNERDRAW|WS_TABSTOP);
  control(L"BUTTON",L"Add files",5,486,140,136,42,BS_OWNERDRAW|WS_TABSTOP);

  control(L"BUTTON",L"All",10,185,13,64,36,BS_OWNERDRAW|WS_TABSTOP);
  control(L"BUTTON",L"Liked",11,255,13,80,36,BS_OWNERDRAW|WS_TABSTOP);
  control(L"BUTTON",L"Recent",12,341,13,90,36,BS_OWNERDRAW|WS_TABSTOP);
  control(L"BUTTON",L"Queue",13,437,13,90,36,BS_OWNERDRAW|WS_TABSTOP);
  searchField=control(L"EDIT",L"",7,0,0,0,0,WS_TABSTOP|ES_AUTOHSCROLL);
  SetWindowSubclass(searchField,searchProc,2,0);
  folders=control(L"COMBOBOX",L"",8,0,0,0,0,CBS_DROPDOWNLIST|CBS_HASSTRINGS|CBS_OWNERDRAWFIXED|WS_TABSTOP|WS_VSCROLL);
  statusLabel=control(L"STATIC",L"",9,0,0,0,0,0);
  results=control(WC_LISTVIEWW,L"",6,0,0,0,0,LVS_NOCOLUMNHEADER|LVS_OWNERDATA|LVS_REPORT|LVS_SHOWSELALWAYS|WS_TABSTOP);
  SetWindowSubclass(results,rowProc,3,0);
  HIMAGELIST spacing=ImageList_Create(1,52,ILC_COLOR32,1,1);
  ListView_SetImageList(results,spacing,LVSIL_SMALL);
  ListView_SetExtendedListViewStyle(results,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
  ListView_SetBkColor(results,RGB(18,18,18));ListView_SetTextBkColor(results,RGB(18,18,18));ListView_SetTextColor(results,RGB(234,236,240));
  const WCHAR* titles[]={L"Title",L"Artist",L"Album",L"Folder",L"Length"};
  for(int i=0;i<5;i++){LVCOLUMNW col={};col.mask=LVCF_TEXT|LVCF_WIDTH;col.cx=i==4?72:135;col.pszText=(WCHAR*)titles[i];ListView_InsertColumn(results,i,&col);}
  auto theme=(HRESULT(WINAPI*)(HWND,LPCWSTR,LPCWSTR))GetProcAddress(LoadLibraryW(L"uxtheme.dll"),"SetWindowTheme");
  if(theme){theme(results,L"DarkMode_Explorer",NULL);theme(folders,L"DarkMode_Explorer",NULL);}
  if(globalEdit)SendMessageW(globalEdit,WM_SETFONT,(WPARAM)libraryFont,TRUE);
  SendMessageW(searchField,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(8,8));
  RECT r;GetClientRect(library,&r);SendMessageW(library,WM_SIZE,0,MAKELPARAM(r.right,r.bottom));filterSongs(true);
 }
 fitLibrary();SendMessageW(folders,CB_SETCURSEL,0,0);SetWindowTextW(searchField,L"");filterSongs(true);
 ShowWindow(library,SW_SHOW);InvalidateRect(library,NULL,TRUE);
 for(int i=10;i<=12;i++)InvalidateRect(GetDlgItem(library,i),NULL,FALSE);
 fitSearch();SetFocus(searchField);
}

struct MusicPage {
 int view=-1,column=-1;
 bool reverse=false;
 Text query;
};
static std::vector<MusicPage> backPages,forwardPages;
static MusicPage currentPage(){
 if(!library||!IsWindowVisible(library))return {};
 WCHAR q[1024]={};GetWindowTextW(searchField,q,1024);
 return {viewMode,sortColumn,reverseOrder,q};
}
static void pushPage(std::vector<MusicPage>& stack,MusicPage page){
 if(stack.size()>=64)stack.erase(stack.begin());
 stack.push_back(page);
}
static void visitPage(int view,int column){
 auto current=currentPage();
 if(current.view!=view||current.column!=column||!current.query.empty()){
  pushPage(backPages,current);forwardPages.clear();
 }
 if(view<0){
  if(library)ShowWindow(library,SW_HIDE);
  queuePage=trackIndex/8;trackRevision++;SetFocus(owner);
 }else showLibrary(view,column);
}
static void navigatePage(bool forward){
 auto& source=forward?forwardPages:backPages;
 if(source.empty())return;
 pushPage(forward?backPages:forwardPages,currentPage());
 auto page=source.back();source.pop_back();
 if(page.view<0){
  if(library)ShowWindow(library,SW_HIDE);
  SetFocus(owner);
 }else{
  showLibrary(page.view,page.column);
  reverseOrder=page.reverse;SetWindowTextW(searchField,page.query.c_str());filterSongs(false);
 }
 dirty=true;InvalidateRect(owner,NULL,FALSE);
}
