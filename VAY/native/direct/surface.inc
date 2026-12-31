// Compilation-local tree. References must point to earlier definitions.
bool surface=false;
struct View{S kind,id,label,arg;vector<int> children;size_t offset;};
vector<View> tree;
vector<int> path;
map<S,int> styles,templates,dialogs;
vector<S> themes;
vector<map<S,int>> colors;
vector<S> tokens;
S styleRows,nodeRows;
int nodesWritten=0;
static vector<S> split(S s){
 vector<S> result;
 size_t p=0;
 for(;;){size_t q=s.find(';',p);result.push_back(s.substr(p,q-p));if(q==S::npos)return result;p=q+1;}
}
static bool identifier(S s){
 return !s.empty()&&s.size()<=40&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==S::npos;
}
static int bounded(S v,int lo,int hi){
 require(!v.empty()&&v.size()<=5&&v.find_first_not_of("0123456789")==S::npos,"Expected unsigned integer");
 int n=stoi(v);require(n>=lo&&n<=hi,"Surface dimension out of bounds");return n;
}
#include "bindings.inc"
int token(S name){
 if(name=="-")return -1;
 auto p=find(tokens.begin(),tokens.end(),name);
 require(p!=tokens.end(),"Unknown color token");
 return int(p-tokens.begin());
}
void endView(){require(path.size()>1,"Unmatched Ge");path.pop_back();}
#include "defaults.inc"
#include "variants.inc"
void view(S kind,S id,S label,S arg){
 static const S kinds=
 #define VIEW(x) "|" #x
 #include "surface.def"
 #undef VIEW
 "|";
 require(identifier(kind)&&kinds.find("|"+kind+"|")!=S::npos,"Unknown surface kind");
 if(kind=="field"||kind=="input"||kind=="event"){declareBinding(path.back(),kind,id,label,arg);return;}
 require(identifier(id),"Invalid surface identifier");
 if(kind=="surface"){
  require(count==2&&!surface&&!label.empty(),"Surface must follow Cn");
  surface=true;tree.push_back({kind,id,label,arg,{},instruction});path.push_back(0);
  if(arg=="auto"||arg=="auto-compact"||arg=="auto-spacious"){
   tree[0].arg="page";installDefaults(arg);
  }
  return;
 }
 require(path.size()<24,"Surface nesting limit");
 int parent=path.back();
 if(kind=="theme"){
  require(!parent&&find(themes.begin(),themes.end(),id)==themes.end()&&themes.size()<16,"Duplicate or nested theme");
  map<S,int> palette;
  if(label!="-"){
   auto it=find(themes.begin(),themes.end(),label);require(it!=themes.end(),"Unknown parent theme");
   palette=colors[it-themes.begin()];
  }
  for(auto pair:split(arg)){
   auto mid=pair.find('=');S key=pair.substr(0,mid),hex=pair.substr(mid+1);
   require(mid!=S::npos&&identifier(key)&&key!="-"&&hex.size()==7&&hex[0]=='#'&&hex.find_first_not_of("0123456789abcdefABCDEF",1)==S::npos,"Expected token=#RRGGBB");
   if(colors.empty())tokens.push_back(key);else token(key);
   palette[key]=stoi(hex.substr(1),nullptr,16);
  }
  require(palette.size()==tokens.size()&&tokens.size()<=32,"Duplicate or missing color token");
  themes.push_back(id);colors.push_back(palette);return;
 }
 if(kind=="variant"){require(!parent,"Variants belong at root");variant(id,label,arg);return;}
 if(kind=="style"){
  require(!parent&&!styles.count(id),"Duplicate or nested style");
  auto f=split(arg);require((f.size()==5||f.size()==10)&&f[0]!="-","Expected foreground;size;radius;padding;gap");
  styles.emplace(id,int(styles.size()));
  S extra="";
  if(f.size()==10){
   int end=token(f[5]),border=token(f[6]);
   require(end<0||label!="-","Gradient needs a background");
   extra=","+to_string(end+1)+","+to_string(border+1)+","+to_string(bounded(f[7],0,12))+","+to_string(bounded(f[8],0,255))+","+to_string(bounded(f[9],0,3000))+",1";
  }
  styleRows+="{"+to_string(token(label))+","+to_string(token(f[0]))+","+to_string(bounded(f[1],9,72))+","+to_string(bounded(f[2],0,60))+","+to_string(bounded(f[3],0,60))+","+to_string(bounded(f[4],0,60))+extra+"},\n";return;
 }
 if(defaults&&arg=="auto"&&kind!="use")arg=defaultStyle(kind);
 int i=int(tree.size());
 if(kind=="define"){
  require(!parent&&!templates.count(id)&&styles.count(arg),"Invalid component definition");
  bounded(label,0,9999);templates[id]=i;
 }else{
  for(int child:tree[parent].children)require(tree[child].id!=id,"Duplicate sibling identifier");
  if(kind=="use"){
   auto f=split(arg);require(f.size()>=2&&templates.count(f[0])&&(f[1]=="-"||styles.count(f[1])),"Expected component;variant");
   require(find(path.begin(),path.end(),templates[f[0]])==path.end(),"Recursive component");
  }else{
   require(styles.count(arg),"Unknown style");
   if(kind=="overlay"){require(!parent,"Overlay must be top level");dialogs[id]=i;}
   if(kind=="grid")bounded(label,64,2048);
   if(kind=="vector")checkVector(label);
   if(kind=="meter")bounded(label,1,9999);
   if(kind=="button"){
    auto f=split(label);
    require(f.size()==2&&!f[0].empty()&&(f[1]=="inc"||f[1]=="dec"||f[1]=="toggle"||f[1]=="theme"||f[1]=="close"||f[1]=="disabled"||f[1]=="busy"||f[1].rfind("open:",0)==0||f[1].rfind("emit:",0)==0),"Invalid button action");
   }
  }
  tree[parent].children.push_back(i);
 }
 tree.push_back({kind,id,label,arg,{},instruction});
 if(kind=="define"||kind=="row"||kind=="when"||kind=="grid"||kind=="stack"||kind=="show"||kind=="overlay")path.push_back(i);
}
void lowerView(int i,int parent,int owner,S prop,int depth){
 auto& v=tree[i];pos=v.offset;
 int index=nodesWritten++;
 require(index<1024&&depth<=32,"Expanded view too large");
 S kind=v.kind,label=v.label,style=v.arg,action;
 int initial=0,source=i;
 if(kind=="surface"){owner=index;allocate(owner,0,{});}
 if(kind=="use"){
  auto f=split(style);source=templates.at(f[0]);prop=label;owner=index;kind="stack";allocate(owner,source,f);
  style=f[1]=="-"?tree[source].arg:f[1];initial=stoi(tree[source].label);
 }
 require(styles.count(style),"Unknown view style");
 if(kind=="button"){
  auto f=split(label);label=f[0];action=f[1];
  if(action.rfind("open:",0)==0)require(dialogs.count(action.substr(5)),"Unknown overlay");
  if(action=="theme")require(themes.size()>1,"Provide two themes");
 }
 if(kind=="label"||kind=="button"){
  for(size_t k=0;(k=label.find("{prop}",k))!=S::npos;k+=prop.size())label.replace(k,6,prop);
  require(label.size()<=512,"Expanded label too long");
 }
 int bound=-1,first=0,length=0;
 if(kind=="edit"){
  auto spec=split(label);require(spec.size()==2,"Expected field;placeholder");
  bound=fieldIndex(owner,spec[0],"text");require(!cells[bound].immutable,"Cannot edit an input");label=spec[1];
 }
 if(kind=="when")bound=fieldIndex(owner,label,"bool");
 if(kind=="each")bound=fieldIndex(owner,label,"int[]");
 if(kind=="row"){
  auto sizes=partsOf(label,',');require(sizes.size()==v.children.size()&&sizes.size()<=16,"Row needs one weight per child");
  for(auto weight:sizes)bounded(weight,1,100);
 }
 if(kind=="label"||kind=="button")validateRefs(owner,label);
 if(action.rfind("emit:",0)==0)actionProgram(owner,action.substr(5),first,length);
 nodeRows+="{"+to_string(parent)+","+to_string(owner)+","+to_string(styles.at(style))+","+to_string(initial)+","+escaped(kind)+","+escaped(v.id)+","+escaped(label)+","+escaped(action)+","+to_string(bound)+","+to_string(first)+","+to_string(length)+"},\n";
 for(int child:tree[source].children)lowerView(child,index,owner,prop,depth+1);
}
void finishSurface(){
 require(path.size()==1&&!tree[0].children.empty()&&!themes.empty(),"Incomplete surface");
 for(S key:{"accent","ink","paper"})token(key);
 lowerView(0,-1,0,"",0);pos=src.size();
}
S surfaceCode(){
 S data="static Style styles[]={"+styleRows+"};\nstatic Node nodes[]={"+nodeRows+"};\nstatic int palettes[][32]={";
 for(auto& t:colors){data+="{";for(auto& key:tokens)data+=to_string(t.at(key))+",";data+="},";}
 data+="};\nstatic const int accent="+to_string(token("accent"))+",ink="+to_string(token("ink"))+",paper="+to_string(token("paper"))+";\n";
 data+="static int arrayStorage["+to_string(max(1,arrayCount))+"][64];\nstatic char textStorage["+to_string(max(1,textCount))+"][256];\n";
 data+="static Cell cells[]={"+cellRows+"{-1}};\nstatic Command commands[]={"+commands+"{-1}};\n";
 data+="static const bool automatic="+S(defaults?"true":"false")+";\nstatic const int density="+to_string(density)+";\n";
 for(S role:{"card","dialog","title","heading","primary","progress","field","columns","page"})
  data+="static const int role_"+role+"="+to_string(defaults?styles.at(role):-1)+";\n";
 data+="static void applyVariants(bool small){"+variants+"}\n";
 S out=surfaceRuntime;out.replace(out.find("/*tree*/"),8,data);return out;
}
