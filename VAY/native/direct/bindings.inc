// Resolve names on the declaring component. Emit typed cells and bounded commands.
struct Decl{S name,type,value;bool immutable;};
map<int,vector<Decl>> declarations;
map<int,map<S,S>> handlers;
map<int,map<S,int>> scopes;
map<int,int> origins;
vector<Decl> cells;
S cellRows,commands;
int textCount=0,arrayCount=0;
int commandCount=0;
static vector<S> partsOf(S s,char c){
 vector<S> r;size_t p=0;
 for(;;){auto q=s.find(c,p);r.push_back(s.substr(p,q-p));if(q==S::npos)return r;p=q+1;}
}
static bool fieldName(S key){
 if(key.size()>64)return false;
 for(auto& p:partsOf(key,'.'))if(!identifier(p))return false;
 return true;
}
static int literal(S s){
 bool neg=!s.empty()&&s[0]=='-';int n=bounded(s.substr(neg),0,99999);return neg?-n:n;
}
static void validateValue(S type,S val){
 if(type=="int")literal(val);
 else if(type=="bool")require(val=="true"||val=="false","Expected true or false");
 else if(type=="text")require(val.size()<=255,"Text field exceeds 255 bytes");
 else if(type=="int[]"){
  if(!val.empty()){auto items=partsOf(val,',');require(items.size()<=64,"Array exceeds 64 items");for(auto x:items)literal(x);}
 }else throw runtime_error("Unknown field type");
}
void declareBinding(int parent,S kind,S id,S label,S arg){
 require(!parent||tree[parent].kind=="define","Declare bindings directly in a component");
 if(kind=="event"){
  require(identifier(id)&&!handlers[parent].count(id)&&arg=="-"&&!label.empty(),"Invalid event declaration");
  handlers[parent][id]=label;return;
 }
 require(fieldName(id),"Invalid field path");
 for(auto& d:declarations[parent])require(d.name!=id&&d.name.find(id+".")!=0&&id.find(d.name+".")!=0,"Conflicting field path");
 validateValue(label,arg);declarations[parent].push_back({id,label,arg,kind=="input"});
}
void allocate(int owner,int source,vector<S> f){
 origins[owner]=source;
 map<S,S> args;
 for(size_t j=2;j<f.size();j++){
  auto eq=f[j].find('=');auto k=f[j].substr(0,eq);
  require(eq!=S::npos&&!args.count(k),"Expected unique name=value");args[k]=f[j].substr(eq+1);
 }
 for(auto d:declarations[source]){
  if(args.count(d.name)){
   require(d.immutable,"Only inputs accept overrides");d.value=args[d.name];args.erase(d.name);validateValue(d.type,d.value);
  }
  require(cells.size()<1024,"Expanded state limit");
  scopes[owner][d.name]=int(cells.size());cells.push_back(d);
  int index=d.type=="text"?textCount++:d.type=="int[]"?arrayCount++:0;
  cellRows+="{"+to_string(owner)+","+escaped(d.name)+","+escaped(d.type)+","+escaped(d.value)+","+to_string(index)+"},\n";
 }
 require(args.empty(),"Unknown input");
}
int fieldIndex(int owner,S key,S type=""){
 auto& scope=scopes[owner];require(scope.count(key),"Undeclared field");
 int i=scope.at(key);require(type.empty()||cells[i].type==type,"Wrong field type");return i;
}
void validateRefs(int owner,S label){
 for(size_t k=0;(k=label.find("{@",k))!=S::npos;){
  auto end=label.find('}',k);require(end!=S::npos,"Unclosed state binding");
  auto f=partsOf(label.substr(k+2,end-k-2),':');
  require(f.size()==1||(f.size()==2&&(f[1]=="sum"||f[1]=="count")),"Unknown aggregate");
  fieldIndex(owner,f[0],f.size()==2?"int[]":"");k=end+1;
 }
}
void actionProgram(int owner,S name,int& first,int& length){
 auto& table=handlers[origins.at(owner)];require(table.count(name),"Unknown event");
 auto seq=partsOf(table.at(name),'|');require(seq.size()<=16&&commandCount+int(seq.size())<=4096,"Event command limit");
 first=commandCount;length=int(seq.size());
 for(auto& op:seq){
  auto t=partsOf(op,':');require(t.size()==2||t.size()==3,"Expected verb:field[:value]");
  int i=fieldIndex(owner,t[1]);auto& d=cells[i];S verb=t[0],v;
  require(!d.immutable,"Cannot mutate an input");
  bool unary=verb=="flip"||verb=="reverse"||verb=="pop";
  require(t.size()==(unary?2:3),"Wrong action arity");
  if(!unary)v=t[2];
  S type=verb=="flip"?"bool":verb=="add"?"int":verb=="set"?d.type:"int[]";
  require(type==d.type&&(unary||verb=="push"||verb=="add"||verb=="set"),"Invalid typed action");
  int source=-1;
  if(!unary){
   S expected=verb=="push"?"int":type;
   if(!v.empty()&&v[0]=='@')source=fieldIndex(owner,v.substr(1),expected);
   else validateValue(expected,v);
  }
  commands+="{"+to_string(i)+","+to_string(source)+","+escaped(verb)+","+escaped(v)+"},\n";commandCount++;
 }
}
