// V1 dictionary is append-only within the version. Byte IDs are always 0..255.
namespace codec {
constexpr unsigned limit=4194304;
const S words[]={
 "@A.","Input{","Let{","On{","Show{","Canvas{","Audio{}","Atlas{",
 "Rect{","Label{","Text{","Image{","Button{","Icon{","Line{","Circle{",
 "Color{","Panel{","Card{","List{","Grid{","Font{","Stack{","Row{",
 "Column{","Window{","Chart{","Table{","Scene{","Event{","Click{",
 "Widget{","Gradient{","Shadow{","Path{","Surface{","Theme{","Layout{",
 "Parallel{","Reduce{","Http{","Request{","Fetch{","Json{","Print{",
 "Title{","Field{","Action{","Value{","State{","Data{","Style{","Size{",
 "}\r\n","}\n","    ","\r\n","\",\"",",\"#","0,0,",",0,","255","100",
 "Cn{}","T{\"","B{","R{","V{","L{","E{","N{","S{","true","false","Form{"
};
static_assert(size(words)<=256);
unsigned digest(const S& src){
 unsigned h=2166136261u;
 for(unsigned char b:src)h=(h^b)*16777619u;
 return h;
}
void vocabulary(){
 printf("{\"schema\":1,\"byteIds\":[0,255],\"firstWord\":256,\"words\":[");
 for(unsigned i=0;i<size(words);i++)printf("%s%s",i?",":"",json(words[i]).c_str());
 puts("]}");
}
S encode(const S& src,bool binary){
 vector<unsigned> index[256];
 for(unsigned j=0;j<size(words);j++)index[(unsigned char)words[j][0]].push_back(j);
 S out=binary?"VNB1":"VNT1";
 auto header=[&](unsigned n){
  if(binary)for(int i=0;i<32;i+=8)out+=char(n>>i);
  else out+=" "+to_string(n);
 };
 header(unsigned(src.size()));header(digest(src));
 for(size_t i=0;i<src.size();){
  unsigned id=(unsigned char)src[i];size_t count=1;
  for(unsigned j:index[id]){
   auto& w=words[j];
   if(w.size()>count&&!src.compare(i,w.size(),w)){id=256+j;count=w.size();}
  }
  if(!binary)out+=" "+to_string(id);
  else if(id<255)out+=char(id);
  else {out+=char(255);out+=char(id-256);}
  i+=count;
 }
 return out;
}
bool suffix(const wchar_t* file,const wchar_t* ext){
 size_t n=wcslen(file),m=wcslen(ext);
 return n>=m&&!_wcsicmp(file+n-m,ext);
}
bool decode(S& data,const wchar_t* file){
 bool binary=suffix(file,L".vnb"),text=suffix(file,L".vnt");
 if(!binary&&!text){require(data.size()<=limit,"Source too large");return false;}
 require(!data.compare(0,4,binary?"VNB1":"VNT1"),"Invalid token stream version");
 auto p=data.c_str()+4,end=data.c_str()+data.size();
 auto number=[&](){
  unsigned x=0;
  if(binary){
   require(end-p>=4,"Truncated token header");
   for(int i=0;i<32;i+=8)x|=unsigned((unsigned char)*p++)<<i;
  }else{
   require(p!=end&&*p++==' ',"Missing token separator");
   auto r=from_chars(p,end,x);require(r.ec==errc(),"Invalid token number");p=r.ptr;
  }
  return x;
 };
 unsigned len=number(),hash=number();
 require(len&&len<=limit,"Invalid decoded length");
 S out;out.reserve(len);
 while(p<end){
  unsigned id;
  if(!binary)id=number();
  else if((id=(unsigned char)*p++)==255){
   require(p<end,"Truncated token");id=256+(unsigned char)*p++;
  }
  require(id<256+size(words),"Unknown token");
  if(id<256)out+=char(id);else out+=words[id-256];
  require(out.size()<=len,"Excess token data");
 }
 require(out.size()==len&&digest(out)==hash,"Token length or checksum mismatch");
 data.swap(out);return true;
}
void publish(const S& src,const wchar_t* dest,bool binary,bool unpack){
 require(suffix(dest,unpack?L".vay":binary?L".vnb":L".vnt"),"Expected .vay, .vnb or .vnt for selected output");
 WCHAR full[MAX_PATH]={},*base=nullptr;
 DWORD n=GetFullPathNameW(dest,MAX_PATH,full,&base);
 require(n&&n<MAX_PATH&&base,"Invalid destination");*base=0;
 Temp stage(full);
 if(unpack)stage.write(src.data(),src.size());
 else {S encoded=encode(src,binary);stage.write(encoded.data(),encoded.size());}
 require(MoveFileW(stage.name,dest),"Cannot publish output (destination must be new)");
}
}
