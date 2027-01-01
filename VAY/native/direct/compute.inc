// Compute module grammar. Identifiers are mangled, never inserted as host expressions.
namespace compute {
struct Parser {
 vector<S> tokens;
 size_t i=0;
 S peek(){return i<tokens.size()?tokens[i]:"";}
 bool take(S x){if(peek()!=x)return false; ++i;return true;}
 void need(S x){if(!take(x))throw runtime_error("Expected "+x+" near "+peek());}
 S id(){
  auto s=peek();require(s.size()&&isalpha((unsigned char)s[0]),"Expected identifier");
  ++i;return "v_"+s;
 }
 void lex(const S& input){
  for(size_t k=0;k<input.size();){
   unsigned char c=input[k];
   if(isspace(c)){++k;continue;}
   if(c=='#'){while(k<input.size()&&input[k]!='\n')k++;continue;}
   size_t a=k++;
   if(isalpha(c))while(k<input.size()&&(isalnum((unsigned char)input[k])||input[k]=='_'))++k;
   else if(isdigit(c)){
    while(k<input.size()&&isdigit((unsigned char)input[k]))++k;
    if(k<input.size()&&input[k]=='.'){k++;while(k<input.size()&&isdigit((unsigned char)input[k]))++k;}
   }else if(k<input.size()&&input[k]=='='&&S("!=<>+-*").find(c)!=S::npos)++k;
   tokens.push_back(input.substr(a,k-a));
  }
 }
 S args(){
  S out="(";
  if(!take(")")){
   do{out+=expr();if(peek()==",")out+=",";}while(take(","));
   need(")");
  }
  return out+")";
 }
 S atom(){
  if(take("-"))return "(-"+atom()+")";
  if(take("(")){S x=expr();need(")");return "("+x+")";}
  S s=peek();
  if(s.size()&&isdigit((unsigned char)s[0])){++i;return s;}
  S name=id();
  if(take("("))return name+args();
  if(take("[")){S idx=expr();need("]");return name+".at("+idx+")";}
  return name;
 }
 S expr(int prec=0){
  S a=atom();
  static const map<S,int> ops={{"==",1},{"!=",1},{"<",1},{">",1},{"<=",1},{">=",1},{"+",2},{"-",2},{"*",3},{"/",3},{"%",3}};
  for(;;){
   S op=peek();auto it=ops.find(op);
   if(it==ops.end()||it->second<=prec)return a;
   ++i;S b=expr(it->second);
   a="("+a+op+b+")";
  }
 }
 S block(){
  need("{");S out="{\n";
  while(!take("}")){
   if(take("For")){
    S name=id();need(",");S n=expr();
    out+="for(int "+name+"=0;"+name+"<("+n+");++"+name+")"+block();
   }else if(take("While")){
    S test=expr();out+="while("+test+")"+block();
   }else if(take("If")){
    S test=expr();out+="if("+test+")"+block();
    if(take("Else"))out+="else "+block();
   }else{
    if(take("Buf")){S name=id();need(",");out+="Buf "+name+"(::v_size("+expr()+"))";}
    else if(take("View")){S name=id();need(",");out+="View "+name+"{"+expr()+"}";}
    else if(take("Let")){S name=id();need(",");out+="auto "+name+"="+expr();}
    else if(take("Return"))out+="return "+expr();
    else {
     out+=atom();S op=peek();
     if(op=="="||op=="+="||op=="-="||op=="*="){++i;out+=op+expr();}
    }
    need(";");out+=";\n";
   }
  }
  return out+"}\n";
 }
 S compile(S source){
  lex(source);need("Compute");
  S out=find(tokens.begin(),tokens.end(),"View")==tokens.end()?"":"#define VAY_VIEW 1\n";
  out+=computeRuntime;
  while(take("Fn")){
   S name=id();need("(");out+="double "+name+"(";
   if(!take(")")){
    do{
     if(take("Buf"))out+="Buf& ";
     else if(take("View"))out+="const View& ";
     else if(take("Int"))out+="int ";
     else {need("Real");out+="double ";}
     out+=id();if(peek()==",")out+=",";
    }while(take(","));
    need(")");
   }
   out+=")"+block();
  }
  need("Main");
  out+="int main(int argc,char** argv){ac=argc;av=argv;try "+block()+
   "catch(const std::exception& e){fprintf(stderr,\"%s\\n\",e.what());return 1;}}\n";
  require(i==tokens.size(),"Trailing Compute source");return out;
 }
};
int build(const wchar_t* input,const wchar_t* output){
 FILE* f=_wfopen(input,L"rb");require(f,"Cannot open source");
 S src;char buf[4096];while(size_t n=fread(buf,1,sizeof(buf),f))src.append(buf,n);fclose(f);
 S code=Parser().compile(src);
 wchar_t dir[MAX_PATH];require(GetTempPathW(MAX_PATH,dir)<MAX_PATH,"Temporary path too long");
 Temp temp(dir);temp.write(code.data(),code.size());
 wstring obj=L"\""+wstring(temp.name)+L"\"",dest=L"\""+wstring(output)+L"\"";
 require(GetFileAttributesW(output)==INVALID_FILE_ATTRIBUTES,"Choose a new executable path");
 wstring cc=GCC_PATH;cc.resize(cc.find_last_of(L"\\/")+1);cc+=L"g++.exe";
 auto rc=_wspawnl(_P_WAIT,cc.c_str(),L"g++",L"-x",L"c++",L"-std=c++17",L"-O3",L"-static",L"-s",L"-Werror=return-type",obj.c_str(),L"-o",dest.c_str(),nullptr);
 require(rc==0,"Compute compilation failed");return 0;
}
}
