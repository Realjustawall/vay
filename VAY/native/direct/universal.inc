// Version 1: each event lowers to a separate straight-line arithmetic block.
// No user text becomes executable source. The caller owns the f64 slots.
static void verifyForm(const Compiler& c){
 require(!c.visual&&!c.workers,"native form backend: unsupported program family, no fallback");
 require(!c.initial.empty()&&!c.program.empty(),"Missing form storage");
 auto valid=[&](int slot){return slot>=0&&size_t(slot)<c.initial.size();};
 for(const auto& r:c.program){
  require(r.source<=c.src.size()&&r.kind>=Compiler::Kind::TEXT&&r.kind<=Compiler::Kind::CALC,"Bad row IR");
  if(r.kind>=Compiler::Kind::INPUT)require(valid(r.slot),"Invalid IR write");
  if(r.kind==Compiler::Kind::CALC)
   require(valid(r.a)&&valid(r.b)&&r.op>=0&&r.op<=3,"Invalid IR calculation");
 }
}
static S formModule(const Compiler& c,bool hot=false){
 verifyForm(c);
 S code=R"ABI(
typedef unsigned int u32;
static int in_range(double v){return v>=-9007199254740991.0&&v<=9007199254740991.0;}
)ABI";
 code+="unsigned vay_slots_v1(void){return "+to_string(c.initial.size())+";}\n";
 code+="unsigned vay_rows_v1(void){return "+to_string(c.program.size())+";}\n";
 code+="int vay_init_v1(double *v,u32 n){if(!v||n<vay_slots_v1())return 1;\n";
 for(size_t i=0;i<c.initial.size();++i)
  code+="v["+to_string(i)+"]="+to_string(c.initial[i])+".0;\n";
 code+="return 0;}\nint vay_event_v1(double *v,u32 n,u32 id,double input){if(!v||n<vay_slots_v1())return 1;\ndouble x,y,z;\n";
 // Fuse adjacent input rows whose destination slots are contiguous.
 vector<bool> grouped(c.program.size());
 for(size_t i=0;i<c.program.size();){
  const auto& row=c.program[i];
  if(row.kind!=Compiler::Kind::INPUT){++i;continue;}
  size_t j=i+1;
  while(j<c.program.size()&&c.program[j].kind==Compiler::Kind::INPUT&&
        c.program[j].slot==row.slot+int(j-i))++j;
  if(j-i>1){
   S relative="(id-"+to_string(i)+"u)";
   code+="if("+relative+"<"+to_string(j-i)+"u){v["+to_string(row.slot)+"+"+relative+"]=input;return 0;}\n";
   fill(grouped.begin()+i,grouped.begin()+j,true);
  }
  i=j;
 }
 code+="switch(id){\n";
 auto value=[](int i){return "v["+to_string(i)+"]";};
 for(size_t i=0;i<c.program.size();++i){
  auto& r=c.program[i];using K=Compiler::Kind;
  if(grouped[i]||r.kind<K::INPUT||r.kind==K::OUTPUT)continue;
  S dest=value(r.slot);
  code+="case "+to_string(i)+":\n";
  if(r.kind==K::INPUT){
   code+=dest+"=input;return 0;\n";continue;
  }
  if(r.kind==K::CALC){
   code+="x="+value(r.a)+";y="+value(r.b)+";if(!in_range(x)||!in_range(y))return 3;\n";
   if(r.op==3)code+="if(y==0)return 4;\n";
   code+="z=x"+S(1,"+-*/"[r.op])+"y;\n";
  }else{
   code+="z="+to_string(r.a)+".0;\n";
   if(r.kind==K::ADD)code+="if(!in_range("+dest+"))return 2;z+="+dest+";\n";
  }
  code+="if(!in_range(z))return 5;"+dest+"=z==0?0:z;return 0;\n";
 }
 if(hot){
  const S test="if(!v||n<vay_slots_v1())";
  for(size_t index=0;(index=code.find(test,index))!=S::npos;)
   code.replace(index,test.size(),"if(__builtin_expect(!v,0)||__builtin_expect(n<vay_slots_v1(),0))");
 }
 return code+"default:return 6;}}\n";
}
// Only the application data and straight-line event blocks vary per build.
// The compiler embeds the ABI-matched Windows host at toolchain build time.
static S formData(const Compiler& c,bool windows){
 S code=formModule(c);
 code+=R"ROWS(
typedef struct { int kind; const char *label; int slot,a,b,op; } Row;
_Static_assert(sizeof(Row)==(sizeof(void*)==8?32:24),"Form ABI");
double values[]={
)ROWS";
 for(int v:c.initial)code+=to_string(v)+".0,";
 code+="};\nconst Row rows[]={\n";
 for(const auto& r:c.program)
  code+="{"+to_string(int(r.kind))+","+escaped(r.label)+","+to_string(r.slot)+","+to_string(r.a)+","+to_string(r.b)+","+to_string(r.op)+"},\n";
 if(!windows)return code+"};\n"+gtkHost;
 return code+"};\nconst __SIZE_TYPE__ vay_count=sizeof(rows)/sizeof(*rows);\nvoid *controls[sizeof(rows)/sizeof(*rows)];\n";
}
// Linux CLI adapter for the verified, parallel i32 sum operation.
static S linuxReduction(const Compiler& c){
 require(c.workers>=1&&c.workers<=16&&!c.network,"Native Linux executable requires file reduction");
 return "#define VAY_JOBS "+to_string(c.workers)+"\n"+R"VAY(
#define _FILE_OFFSET_BITS 64
#include <pthread.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
static int64_t sum(const int32_t *data, size_t n){
 int64_t total=0;
 for(size_t i=0;i<n;i++)total+=data[i];
 return total;
}
typedef struct {int fd;off_t start,end;int64_t value;int done;} Task;
static void *reduce_slice(void *ptr){
 Task *t=ptr;
 int32_t *buf=malloc(65536);
 if(!buf)return NULL;
 for(off_t off=t->start;off<t->end;){
  size_t bytes=t->end-off<65536?(size_t)(t->end-off):65536;
  for(size_t have=0;have<bytes;){
   ssize_t got=pread(t->fd,(char*)buf+have,bytes-have,off+have);
   if(got<0&&errno==EINTR)continue;
   if(got<=0){free(buf);return NULL;}
   have+=(size_t)got;
  }
  t->value+=sum(buf,bytes/4);
  off+=bytes;
 }
 free(buf);t->done=1;return NULL;
}
int main(int argc,char** argv){
 if(argc!=2)return 2;
 if(!strcmp(argv[1],"--smoke")){
  const int32_t values[]={INT32_MIN,INT32_MAX,-4,17,3};
  return sum(values,5)!=15;
 }
 int fd=open(argv[1],O_RDONLY|O_NONBLOCK|O_CLOEXEC);
 if(fd<0)return 3;
 struct stat st;
 if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>(1LL<<32)||st.st_size%4){
  close(fd);return 2;
 }
 int64_t total=0;
 Task tasks[VAY_JOBS]={0};
 pthread_t threads[VAY_JOBS];
 off_t words=st.st_size/4;
 unsigned n=(unsigned)((st.st_size+262143)/262144);
 if(n>VAY_JOBS)n=VAY_JOBS;
 unsigned started=0;
 for(unsigned i=0;i<n;i++){
  tasks[i]=(Task){fd,(words*i/n)*4,(words*(i+1)/n)*4,0,0};
  if(n==1)reduce_slice(&tasks[i]);
  else if(pthread_create(&threads[i],NULL,reduce_slice,&tasks[i]))break;
  started++;
 }
 int ok=started==n;
 for(unsigned i=0;i<started;i++){
  if(n>1&&pthread_join(threads[i],NULL))return 3;
  ok&=tasks[i].done;total+=tasks[i].value;
 }
 close(fd);if(!ok)return 3;
 printf("{\"count\":%llu,\"sum\":%lld}\n",(unsigned long long)st.st_size/4,(long long)total);
 return 0;
}
)VAY";
}
static void crossModule(const Compiler& c,const wstring& target,const wstring& dest){
 if(target==L"android-jni-source"){
  require(dest.size()>2&&dest.substr(dest.size()-2)==L".c","Expected JNI C source");
  auto code=formData(c,true)+jniBridge;
  WCHAR full[MAX_PATH]={},*base=nullptr;
  DWORD len=GetFullPathNameW(dest.c_str(),MAX_PATH,full,&base);
  require(len&&len<MAX_PATH&&base,"Invalid JNI output path");*base=0;
  Temp stage(full);stage.write(code.data(),code.size());
  require(MoveFileW(stage.name,dest.c_str()),"Cannot publish JNI source");return;
 }
 const bool gtk=target==L"linux-gtk-x64";
 const bool android=target==L"android-arm64-abi-probe";
 const bool x86=target==L"linux-x86";
 require(gtk||android||x86||target==L"linux-x64"||target==L"linux-arm64","Unsupported native target");
 bool executable=gtk||(c.workers&&!android);
 if(executable)require(dest.size()>4&&dest.substr(dest.size()-4)==L".elf","Expected .elf executable");
 else require(dest.size()>3&&dest.substr(dest.size()-3)==L".so","Expected .so module");
 require(GetFileAttributesW(dest.c_str())==INVALID_FILE_ATTRIBUTES,"Output exists");
 const bool net=c.network&&target==L"linux-x64";
 bool hot=target==L"linux-x64";
 auto code=net?S(linuxHttp):gtk?formData(c,false):executable?linuxReduction(c):formModule(c,hot);
 const wchar_t* zig=_wgetenv(L"VAY_ZIG");
 require(zig&&wcslen(zig)>3&&zig[1]==L':'&&GetFileAttributesW(zig)!=INVALID_FILE_ATTRIBUTES,"Set VAY_ZIG to the absolute Zig executable path");
 WCHAR dir[MAX_PATH]={},full[MAX_PATH]={},*base=nullptr;
 DWORD len=GetTempPathW(MAX_PATH,dir);require(len&&len<MAX_PATH,"Invalid temporary path");
 len=GetFullPathNameW(dest.c_str(),MAX_PATH,full,&base);require(len&&len<MAX_PATH&&base,"Invalid module path");*base=0;
 Temp source(dir),stage(full);
 source.write(code.data(),code.size());
 wstring in=L"\""+wstring(source.name)+L"\"",out=L"\""+wstring(stage.name)+L"\"";
 auto triple=x86?L"x86-linux-musl":android?L"aarch64-linux-android":target==L"linux-x64"?L"x86_64-linux-musl":L"aarch64-linux-musl";
 // Freestanding ELF with no libc imports. Android target ABI probe only, not an APK.
 wstring search;
 if(gtk){
  const wchar_t* sdk=_wgetenv(L"VAY_GTK_LIB");
  require(sdk&&wcslen(sdk)>3&&sdk[1]==L':',"Set VAY_GTK_LIB to the x64 GTK linker directory");
  search=L"\"-L"+wstring(sdk)+L"\"";
 }
 wstring headers;
 if(net){
  const wchar_t* sdk=_wgetenv(L"VAY_CURL_ROOT");
  require(sdk&&wcslen(sdk)>3&&sdk[1]==L':',"Set VAY_CURL_ROOT to the x64 curl development directory");
  search=L"\"-L"+wstring(sdk)+L"\"";
  headers=L"\"-I"+wstring(sdk)+L"/usr/include/x86_64-linux-gnu\"";
 }
 auto status=net?_wspawnl(_P_WAIT,zig,L"zig",L"cc",L"-target",L"x86_64-linux-gnu",L"-x",L"c",L"-O2",L"-s",L"-fno-pie",L"-no-pie",in.c_str(),headers.c_str(),search.c_str(),L"-lcurl",L"-o",out.c_str(),(wchar_t*)0):gtk?_wspawnl(_P_WAIT,zig,L"zig",L"cc",L"-target",L"x86_64-linux-gnu",L"-x",L"c",L"-Os",L"-s",L"-fno-pie",L"-no-pie",in.c_str(),search.c_str(),L"-lgtk-3",L"-lgobject-2.0",L"-lglib-2.0",L"-o",out.c_str(),(wchar_t*)0):executable?_wspawnl(_P_WAIT,zig,L"zig",L"cc",L"-target",triple,L"-x",L"c",L"-O2",L"-pthread",L"-static",L"-s",in.c_str(),L"-o",out.c_str(),(wchar_t*)0):_wspawnl(_P_WAIT,zig,L"zig",L"cc",L"-target",triple,L"-x",L"c",hot?L"-O3":L"-Os",hot?L"-fomit-frame-pointer":L"-fno-omit-frame-pointer",L"-nostdlib",L"-ffreestanding",L"-fno-stack-protector",L"-fPIC",L"-shared",L"-Wl,-z,defs",L"-Wl,-z,max-page-size=16384",in.c_str(),L"-o",out.c_str(),(wchar_t*)0);
 require(status==0,"Native link failed");
 unsigned char hdr[64]={};FILE* f=_wfopen(stage.name,L"rb");require(f,"Missing module");
 auto got=fread(hdr,1,64,f);fclose(f);
 require(got==64&&!memcmp(hdr,"\177ELF",4)&&hdr[4]==(x86?1:2)&&hdr[5]==1&&hdr[6]==1&&hdr[16]==(executable?2:3)&&!hdr[17]&&hdr[18]==(x86?3:(gtk||target==L"linux-x64")?62:183)&&!hdr[19],"Unexpected ELF class or target");
 require(MoveFileW(stage.name,dest.c_str()),"Cannot publish module");
}

