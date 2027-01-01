#include <windows.h>
#include <algorithm>
#include <process.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <climits>
#include <cstdio>
#include <cctype>
#include <charconv>
#include "templates.h"
#include "runtime.h"
#include <map>
using namespace std;
using S=string;
static void require(bool ok,const char* msg){if(!ok)throw runtime_error(msg);}
static S escaped(const S& text){
 S out="\"";
 for(unsigned char c:text){char b[6];sprintf(b,"\\%03o",c);out+=b;}
 return out+"\"";
}
#include "records.inc"
#include "board.inc"
#include "pe.inc"
struct Compiler {
 int workers=0;
 bool network=false;
 int taskList=-1,taskInput=-1;bool taskView=false;
 static bool kernel(const S& op){
 #define KERNEL(name) if(op==#name)return true;
 #include "kernels.def"
 #undef KERNEL
 return false;
 }
 S src;
 size_t pos=0;
 int count=0,regs=0,counters=0;
 void skip(){while(pos<src.size()&&isspace((unsigned char)src[pos]))++pos;}
 bool eat(char c){skip();if(pos<src.size()&&src[pos]==c){++pos;return true;}return false;}
 void expect(char c){require(eat(c),"Unexpected token");}
 int number(){
  skip();size_t start=pos;
  if(src[pos]=='-')++pos;
  require(isdigit((unsigned char)src[pos]),"Expected integer");
  while(isdigit((unsigned char)src[pos]))++pos;
  require(pos-start<=11,"Integer out of range");
  int v=0;
  auto parsed=from_chars(src.data()+start,src.data()+pos,v);
  require(parsed.ec==errc()&&parsed.ptr==src.data()+pos&&v!=INT_MIN,"Integer out of range");
  return v;
 }
 #include "names.inc"
 S str(){
  expect('"');S result;
  while(pos<src.size()){
   char ch=src[pos++];
   if(ch=='"'){require(result.size()<=512,"Text exceeds 512 bytes");return result;}
   require((unsigned char)ch>=32,"Unescaped control character");
   if(ch=='\\'){
    require(pos<src.size(),"Incomplete escape");
    ch=src[pos++];
    if(ch=='n')ch='\n';else if(ch=='r')ch='\r';else if(ch=='t')ch='\t';
    else require(ch=='"'||ch=='\\'||ch=='/',"Use literal UTF-8 text or a supported escape");
   }
   result+=ch;
  }
  throw runtime_error("Unclosed string");
 }
 #include "lower.inc"
 void counter(int n,int up,int down,int reset){
  require(up>0&&down>0,"Steps must be positive");
  int slot=256+counters++;
  privateSlots.push_back(n);
  row(Kind::OUTPUT,"Count",slot);row(Kind::ADD,"-"+to_string(down),slot,-down);
  row(Kind::ADD,"+"+to_string(up),slot,up);row(Kind::SET,"Reset",slot,reset);
 }
 #include "surface.inc"
 #include "analytics.inc"
 #include "visual.inc"
 #include "canvas.inc"
 #include "workspace.inc"
 void parse(){
  require(src.find('\0')==S::npos&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,src.data(),src.size(),nullptr,0)>0,"Invalid UTF-8 source");
  if(src.substr(0,3)=="\xef\xbb\xbf")pos=3;
  expect('@');expect('A');expect('.');
  if(needsWorkspace()){workspaceParse();return;}
  for(;;){
   skip();if(pos==src.size())break;
   require(++count<=(canvasMode?1024:256),"Instruction limit exceeded");
   instruction=pos;size_t start=pos;while(isalpha((unsigned char)src[pos]))++pos;
   S op=src.substr(start,pos-start);expect('{');
   require(!workers,"A reduction must be the only instruction");
   if(op=="P"||op=="S"||op=="L"){
    require(!visual||taskList>=0||taskInput>=0,"Cannot mix scene and list");
    require(!taskView&&program.empty()&&!workers&&regs==count-1,"Unexpected task instruction");
    visual=true;
    if(op=="P"){require(taskList<0,"Duplicate list");taskList=regs++;}
    else if(op=="S"){require(taskInput<0,"Duplicate input");taskInput=regs++;}
    else {
     require(taskList>=0&&taskInput>=0&&number()==taskList,"Expected list register");
     expect(',');require(number()==taskInput,"Expected string register");taskView=true;
    }
   }
   else if(taskList>=0||taskInput>=0)throw runtime_error("Unsupported mixed task view");
   else if(kernel(op)){
    require(count==1,"Kernel must start program");
    S type=str();expect(',');S operation=str();expect(',');S transport=str();expect(',');workers=number();
    require(type=="i32"&&operation=="sum","Expected i32 sum");
    network=transport=="http";
    require((network&&workers==1)||(transport=="file"&&workers>=1&&workers<=16),"Expected file with 1..16 workers or http with 1");
   }
   else if(surface&&op=="Ge")endView();
   else if(surface&&op!="Ui")throw runtime_error("Expected Ui or Ge");
   else if(canvasMode)canvasOp(op);
   else if(op=="Canvas"&&visual&&count==2){cw=val(100,4096);ch=arg(100,4096);canvasMode=true;}
   else if(op=="Cn"){require(count==1,"Cn must start scene");visual=true;} else if(op=="A"&&count==1){str();visual=true;}
   else if(visual||op=="Th"||op=="Kit"){require(!regs&&program.empty(),"Unexpected scene");visual=true;visualOp(op);}
   else if(op=="Form")formula();
   else if(op=="Let"||op=="Input"||op=="Show"||op=="On")binding(op);
   else if(op=="T"||op=="Tx")row(op=="T"?Kind::TITLE:Kind::TEXT,str());
   else if(op=="El"){
    auto tag=str();expect(',');str();expect(',');
    require(tag=="span"||tag=="strong"||tag=="p"||tag=="label"||tag=="div"||tag=="small"||(tag.size()==2&&tag[0]=='h'&&tag[1]>='1'&&tag[1]<='6'),"Unsupported native element");
    row(tag[0]=='h'?Kind::TITLE:Kind::TEXT,str());
   }else if(op=="Nm"){
    int n=number();expect(',');int u=number();expect(',');int d=number();expect(',');counter(n,u,d,number());
   }else if(op=="N"||op=="I"||op=="In"){
    int n=number();initial.push_back(n);
    if(op=="In")expect(',');
    if(op!="N")row(Kind::INPUT,op=="In"?str():"Number "+to_string(regs+1),regs);
    regs++;
   }else if(op=="V")row(Kind::OUTPUT,"Result",reg());
   else if(op=="B"){
    int i=reg();expect(',');int v=number();expect(',');int mode=number();require(mode==0||mode==1,"Invalid button mode");
    row(mode?Kind::SET:Kind::ADD,S(mode?"Set ":v>=0?"+":"")+to_string(v),i,v);
   }else if(op=="C"){
    int a=reg();expect(',');int b=reg();expect(',');int out=reg();expect(',');int f=number();
    require(f>=0&&f<4,"Unknown arithmetic operation");row(Kind::CALC,S(1,"+-*/"[f]),out,a,b,f);
   }else throw runtime_error("Unsupported native instruction: "+op);
   expect('}');
  }
  require(taskView||(taskList<0&&taskInput<0),"Missing task view");
  if(surface)finishSurface();
  require(!analytics||(records&&cards&&ledger),"Dashboard requires sample, kpi and ledger");
  require(!nesting&&(!canvasMode||!layers.empty()),"Invalid canvas");require(stack.size()==1,"Unclosed group");require(count>0,"Empty program");
 }
 S emit(){
  if(workspace){S out=workspaceRuntime;out.replace(out.find("/*instructions*/"),16,instructions);return out;}
  if(taskView)return taskRuntime;
  if(surface)return surfaceCode();
  if(analytics){S out=analyticsRuntime;out.replace(out.find("/*parts*/"),9,parts);return out;}
  if(canvasMode)return canvasSource();
  if(visual){S out=scene;out.replace(out.find("/*choices*/"),11,stateInit);out.replace(out.find("/*bindings*/"),12,bindings);if(folders){out.replace(out.find("/*folder*/"),10,folderCode);out="#define FOLDERS 1\n"+out;}out.replace(out.find("/*widgets*/"),11,widgets?widgetCode:"");if(widgets)out="#define WIDGETS 1\n"+out;out.replace(out.find("/*frames*/"),10,frames);out.replace(out.find("/*nodes*/"),9,nodes);out.replace(out.find("/*rules*/"),9,rules);return out;}
  return reference();
 }
};
struct Temp {
 wchar_t name[MAX_PATH]={};
 explicit Temp(const wchar_t* dir){
  require(GetTempFileNameW(dir,L"vay",0,name)!=0,"Cannot stage build file");
 }
 ~Temp(){DeleteFileW(name);}
 void write(const void* data,size_t n){
  FILE* f=_wfopen(name,L"wb");require(f,"Cannot write build file");
  auto size=fwrite(data,1,n,f);int err=fclose(f);
  require(!err&&size==n,"Write failed");
 }
};
#include "compute.inc"
#include "universal.inc"
static S json(const S& value){
 S out="\"";
 for(unsigned char ch:value){
  if(ch=='"'||ch=='\\')out+='\\';
  if(ch<32){char buf[8];sprintf(buf,"\\u%04x",ch);out+=buf;}else out+=ch;
 }
 return out+"\"";
}
#include "codec.inc"
#include "compat_cli.inc"
#include "debug.inc"
#include "image.inc"
#include "planner.inc"
#include "android.inc"
// Optional package beside the compiler. Only the native training executable is launched.
static int torchCommand(int argc,wchar_t** argv){
 require(argc>=3,
         "Usage: vay torch train DATA MODEL CLASSES BATCH EPOCHS RATE | vay torch predict DATA MODEL LABELS | vay torch text DATA MODEL WIDTH LAYERS CONTEXT STEPS BATCH | vay retorch MODEL PROMPT LENGTH [TEMPERATURE [TOP_K [SEED]]]");
 wchar_t path[32768];
 DWORD n=GetModuleFileNameW(nullptr,path,32768);
 require(n&&n<32768,"Cannot locate VAY");
 wstring exe(path);
 exe.resize(exe.find_last_of(L"\\/")+1);
 bool textMode=!wcscmp(argv[1],L"torch")&&!wcscmp(argv[2],L"text");
 exe+=textMode?L"train-text.exe":!wcscmp(argv[1],L"retorch")?L"vayretorch.exe":L"vaytorch.exe";
 vector<wstring> args={L"vay.exe"};
 for(int i=textMode?3:2;i<argc;i++){
  wstring arg(argv[i]);
  require(!arg.empty()&&arg.find_first_of(L"\"\r\n")==wstring::npos&&arg.back()!=L'\\',"Invalid argument");
  args.push_back(L"\""+arg+L"\"");
 }
 vector<const wchar_t*> raw;
 for(auto& arg:args)raw.push_back(arg.c_str());
 raw.push_back(nullptr);
 auto status=_wspawnv(_P_WAIT,exe.c_str(),raw.data());
 require(status!=-1,"Build the Compute modules beside vay.exe");
 return int(status);
}
int wmain(int argc,wchar_t** argv){
 Compiler c;
 bool report=argc==3&&!wcscmp(argv[1],L"diagnose");
 const char* phase="input";
 try {
  if(argc==2&&!wcscmp(argv[1],L"registry")){puts(legacyRegistry);return 0;}
  if(argc==4&&!wcscmp(argv[1],L"matrix"))return compat::matrix(argv[2],argv[3]);
  if((argc==2||argc==3)&&!wcscmp(argv[1],L"init"))return compat::init(argc==3?argv[2]:L"app.vay");
  if(argc==4&&!wcscmp(argv[1],L"compute"))return compute::build(argv[2],argv[3]);
  if(argc>=2&&(!wcscmp(argv[1],L"torch")||!wcscmp(argv[1],L"retorch")))return torchCommand(argc,argv);
  if(argc>=2&&!wcscmp(argv[1],L"android"))return androidCommand(argc,argv);
  if(argc==3&&!wcscmp(argv[1],L"plan-memory"))return arena::plan(argv[2]);
  if(argc==2&&!wcscmp(argv[1],L"vocabulary")){codec::vocabulary();return 0;}
  bool pack=argc==4&&!wcscmp(argv[1],L"pack");
  bool unpack=argc==4&&!wcscmp(argv[1],L"unpack");
  bool convert=pack||unpack||(argc==4&&!wcscmp(argv[1],L"tokens"));
  if((argc==2||argc==3)&&!wcscmp(argv[1],L"pixel-copy")){
   WCHAR module[MAX_PATH];GetModuleFileNameW(NULL,module,MAX_PATH);
   wstring script=wstring(module).substr(0,wstring(module).find_last_of(L"\\/")+1)+L"pixel.py";
   auto quote=[](wstring s){return L"\""+s+L"\"";};
   int rc=argc==2?_wspawnlp(_P_WAIT,L"python.exe",L"python.exe",quote(script).c_str(),nullptr):
     _wspawnlp(_P_WAIT,L"python.exe",L"python.exe",quote(script).c_str(),quote(argv[2]).c_str(),L"--build",nullptr);
   require(rc==0,"Pixel Copy failed. Install Python 3 with Pillow and Tk.");return 0;
  }
  if(argc==3&&!wcscmp(argv[1],L"inspect")){inspect(argv[2]);return 0;}
  bool rebuild=argc==4&&!wcscmp(argv[1],L"rebuild-pe");
  bool debug=argc==4&&!wcscmp(argv[1],L"build-debug");
  bool native=debug||argc>=2&&!wcscmp(argv[1],L"build-native");
  if(native&&!debug)require(argc==5,"Usage: vay build-native input.vay output windows-pe-x64|windows-x64|linux-gtk-x64|linux-x86|linux-x64|linux-arm64|android-jni-source|android-arm64-abi-probe");
  bool analyze=argc==3&&!wcscmp(argv[1],L"analyze");
  bool check=analyze||report||(argc==3&&!wcscmp(argv[1],L"check"));
  bool ref=argc==4&&!wcscmp(argv[1],L"build-c");
  require(rebuild||convert||native||check||ref||(argc==4&&!wcscmp(argv[1],L"build")),"Usage: vay check|diagnose|analyze file.vay | vay build|build-c file.vay output.exe");
  FILE* file=_wfopen(argv[2],L"rb");require(file,"Cannot read source");
  fseek(file,0,SEEK_END);long size=ftell(file);rewind(file);if(size<=0||size>(codec::suffix(argv[2],L".vnt")?16777248:codec::suffix(argv[2],L".vnb")?4194316:4194304)){fclose(file);throw runtime_error("Invalid source size");}c.src.resize(size);size_t len=fread(&c.src[0],1,c.src.size(),file);bool bad=ferror(file);fclose(file);
  require(!bad&&len==size_t(size),"Source too large or unreadable");c.src.resize(len);
  bool encoded=codec::decode(c.src,argv[2]);
  require(!unpack||encoded,"Expected .vnt or .vnb input");
  phase="parse";c.parse();phase="ir";c.finalize();
  if(convert){phase="output";codec::publish(c.src,argv[3],pack,unpack);return 0;}
  if(analyze){
   verifyForm(c);
   printf("{\"schema\":1,\"family\":\"form\",\"slots\":[");
   for(size_t i=0;i<c.initial.size();++i){
    S name;
    for(const auto& entry:c.names)if(entry.second==int(i))name=entry.first;
    printf("%s{\"id\":%zu,\"name\":%s,\"initial\":%d}",i?",":"",i,json(name).c_str(),c.initial[i]);
   }
   printf("],\"rows\":[");
   const char* kind[]={"text","title","input","output","add","set","calc"};
   for(size_t i=0;i<c.program.size();++i){
    const auto& r=c.program[i];
    printf("%s{\"byte\":%zu,\"kind\":\"%s\",\"label\":%s",i?",":"",r.source,kind[int(r.kind)],json(r.label).c_str());
    if(r.kind>=Compiler::Kind::INPUT)printf(",\"slot\":%d",r.slot);
    if(r.kind==Compiler::Kind::CALC)printf(",\"operands\":[%d,%d],\"operator\":\"%c\"",r.a,r.b,"+-*/"[r.op]);
    if(r.kind==Compiler::Kind::SET||r.kind==Compiler::Kind::ADD)printf(",\"immediate\":%d",r.a);
    putchar('}');
   }
   puts("]}");return 0;
  }
  phase="asset";c.embed(argv[2],L"");c.attach(argv[2],L"");
  if(rebuild||(native&&!debug&&!wcscmp(argv[4],L"windows-pe-x64"))){image::build(c,argv[2],argv[3],rebuild);return 0;}
  if(native){
   phase="native";
   fprintf(stderr,"backend=native experimental target=%ls fallback=disabled\n",debug?L"windows-debug":argv[4]);
   if(!debug&&wcscmp(argv[4],L"windows-x64")){crossModule(c,argv[4],argv[3]);return 0;}
   require(sizeof(void*)==8,"Use an x64 compiler for windows-x64");
   verifyForm(c);
  }
  if(!check){
   wstring dest=argv[3];require(dest.size()>4&&!_wcsicmp(dest.c_str()+dest.size()-4,L".exe"),"Expected .exe destination");
   require(GetFileAttributesW(dest.c_str())==INVALID_FILE_ATTRIBUTES,"Output exists");
   wchar_t temp[MAX_PATH],full[MAX_PATH],*base=nullptr;
   DWORD n=GetTempPathW(MAX_PATH,temp);require(n&&n<MAX_PATH,"Invalid temp directory");
   n=GetFullPathNameW(dest.c_str(),MAX_PATH,full,&base);
   require(n&&n<MAX_PATH&&base&&dest.find(L'"')==wstring::npos,"Invalid path");
   *base=0;
   Temp source(temp),obj(temp),stage(full);
   bool direct=!native&&sizeof(void*)==8&&!ref&&!c.visual&&!c.workers;
   auto code=debug?debugModule(c):native?formData(c,true):c.workers?"#define NETWORK "+to_string(c.network)+"\n#define WORKERS "+to_string(c.workers)+"\n"+reduceCode:direct?c.assembly():c.emit();
   source.write(code.data(),code.size());
   auto quote=[](wstring path){return L"\""+path+L"\"";};
   wstring in=quote(source.name),out=quote(stage.name);
   if(native&&!debug)obj.write(eventObject,sizeof eventObject);
   else if(direct&&c.staticText())obj.write(textObject,sizeof textObject);
   else if(direct)obj.write(runtimeObject,sizeof runtimeObject);
   WCHAR location[MAX_PATH]={};GetModuleFileNameW(NULL,location,MAX_PATH);
   wstring lib=wstring(location).substr(0,wstring(location).find_last_of(L"\\/")+1)+L"libwebpdecoder.a";
   auto status=debug?_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"c",L"-std=c11",L"-O0",in.c_str(),L"-o",out.c_str(),(wchar_t*)0):native?_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"c",L"-std=c11",L"-Os",in.c_str(),L"-x",L"none",quote(obj.name).c_str(),L"-o",out.c_str(),L"-s",L"-mwindows",L"-lgdi32",L"-lcomdlg32",L"-lcomctl32",L"-lshell32",(wchar_t*)0):c.workers?_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"c",L"-std=c11",L"-municode",L"-O3",L"-s",in.c_str(),L"-o",out.c_str(),c.network?L"-lwinhttp":L"-lkernel32",(wchar_t*)0):direct?_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"assembler",in.c_str(),L"-x",L"none",quote(obj.name).c_str(),L"-o",out.c_str(),L"-s",L"-mwindows",L"-lgdi32",L"-lcomdlg32",L"-lcomctl32",L"-lshell32",(wchar_t*)0):(c.workspace||c.surface||c.analytics||c.canvasMode)?_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"c++",L"-std=c++17",c.workspace?L"-fexceptions":L"-fno-exceptions",L"-fno-rtti",c.webp?L"-Oz":L"-Os",c.webp?L"-Wl,--gc-sections":L"-fno-ident",L"-s",L"-mwindows",in.c_str(),L"-o",out.c_str(),L"-x",L"none",c.webp?quote(lib).c_str():L"-lkernel32",c.workspace?L"-lmfplay":L"-lkernel32",L"-lgdiplus",L"-lole32",L"-lmfuuid",L"-lstrmiids",L"-lcomctl32",L"-luuid",L"-lcomdlg32",L"-lshell32",L"-lgdi32",L"-static",L"-lstdc++",(wchar_t*)0):_wspawnl(_P_WAIT,GCC_PATH,L"gcc",L"-x",L"c",L"-std=c11",L"-Os",L"-s",L"-mwindows",in.c_str(),L"-o",out.c_str(),L"-lgdi32",L"-lcomdlg32",L"-lcomctl32",L"-lshell32",L"-lole32",L"-luuid",(wchar_t*)0);
   require(status==0,"GCC build failed");c.attach(argv[2],stage.name);c.embed(argv[2],stage.name);inspect(stage.name);
   require(MoveFileW(stage.name,dest.c_str()),"Cannot publish executable");
  }
  if(report){
   printf("{\"version\":1,\"ok\":true,\"backend\":\"%s\",\"instructions\":%d,\"registers\":%d,\"rows\":[",c.workers?"reduce-win64":c.surface?"surface-cpp":c.analytics?"analytics-cpp":c.canvasMode?"canvas-cpp":c.workspace?"workspace-win32":c.taskView?"tasks-win32":c.visual?"scene-c":"win64-asm",c.count,c.regs);
   for(size_t i=0;i<c.program.size();i++)printf("%s%zu",i?",":"",c.program[i].source);
   puts("]}");return 0;
  }
  printf("OK: %d instructions, %d registers\n",c.count,c.regs);return 0;
 }catch(const exception& e){
  size_t line=1,col=1;
  for(size_t i=0;i<c.pos&&i<c.src.size();i++){
   if(c.src[i]=='\n'){line++;col=1;}
   else if((c.src[i]&0xc0)!=0x80)col++;
  }
  if(report){
   printf("{\"version\":1,\"ok\":false,\"phase\":\"%s\",\"byte\":%zu,\"line\":%zu,\"column\":%zu,\"message\":%s}\n",phase,c.pos,line,col,json(e.what()).c_str());return 1;
  }
  fprintf(stderr,"Byte %zu: %s\n",c.pos,e.what());return 1;}
}
