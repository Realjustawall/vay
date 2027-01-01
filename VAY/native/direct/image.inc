// Direct AMD64 forms. The compiler carries a prelinked, timestamp-free UI host.
namespace image {
static void u32(S& s,unsigned x){s.append((const char*)&x,4);}
static unsigned alignUp(unsigned x,unsigned a){return (x+a-1)&~(a-1);}
static S emit(const Compiler& c){
 verifyForm(c);
 require(c.program.size()<=4096&&c.initial.size()<=4096,"PE form limit exceeded");
 S ir,ops;
 u32(ir,c.initial.size());u32(ir,c.program.size());
 for(double v:c.initial)ir.append((const char*)&v,8);
 for(const auto& r:c.program){
  for(int x:{int(r.kind),r.slot,r.a,r.b,r.op,int(ops.size())})u32(ir,unsigned(x));
  ir+=r.label;ir+=char(0);
  if(r.kind==Compiler::Kind::CALC){
   // Win64 leaf: RCX points to slots. XMM0 holds the scalar result.
   const unsigned char scalar[]={0x58,0x5c,0x59,0x5e};
   ops+="\xf2\x0f\x10\x81";u32(ops,r.a*8);
   ops+="\xf2\x0f";ops+=char(scalar[r.op]);ops+=char(0x81);u32(ops,r.b*8);
   ops+=char(0xc3);
  }
 }
 u32(ir,ir.size());u32(ops,ops.size());
 S out((const char*)imageHost,sizeof imageHost);
 out.reserve(out.size()+ir.size()+ops.size()+8192);
 auto nt=(IMAGE_NT_HEADERS64*)(out.data()+((IMAGE_DOS_HEADER*)out.data())->e_lfanew);
 auto& opt=nt->OptionalHeader;
 auto table=IMAGE_FIRST_SECTION(nt);
 require(nt->FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64&&opt.FileAlignment==512&&opt.SectionAlignment==4096,"Unexpected host ABI");
 require((char*)(table+nt->FileHeader.NumberOfSections+2)<=out.data()+opt.SizeOfHeaders,"Host section table full");
 auto append=[&](const char* name,const S& bytes,bool executable){
  // Use only zero file padding outside the linked virtual extent.
  // Keep data read-only and instructions RX, preserving every existing RVA.
  for(unsigned i=0;i<nt->FileHeader.NumberOfSections;i++){
   auto& t=table[i];
   if(strncmp((const char*)t.Name,executable?".text":".rdata",8))continue;
   const unsigned len=t.Misc.VirtualSize;
   if(len+bytes.size()>t.SizeOfRawData||t.PointerToRawData+t.SizeOfRawData>sizeof imageHost)continue;
   char* p=out.data()+t.PointerToRawData+len;
   if(!all_of(p,p+bytes.size(),[](char ch){return !ch;}))continue;
   memcpy(p,bytes.data(),bytes.size());t.Misc.VirtualSize+=bytes.size();
   return;
  }
  auto& s=table[nt->FileHeader.NumberOfSections++];
  s={};memcpy(s.Name,name,strlen(name));
  s.PointerToRawData=alignUp(out.size(),512);s.SizeOfRawData=alignUp(bytes.size(),512);
  s.VirtualAddress=opt.SizeOfImage;s.Misc.VirtualSize=bytes.size();
  s.Characteristics=IMAGE_SCN_MEM_READ|(executable?(IMAGE_SCN_CNT_CODE|IMAGE_SCN_MEM_EXECUTE):IMAGE_SCN_CNT_INITIALIZED_DATA);
  opt.SizeOfImage+=alignUp(bytes.size(),4096);
  (executable?opt.SizeOfCode:opt.SizeOfInitializedData)+=s.SizeOfRawData;
  out.resize(s.PointerToRawData);out+=bytes;out.resize(s.PointerToRawData+s.SizeOfRawData);
 };
 opt.CheckSum=0;append(".vayir",ir,false);append(".vayop",ops,true);
 return out;
}
struct Lock {
 HANDLE file=INVALID_HANDLE_VALUE;
 explicit Lock(const wstring& name){
  for(int i=0;i<200;i++){
   file=CreateFileW(name.c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
   if(file!=INVALID_HANDLE_VALUE)return;
   if(GetLastError()!=ERROR_FILE_EXISTS&&GetLastError()!=ERROR_ACCESS_DENIED)break;
   Sleep(5);
  }
  throw runtime_error("Cannot lock build output");
 }
 ~Lock(){CloseHandle(file);}
};
static bool sameFile(const wchar_t* path,const S& data){
 HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return false;
 LARGE_INTEGER len;
 bool ok=GetFileSizeEx(f,&len)&&len.QuadPart==(long long)data.size();
 char buf[8192];
 for(size_t i=0;ok&&i<data.size();i+=sizeof buf){
  DWORD n=0,amount=DWORD(min(sizeof buf,data.size()-i));
  ok=ReadFile(f,buf,amount,&n,nullptr)&&n==amount&&!memcmp(buf,data.data()+i,n);
 }
 CloseHandle(f);return ok;
}
static void build(const Compiler& c,const wchar_t* source,const wchar_t* dest,bool rebuild){
 require(codec::suffix(dest,L".exe"),"Expected exe");
 WCHAR path[MAX_PATH],*name=nullptr;
 DWORD len=GetFullPathNameW(dest,MAX_PATH,path,&name);
 require(len&&len<MAX_PATH&&name&&!wcschr(name,L':'),"Bad output path");
 wstring target(path);*name=0;
 S data=emit(c);
 S owner="VAY-PE1";
 wstring receipt=target+L".vay-owner";
 if(rebuild){
  // Refuse replacement of unowned files or outputs from another source.
  WCHAR src[MAX_PATH];
  DWORD n=GetFullPathNameW(source,MAX_PATH,src,nullptr);
  require(n&&n<MAX_PATH&&_wcsicmp(src,target.c_str()),"Invalid source/output pair");
  owner.append((const char*)src,n*sizeof(wchar_t));
  owner.append((const char*)target.c_str(),target.size()*sizeof(wchar_t));
  // Read-only fast path. Comparison holds a handle to one immutable image.
  DWORD flags=GetFileAttributesW(dest);
  if(flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))
      &&sameFile(receipt.c_str(),owner)&&sameFile(dest,data)){puts("unchanged");return;}
 }
 Lock guard(target+L".building");
 auto attr=GetFileAttributesW(dest);
 if(rebuild){
  if(!sameFile(receipt.c_str(),owner)){
   require(attr==INVALID_FILE_ATTRIBUTES,"Output not owned by this build");
   Temp claim(path);claim.write(owner.data(),owner.size());
   require(MoveFileW(claim.name,receipt.c_str()),"Cannot claim build path");
  }
 }
 if(attr!=INVALID_FILE_ATTRIBUTES){
  require(rebuild,"Output exists");
  require(!(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"Unsafe output");
  if(sameFile(dest,data)){puts("unchanged");return;}
 }
 Temp stage(path);stage.write(data.data(),data.size());
 require(MoveFileExW(stage.name,dest,(rebuild&&attr!=INVALID_FILE_ATTRIBUTES)?MOVEFILE_REPLACE_EXISTING:0),"Cannot publish PE");
 puts("built");
}
}
