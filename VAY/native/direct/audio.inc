#include <dshow.h>
#include <commdlg.h>
#include <shellapi.h>
#include <cwchar>
static HWND owner;
static IGraphBuilder* graph;
static IMediaControl* player;
static IMediaSeeking* timeline;
static IBasicAudio* mix;
static IMediaEvent* events;
static LONGLONG length100ns,current100ns;
#include <vector>
#include <string>
static std::vector<std::wstring> paths;
static WCHAR nameBuffer[256],elapsedText[32],durationText[32];
static int queuePage;
static int trackCount,trackIndex,revision,shown=-1,playing,seekKey,volumeKey,repeatKey,shuffleKey;
static bool silentTest;static int trackRevision,lastTrackRevision=-1;
static int channel(const char* s){
 for(int i=0;items[i].kind!=DONE;i++)if((items[i].kind==TAP||items[i].kind==METER||items[i].kind==COND)&&!strcmp(items[i].text,s))return keys[i];
 return 1024;
}
static void syncTrack(){
 state[playing]=0;state[seekKey]=0;
 current100ns=length100ns=0;nameBuffer[0]=0;revision++;trackRevision++;state[channel("loaded")]=0;state[channel("like")]=state[channel("song")]=0;
}
template<class T>static void release(T*& ptr){if(ptr)ptr->Release();ptr=nullptr;}
static void unload(){
 if(owner)KillTimer(owner,32);
 if(player)player->Stop();
 release(events);release(mix);release(timeline);release(player);release(graph);syncTrack();
}
static bool musicExtension(const WCHAR* ext){
 if(!ext)return false;
 for(auto name:{L".mp3",L".wav",L".flac",L".m4a",L".wma",L".ogg"})
  if(!_wcsicmp(ext,name))return true;
 return false;
}
static bool localAudio(const WCHAR* p){
 const WCHAR* ext=wcsrchr(p,'.');
 return p&&wcslen(p)>3&&p[1]==L':'&&p[2]==L'\\'&&musicExtension(ext)&&GetFileAttributesW(p)!=INVALID_FILE_ATTRIBUTES;
}
static bool play(bool on){
 if(!player)return false;
 HRESULT result=on?player->Run():player->Pause();
 if(FAILED(result))return false;
 state[playing]=on;
 if(owner){if(on)SetTimer(owner,32,200,NULL);else KillTimer(owner,32);}
 return true;
}
static void level(){
 int pct=state[volumeKey];
 if(mix)mix->put_Volume(pct&&!silentTest?LONG(2000*log10(pct/100.)):-10000);
}
static bool jump(LONGLONG target){
 if(!timeline)return false;
 target=max(0LL,min(target,length100ns));
 if(FAILED(timeline->SetPositions(&target,AM_SEEKING_AbsolutePositioning,nullptr,AM_SEEKING_NoPositioning)))return false;
 current100ns=target;state[seekKey]=int(target*100/max(1LL,length100ns));revision++;return true;
}
static unsigned coverId(const std::wstring& path){
 unsigned hash=0;for(auto ch:path)hash=hash*31+ch;
 return hash%12;
}
static void rememberPlay(const std::wstring&);
static HRESULT lastAudioResult;
#include <dsound.h>
#include <dmodshow.h>
static int eqMode;
static bool supportsEQ(const WCHAR *path){
 auto ext=wcsrchr(path,L'.');
 return ext&&(!_wcsicmp(ext,L".mp3")||!_wcsicmp(ext,L".wav")||!_wcsicmp(ext,L".ogg"));
}
static const WCHAR* presets[]={L"Flat",L"Bass +4 dB",L"Voice +3 dB",L"Treble +3 dB",L"Bass -4 dB"};
static IPin* freePin(IBaseFilter* filter,PIN_DIRECTION direction){
 IEnumPins* pins=nullptr;if(FAILED(filter->EnumPins(&pins)))return nullptr;
 IPin* p=nullptr;
 while(pins->Next(1,&p,nullptr)==S_OK){
  PIN_DIRECTION dir;IPin* other=nullptr;
  if(SUCCEEDED(p->QueryDirection(&dir))&&dir==direction&&p->ConnectedTo(&other)==VFW_E_NOT_CONNECTED)break;
  release(other);release(p);
 }
 pins->Release();return p;
}
// Find the final PCM connection, after decoding. A failed candidate is discarded intact.
static HRESULT equalize(IGraphBuilder* graph){
 const GUID wrapper={0x94297043,0xbd82,0x4dfd,{0xb0,0xde,0x81,0x77,0x73,0x9c,0x6d,0x20}};
 const GUID initID={0x52d6f586,0x9f0f,0x4824,{0x8f,0xc8,0xe3,0x2c,0xa0,0x49,0x30,0xc2}};
 const GUID effect={0x120ced89,0x3bf4,0x4173,{0xa1,0x32,0x3c,0xb4,0x06,0xcf,0x32,0x31}};
 const GUID category={0xf3602b3f,0x0592,0x48df,{0xa4,0xcd,0x67,0x47,0x21,0xe7,0xeb,0xeb}};
 const GUID params={0xc03ca9fe,0xfe90,0x4204,{0x80,0x78,0x82,0x33,0x4c,0xd1,0x77,0xda}};
 IEnumFilters* filters=nullptr;IBaseFilter* filter=nullptr;IPin *src=nullptr,*sink=nullptr;
 if(FAILED(graph->EnumFilters(&filters)))return E_FAIL;
 while(!sink&&filters->Next(1,&filter,nullptr)==S_OK){
  IEnumPins* pins=nullptr;
  if(SUCCEEDED(filter->EnumPins(&pins))){
   IPin* pin=nullptr;
   while(pins->Next(1,&pin,nullptr)==S_OK){
    PIN_DIRECTION dir;AM_MEDIA_TYPE mt={};
    if(SUCCEEDED(pin->QueryDirection(&dir))&&dir==PINDIR_INPUT&&SUCCEEDED(pin->ConnectionMediaType(&mt))){
     if(mt.majortype==MEDIATYPE_Audio&&(mt.subtype==MEDIASUBTYPE_PCM||mt.subtype==MEDIASUBTYPE_IEEE_FLOAT)&&SUCCEEDED(pin->ConnectedTo(&src)))sink=pin;
     CoTaskMemFree(mt.pbFormat);release(mt.pUnk);
    }
    if(sink)break;
    pin->Release();
   }
   pins->Release();
  }
  filter->Release();
 }
 filters->Release();if(!sink)return VFW_E_TYPE_NOT_ACCEPTED;
 IBaseFilter* fx=nullptr;IDMOWrapperFilter* init=nullptr;IDirectSoundFXParamEq* param=nullptr;
 HRESULT hr=CoCreateInstance(wrapper,nullptr,CLSCTX_INPROC_SERVER,IID_IBaseFilter,(void**)&fx);
 if(SUCCEEDED(hr))hr=fx->QueryInterface(initID,(void**)&init);
 if(SUCCEEDED(hr))hr=init->Init(effect,category);
 if(SUCCEEDED(hr))hr=graph->AddFilter(fx,L"VayFy Equalizer");
 IPin *in=SUCCEEDED(hr)?freePin(fx,PINDIR_INPUT):nullptr,*out=SUCCEEDED(hr)?freePin(fx,PINDIR_OUTPUT):nullptr;
 if(SUCCEEDED(hr)&&(!in||!out))hr=E_FAIL;
 if(SUCCEEDED(hr))hr=graph->Disconnect(src);
 if(SUCCEEDED(hr))hr=graph->Disconnect(sink);
 if(SUCCEEDED(hr))hr=graph->ConnectDirect(src,in,nullptr);
 if(SUCCEEDED(hr))hr=graph->ConnectDirect(out,sink,nullptr);
 if(SUCCEEDED(hr))hr=fx->QueryInterface(params,(void**)&param);
 if(SUCCEEDED(hr)){
  DSFXParamEq cfg={eqMode==2?1600.f:eqMode==3?6500.f:110.f,18.f,eqMode==4?-4.f:eqMode==1?4.f:3.f};
  hr=param->SetAllParameters(&cfg);
  DSFXParamEq actual={};
  if(SUCCEEDED(hr))hr=param->GetAllParameters(&actual);
  if(SUCCEEDED(hr)&&fabs(actual.fGain-cfg.fGain)>.1)hr=E_FAIL;
 }
 release(param);release(in);release(out);release(init);release(fx);release(sink);release(src);return hr;
}
struct Candidate{
 IGraphBuilder* graph=nullptr;
 IMediaControl* player=nullptr;
 IMediaSeeking* timeline=nullptr;
 IBasicAudio* mix=nullptr;
 IMediaEvent* events=nullptr;
 LONGLONG duration=0;
 ~Candidate(){if(player)player->Stop();release(events);release(mix);release(timeline);release(player);release(graph);}
 HRESULT prepare(const WCHAR* path){
  if(!localAudio(path))return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
  HRESULT hr=CoCreateInstance(CLSID_FilterGraph,NULL,CLSCTX_INPROC_SERVER,IID_IGraphBuilder,(void**)&graph);
  if(SUCCEEDED(hr))hr=graph->RenderFile(path,NULL);
  if(SUCCEEDED(hr)&&eqMode){
   if(supportsEQ(path))hr=equalize(graph);
   else if(silentTest)puts("EQ bypass for this format");
  }
  if(SUCCEEDED(hr))hr=graph->QueryInterface(IID_IMediaControl,(void**)&player);
  if(SUCCEEDED(hr))hr=graph->QueryInterface(IID_IMediaSeeking,(void**)&timeline);
  if(SUCCEEDED(hr))hr=graph->QueryInterface(IID_IBasicAudio,(void**)&mix);
  if(SUCCEEDED(hr))hr=graph->QueryInterface(IID_IMediaEvent,(void**)&events);
  if(SUCCEEDED(hr))hr=timeline->GetDuration(&duration);
  if(FAILED(hr))return hr;
  if(duration<=0)return E_FAIL;
  HRESULT muted=mix->put_Volume(-10000);if(silentTest&&FAILED(muted))return muted;
  return player->Run();
 }
};
// Shuffle state belongs to one queue. Only commit a move after playback starts.
struct ShuffleDeck {
 std::vector<int> remaining,history;
 int size=0,cursor=0;
 unsigned seed=1;
 unsigned randomIndex(unsigned count){
  seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
  return (unsigned)(((unsigned long long)seed*count)>>32);
 }
 void reset(){size=0;remaining.clear();history.clear();cursor=0;}
 void refill(int current){
  remaining.clear();
  for(int i=0;i<size;++i)if(i!=current)remaining.push_back(i);
  for(unsigned i=(unsigned)remaining.size();i>1;--i)
   std::swap(remaining[i-1],remaining[randomIndex(i)]);
 }
 template<class Load> bool move(int count,int current,int dir,Load load){
  if(count<2)return false;
  if(count!=size||history.empty()||history[cursor]!=current){
   reset();size=count;history.push_back(current);refill(current);
  }
  int attempts=0;
  for(int i=cursor+dir;i>=0&&i<(int)history.size()&&attempts<32;i+=dir){
   if(history[i]==current)continue;
   ++attempts;
   if(load(history[i])){cursor=i;return true;}
  }
  if(dir<0)return false;
  if(remaining.empty()){
   refill(current);
   remaining.push_back(current);
   std::swap(remaining.back(),remaining[randomIndex(size-1)]);
  }
  while(!remaining.empty()&&attempts++<32){
   int next=remaining.back();remaining.pop_back();
   if(next==current)continue;
   if(!load(next))continue;
   history.resize(cursor+1);history.push_back(next);++cursor;
   if(cursor>=2048){history.erase(history.begin(),history.begin()+1024);cursor-=1024;}
   return true;
  }
  return false;
 }
};
// End shuffle state

static ShuffleDeck deck;
static bool loadTrack(int index,bool notify=true,bool navigating=false){
 if(trackCount<1)return false;
 index=(trackCount+index)%trackCount;
 const WCHAR *path=paths[index].c_str();
 Candidate next;
 lastAudioResult=next.prepare(path);
 if(FAILED(lastAudioResult)){
  if(notify&&!silentTest){
   WCHAR reason[512]={};swprintf(reason,512,L"%ls\n\n%ls\nError 0x%08lX",wcsrchr(path,L'\\')?wcsrchr(path,L'\\')+1:path,
    localAudio(path)?L"Check the audio device and file format, or choose another track.":L"File moved or unavailable. Add the folder again.",(unsigned long)lastAudioResult);
   MessageBoxW(owner,reason,L"Cannot play track",MB_ICONWARNING);
  }
  return false;
 }
 unload();
 if(!navigating)deck.reset();
 trackIndex=index;length100ns=next.duration;
 std::swap(graph,next.graph);std::swap(player,next.player);std::swap(timeline,next.timeline);
 std::swap(mix,next.mix);std::swap(events,next.events);
 level();state[playing]=1;if(owner)SetTimer(owner,32,160,NULL);
 if(!silentTest)rememberPlay(paths[trackIndex]);
 queuePage=trackIndex/8;state[channel("loaded")]=1;state[channel("song")]=coverId(paths[trackIndex])+1;
 const WCHAR* part=wcsrchr(path,L'\\');
 wcsncpy(nameBuffer,part?part+1:path,255);nameBuffer[255]=0;
 WCHAR* dot=wcsrchr(nameBuffer,L'.');if(dot)*dot=0;
 if(owner)SetWindowTextW(owner,(std::wstring(nameBuffer)+L"  —  VayFy").c_str());
 return true;
}
static void addTrack(const WCHAR *p){
 if(wcslen(p)<MAX_PATH&&localAudio(p)){paths.emplace_back(p);trackCount=(int)paths.size();}
}
static bool importFiles(std::vector<std::wstring>,bool);
static bool choose(bool playNow=true){
 static WCHAR files[32768];files[0]=0;
 OPENFILENAMEW of={sizeof(of)};of.hwndOwner=owner;of.lpstrFile=files;of.nMaxFile=32768;
 of.lpstrTitle=playNow?L"Open and play":L"Add files to your library";
 of.lpstrFilter=L"Local music\0*.mp3;*.wav;*.flac;*.m4a;*.wma;*.ogg\0\0";
 of.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
 if(!GetOpenFileNameW(&of)){
  if(CommDlgExtendedError()==FNERR_BUFFERTOOSMALL)MessageBoxW(owner,L"Choose fewer files, or use Add folder.",L"VayFy",MB_ICONINFORMATION);
  return false;
 }
 WCHAR* p=files+wcslen(files)+1;
 std::vector<std::wstring> chosen;
 if(!*p)chosen.emplace_back(files);
 else for(;*p;p+=wcslen(p)+1){
  WCHAR path[MAX_PATH];if(wcslen(files)+wcslen(p)+2>MAX_PATH)continue;
  swprintf(path,MAX_PATH,L"%ls\\%ls",files,p);chosen.emplace_back(path);
 }
 return importFiles(std::move(chosen),playNow);
}
static void playFirstAvailable();
static void advance(int dir){
 if(!trackCount){playFirstAvailable();return;}
 if(state[shuffleKey]&&trackCount>1){
  if(!deck.size)deck.seed=(unsigned)GetTickCount64()|1;
  if(deck.move(trackCount,trackIndex,dir,[](int n){return loadTrack(n,false,true);}))return;
  if(dir<0){jump(0);return;}
 }else{
 int first=(trackIndex+dir+trackCount)%trackCount;
 for(int step=0;step<min(trackCount,32);++step){
  int next=(first+(dir<0?-step:step)+trackCount)%trackCount;
  if(trackCount>1&&next==trackIndex)continue;
  if(loadTrack(next,false))return;
 }
 }
 if(player)play(false);
 if(owner)MessageBoxW(owner,L"No playable next track found. Check your audio output or choose a different file.",L"VayFy",MB_ICONINFORMATION);
}
static void toggle(){
 if(!player){playFirstAvailable();return;}
 if(!state[playing]&&current100ns>=length100ns)jump(0);
 play(!state[playing]);
}
static void tick(){
 if(!timeline)return;
 LONGLONG pos=0;
 if(SUCCEEDED(timeline->GetCurrentPosition(&pos))){
  if(pos/10000000!=current100ns/10000000)revision++;
  current100ns=pos;state[seekKey]=int(min(100LL,pos*100/max(1LL,length100ns)));
 }
 long code;LONG_PTR a,b;
 while(events&&events->GetEvent(&code,&a,&b,0)==S_OK){
  events->FreeEventParams(code,a,b);
  if(code==EC_COMPLETE){
   if(state[repeatKey]){jump(0);play(true);}
   else if(trackCount>1)advance(1);
   else{play(false);jump(0);}
   return;
  }
  if(code==EC_ERRORABORT){unload();return;}
 }
}
static void clockText(WCHAR* dst,LONGLONG value){
 long s=long(value/10000000);swprintf(dst,32,L"%ld:%02ld",s/60,s%60);
}
static void trackMetadata(const std::wstring&,bool,WCHAR*);
static void musicText(const char* key,WCHAR *s){
 if(!strncmp(key,"$track",6)){
  int id=queuePage*8+atoi(key+6);
  if(id>=0&&id<trackCount){
   const WCHAR *name=wcsrchr(paths[id].c_str(),L'\\');
   swprintf(s,520,L"%ls%ls",trackIndex==id?L">  ":L"",name?name+1:paths[id].c_str());
  }else s[0]=0;
 }
 if(!strcmp(key,"$page"))swprintf(s,520,L"Page %d / %d",queuePage+1,(trackCount+7)/8);
 if(!strcmp(key,"$folder")&&player){
  std::wstring value=paths[trackIndex];value.resize(value.find_last_of(L"\\"));
  value=value.substr(value.find_last_of(L"\\")+1);wcsncpy(s,value.c_str(),510);s[510]=0;
 }
 if(!strcmp(key,"$format"))wcscpy(s,player?wcsrchr(paths[trackIndex].c_str(),L'.')+1:L"");
 if(!strcmp(key,"$title"))wcscpy(s,player?nameBuffer:L"Choose local music");
 if(player&&(!strcmp(key,"$title")||!strcmp(key,"$artist")))trackMetadata(paths[trackIndex],!strcmp(key,"$artist"),s);
 if(!player&&!strcmp(key,"$artist"))wcscpy(s,L"Drop local audio files here");
 if(!strcmp(key,"$time"))clockText(s,current100ns);
 if(!strcmp(key,"$length"))clockText(s,length100ns);
 if(!strcmp(key,"$index")){
  if(trackCount)swprintf(s,520,L"Local music   •   %d / %d",trackIndex+1,trackCount);
  else wcscpy(s,L"Drop local audio files here");
 }
}
static int testAudio(const WCHAR *path){
 silentTest=true;addTrack(path);if(!trackCount){puts("Unavailable file or unsupported extension");return 27;}if(!loadTrack(0)){printf("Playback HRESULT %08lx\n",(unsigned long)lastAudioResult);return 21;}
 // Some decoders preroll asynchronously. Require measured progress within two seconds.
 for(int i=0;i<40&&current100ns<3000000;i++){Sleep(50);tick();}
 auto start=current100ns;
 if(start<3000000||!play(false))return 22;
 OAFilterState fs;player->GetState(1500,&fs);
 if(!jump(length100ns/2))return 23;
 LONGLONG pos=0;timeline->GetCurrentPosition(&pos);
 if(llabs(pos-length100ns/2)>1500000)return 24;
 if(!play(true))return 25;for(int i=0;i<40;i++){Sleep(50);tick();if(current100ns>=pos+3000000)break;}
 printf("duration %lld ms, initial %lld ms, seek %lld ms, resumed %lld ms\n",length100ns/10000,start/10000,pos/10000,current100ns/10000);
 return current100ns>=pos+3000000?0:26;
}
