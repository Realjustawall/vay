// Named numeric slots use the same storage and row IDs as positional forms.
map<S,int> names;
static bool identStart(char c){
 return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
}
S identifier(){
 skip();size_t start=pos;
 require(identStart(src[pos]),"Expected register name");
 while(identStart(src[pos])||(src[pos]>='0'&&src[pos]<='9')){
  require(pos-start<64,"Register name exceeds 64 bytes");
  ++pos;
 }
 return src.substr(start,pos-start);
}
int reg(){
 skip();
 if(identStart(src[pos])){
  size_t start=pos;
  auto it=names.find(identifier());
  if(it==names.end()){pos=start;throw runtime_error("Unknown register name");}
  return it->second;
 }
 int n=number();require(n>=0&&n<regs,"Invalid register");return n;
}
void binding(const S& op){
 if(op=="Let"||op=="Input"){
  skip();size_t start=pos;
  S name=identifier();
  if(names.count(name)){pos=start;throw runtime_error("Duplicate register name");}
  expect('=');
  int value=number();
  names.emplace(name,regs);
  initial.push_back(value);
  if(op=="Input")row(Kind::INPUT,eat(',')?str():name,regs);
  ++regs;
 }else if(op=="Show"){
  int slot=reg();
  S label=eat(',')?str():"Result";
  row(Kind::OUTPUT,label,slot);
 }else{
  S label=str();expect(',');
  int out=reg();expect('=');
  int a=reg();skip();
  S operators="+-*/";
  size_t operation=operators.find(src[pos]);
  require(operation!=S::npos,"Expected arithmetic operator");
  ++pos;
  int b=reg();
  row(Kind::CALC,label,out,a,b,int(operation));
 }
}
