// Read only typed operands. Legacy programs use a shared, ordered register space.
bool workspace=false;
map<int,S> attachments;
void assetAt(int id,const S& path,S allowed){
 require(path.rfind("assets/",0)==0&&path.find("..")==S::npos&&path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./")==S::npos,"Expected local asset under assets/");
 size_t pos=path.rfind('.');require(pos!=S::npos&&allowed.find("|"+path.substr(pos+1)+"|")!=S::npos,"Invalid asset type");
 attachments[id]=path;
}
void embed(wstring path,wstring dest){
 if(attachments.empty())return;
 path=path.substr(0,path.find_last_of(L"\\/")+1);
 HANDLE update=dest.empty()?nullptr:BeginUpdateResourceW(dest.c_str(),FALSE);
 require(dest.empty()||update,"Cannot open resource section");
 size_t totalBytes=0;
 try{
  for(auto &item:attachments){
   wstring full=path;
   for(auto c:item.second){
    if(c=='/'){DWORD flags=GetFileAttributesW(full.c_str());require(flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&!(flags&FILE_ATTRIBUTE_REPARSE_POINT),"Invalid asset folder");}
    full+=c;
   }
   auto flags=GetFileAttributesW(full.c_str());require(flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"Invalid asset");
   FILE *f=_wfopen(full.c_str(),L"rb");require(f,"Cannot open asset");
   fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
   if(n<=0||n>32*1024*1024||(totalBytes+=n)>64*1024*1024){fclose(f);throw runtime_error("Invalid asset size");}
   vector<char> bytes(n);auto got=fread(bytes.data(),1,n,f);fclose(f);
   require(got==bytes.size(),"Cannot read asset");
   if(update)require(UpdateResourceW(update,MAKEINTRESOURCEW(10),MAKEINTRESOURCEW(item.first),0,bytes.data(),n),"Cannot embed asset");
  }
 }catch(...){if(update)EndUpdateResourceW(update,TRUE);throw;}
 if(update)require(EndUpdateResourceW(update,FALSE),"Cannot publish resources");
}
S instructions;
bool needsWorkspace(){
 size_t saved=pos;
 while(pos<src.size()){
  skip();size_t start=pos;
  while(pos<src.size()&&isalpha((unsigned char)src[pos]))pos++;
  S op=src.substr(start,pos-start);
  if(op=="Av"||op=="Pi"||op=="Fn"||op=="Tb"||op=="E"||op=="Db"||op=="Kb"||op=="Ms"){
   pos=saved;return true;
  }
  if(!eat('{'))break;
  bool quoted=false;
  while(pos<src.size()){
   char c=src[pos++];
   if(quoted&&c=='\\'&&pos<src.size())pos++;
   else if(c=='"')quoted=!quoted;
   else if(!quoted&&c=='}')break;
  }
 }
 pos=saved;return false;
}
void workspaceParse(){
 static const map<S,S> sig={
  {"A","s"},{"Ln","si"},{"Th","iiii"},{"Ty","i"},{"G","s"},{"Hd","ss"},{"Hi","iss"},
  {"Gr","i"},{"Ge",""},{"Md","s"},{"Tx","s"},{"T","s"},{"N","i"},{"In","is"},
  {"Fn",""},{"Pa",""},{"Im","i"},{"Ld","i"},{"Op","i"},{"Se",""},{"Ca","i"},
  {"Rp","ii"},{"Br","ii"},{"Wh","iii"},{"Re",""},{"Mt","is"},{"Pr","is"},
  {"Ch","iis"},{"Vm","iis"},{"Dv","iis"},{"Ev","iiis"},{"Tb","s"},
  {"Tf","sii"},{"Nl","ss"},{"Nv","iis"},{"Pi","sss"},{"Av","sss"},{"Kb","isss"},{"Ag","ii"},{"Pn","iiss"},{"Bg","is"},{"Ts","ss"},{"Ta","s"},{"Bt","iiss"},
  {"K","ii"},{"W","is"},{"M","iiis"},{"Dc","is"},{"Mx","iis"},{"Fb","s"},{"Ms","ssi"},
  {"Db","is"},{"Al","iiis"},{"Ed","iss"},{"Q","i"},{"S",""},{"L","ii"},{"E","ii"},{"D","is"},{"Y","i"},{"R","iiis"},
  {"F","is"},{"H","iiii"},{"J",""},{"U","is"},{"Sp","ii"},{"Sr",""}
 };
 vector<S> types,groups;map<int,vector<VayField>> schemas;
 bool fn=false,app=false,slots[32]={};
 int depth=0,functions=0;
 while(true){
  skip();if(pos==src.size())break;
  require(++count<=256,"Instruction limit exceeded");
  size_t start=pos;while(pos<src.size()&&isalpha((unsigned char)src[pos]))++pos;
  S op=src.substr(start,pos-start);
  auto it=sig.find(op);if(it==sig.end())throw runtime_error("Unsupported workspace instruction: "+op);
  expect('{');int v[4]={};S txt[3];int ni=0,ns=0;bool comma=false;
  for(char t:it->second){
   if(comma)expect(',');comma=true;
   if(t=='i')v[ni++]=number();else txt[ns++]=str();
  }
  expect('}');
  int a=v[0],b=v[1],c=v[2],z=v[3],target=-1;
  auto range=[](int x,int lo,int hi){require(x>=lo&&x<=hi,"Workspace operand outside range");};
  auto ref=[&](int i,S allowed){range(i,0,int(types.size())-1);require(allowed.find(types[i])!=S::npos,"Wrong register type");};
  auto decl=[&](S kind){target=types.size();types.push_back(kind);};
  auto call=[&](int i){range(i,0,functions-1);};
  auto slot=[&](){range(a,0,31);require(app&&!slots[a],"Missing identity or duplicate slot");slots[a]=true;};
  if(fn){
   if(op=="Pa"||op=="Im"||op=="Ld"){
    if(op=="Ld")ref(a,"n");if(op=="Im")range(a,-32768,32767);depth++;
   }else if(op=="Re"){require(depth==1,"Expected one return value");fn=false;functions++;}
   else {
    if(op=="Op"){range(a,0,9);depth--;}
    else if(op=="Se")depth-=2;
    else if(op=="Ca")call(a);
    else if(op=="Rp"){call(a);range(b,1,64);}
    else if(op=="Br"){call(a);call(b);depth--;}
    else if(op=="Wh"){call(a);call(b);range(c,1,64);}
    else throw runtime_error("Invalid function body");
    require(depth>0,"VM stack underflow");
   }
  }else if(op=="Fn"){depth=0;fn=true;}
  else if(op=="A"){
   require(count==1&&!txt[0].empty()&&txt[0].size()<=64,"Invalid identity");
   for(unsigned char x:txt[0])require(isalnum(x)||x=='-'||x=='_',"Invalid identity");
   app=true;
  }else if(op=="Ln"){range(a,0,2);require(!txt[0].empty(),"Missing locale");}
  else if(op=="Th"){range(a,0,33);range(b,0,4);range(c,0,2);range(z,0,2);}
  else if(op=="Ty")range(a,0,6);
  else if(op=="N"||op=="In"||op=="D"||op=="Y"){
   range(a,-32768,32767);decl(op=="D"?"d":op=="Y"?"y":"n");
  }else if(op=="Mt"||op=="Pr")ref(a,"n");
  else if(op=="Ev"||op=="Ch"||op=="Vm"||op=="Dv"){call(a);ref(b,"n");if(op=="Ev")ref(c,"n");}
  else if(op=="Tf"){range(a,100,900);range(b,a,900);assetAt(1000+count*2,txt[0],"|woff2|ttf|");}
  else if(op=="Nl")assetAt(1000+count*2,txt[0],"|svg|png|");
  else if(op=="Nv"){range(a,0,3);range(b,0,2);}
  else if(op=="Pi")assetAt(1000+count*2,txt[0],"|png|jpg|jpeg|bmp|gif|");
  else if(op=="Av"){
   assetAt(1000+count*2,txt[0],"|wav|mp3|mp4|m4a|wmv|");
   if(!txt[2].empty())assetAt(1001+count*2,txt[2],"|png|jpg|jpeg|");
  }
  else if(op=="Kb"){
   slot();VayBoard board(txt[1],txt[2]);
  }else if(op=="Ag"){range(a,8,32);range(b,1,6);groups.push_back(op);}
  else if(op=="Ts"||op=="Dc"||op=="Pn"){if(op=="Pn")range(b,0,3);groups.push_back(op);}
  else if(op=="Ta")require(!groups.empty()&&groups.back()=="Ts","Missing tab set");
  else if(op=="Bg")range(a,0,3);
  else if(op=="Bt"){range(b,0,2);require(txt[1].size()>2&&txt[1].substr(0,2)=="./"&&txt[1].find_first_of("\\:/",2)==S::npos&&txt[1].size()>6&&txt[1].substr(txt[1].size()-4)==".csv","Expected a local CSV");}
  else if(op=="K"){slot();range(b,0,32767);decl("k");}
  else if(op=="W")ref(a,"k");
  else if(op=="M"){ref(a,"k");range(b,1,32767);range(c,0,1);}
  else if(op=="Mx"){range(a,1,1024);range(b,0,2);}
  else if(op=="Ms")range(a,0,1);
  else if(op=="Fb")require(!txt[0].empty(),"Expected explorer title");
  else if(op=="Db"){
   slot();decl("t");schemas[target]=fieldsFor(txt[0]);require(!schemas[target].empty(),"Invalid table schema");
  }else if(op=="Ed")ref(a,"t");
  else if(op=="Al"){
   ref(a,"t");range(b,0,int(schemas[a].size())-1);range(c,-32768,32767);
   require(S("qim").find(schemas[a][b].type)!=S::npos,"Alert requires numeric field");
  }
  else if(op=="Q"||op=="E"){slot();if(op=="E")range(b,0,32767);decl(op=="Q"?"q":"e");}
  else if(op=="S")decl("s");
  else if(op=="L"){ref(a,"q");ref(b,"s");}
  else if(op=="F")ref(a,"ey");
  else if(op=="R"){ref(a,"e");ref(b,"dy");range(c,0,1);}
  else if(op=="U")ref(a,"e");
  else if(op=="H"){ref(a,"dy");ref(b,"dy");ref(c,"y");range(z,0,3);}
  else if(op=="Gr"||op=="Md"||op=="Sp"){
   if(op=="Gr")range(a,0,5);
   if(op=="Sp"){range(a,20,80);range(b,0,1);}
   groups.push_back(op);
  }else if(op=="Sr"){require(!groups.empty()&&groups.back()=="Sp","Missing split");groups.back()="right";}
  else if(op=="Ge"){require(!groups.empty()&&groups.back()!="Sp","Unbalanced group");groups.pop_back();}
  else if(op=="G")require(groups.empty(),"Unclosed page group");
  else if(op!="Hd"&&op!="Hi"&&op!="T"&&op!="Tx"&&op!="J"&&op!="Tb")throw runtime_error("Instruction outside function");
  instructions+="{"+escaped(op)+","+to_string(a)+","+to_string(b)+","+to_string(c)+","+to_string(z)+","+to_string(target)+","+escaped(txt[0])+","+escaped(txt[1])+","+escaped(txt[2])+"},\n";
 }
 require(!fn&&groups.empty(),"Unclosed function or group");
 regs=int(types.size());workspace=visual=true;
}
