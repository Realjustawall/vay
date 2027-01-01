 S nodes,rules,frames;
 vector<int> stack{0};
 map<S,int> states;
 S stateInit,bindings;
 static void stateName(const S& s){
  require(!s.empty()&&s.size()<=32&&s[0]>='a'&&s[0]<='z'&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==S::npos,"Invalid state identifier");
 }
 int total=0;
 bool visual=false,widgets=false,folders=false;
 void node(S kind,S cls,S title="",S data="",bool group=false){
  require(stack.size()<=24&&total<256,"Scene limit exceeded");
  nodes+="{"+to_string(stack.back())+","+escaped(kind)+","+escaped(cls)+","+escaped(title)+","+escaped(data)+"},\n";
  ++total;if(group)stack.push_back(total);
 }
 S next(){expect(',');return str();}
 void visualOp(S op){
  require(!analytics||op=="Ui","Dashboard expects Ui components");
  if(op=="Kit"){
   int id=number();S title=next();
   require(id>=0&&id<7680&&!title.empty(),"Kit expects 0..7679 and a title");
   static const char* colors[][5]={
    #include "palette.inc"
   };
   struct Tile{const char *type,*title,*value;};
   static const Tile tiles[]={
    {"metric","Sessions","18,492"},{"stats","Growth","+27.4%"},{"bars","Weekly traffic","15,22,39,54,45,80,71"},
    {"switch","Notifications","Notify me"},{"counter","Guests","2"},{"slider","Level","65"},
    {"swatch","Accent","#77d8cb"},{"steps","Release","Plan|Test|Ship"},{"checklist","Review","Confirm the release"},
    {"notes","Project","Untitled"},{"profile","Team lead","Creative director"},{"progress","Budget","64"},
    {"initials","Members","AM|KT|SM"},{"timeline","Milestone","Final review"},{"receipt","Order","Basic|Extras|Tax"},
    {"badge","Status","Ready"},{"quote","Focus","One step at a time"},{"event","Agenda","Team sync"}
   };
   static const int sets[8][6]={{0,1,2,11,15,13},{10,12,17,4,9,3},{7,8,9,13,11,12},{6,5,3,16,9,8},{14,4,11,15,10,3},{17,13,8,7,12,9},{5,6,2,3,0,1},{16,9,10,15,17,4}};
   auto palette=colors[id%40];int layout=id/40%4,density=id/160%3,mode=id/480%2,kind=id/960;
   auto style=[&](S selector,S cond,S props){rules+="{"+escaped(selector)+","+escaped(cond)+","+escaped(props)+"},\n";};
   style("@","",S("background:")+palette[mode?4:3]+";accent-color:"+palette[mode?2:1]+";color:"+(mode?"#f1f3fa":"#242731")+";padding:"+to_string(16+8*density)+"px");
   style("kitGrid","","grid-template-columns:repeat("+to_string(1+layout)+",1fr);gap:"+to_string(8+6*density)+"px");
   if(layout>1)style("kitGrid","<=900","grid-template-columns:repeat(2,1fr)");
   style("kitGrid","<=600","grid-template-columns:1fr");
   node("h1","kitTitle",title);node("div","kitGrid","","",true);
   for(int ix:sets[kind]){
    auto &t=tiles[ix];S type=t.type;
    node(type=="bars"||type=="progress"?type:":"+type,"kit"+to_string(ix),t.title,t.value);
   }
   stack.pop_back();widgets=true;
  }else if(op=="Th"){
   static const char* palette[][5]={
    #include "palette.inc"
   };
   int p=number();expect(',');int layout=number();expect(',');int density=number();expect(',');int appearance=number();
   require(p>=0&&p<int(sizeof palette/sizeof *palette)&&appearance>=0&&appearance<=2&&layout>=0&&layout<4&&density>=0&&density<=2,"Invalid theme");
   bool dark=appearance==2;
   S style=S("background:")+palette[p][dark?4:3]+";accent-color:"+palette[p][dark?2:1]+";color:"+(dark?"#f1f3fa":"#242731")+";padding:"+to_string(24+layout*3)+"px;gap:"+to_string(10+density*4)+"px";
   rules+="{\"@\",\"\","+escaped(style)+"},\n";
  }else if(op=="Fb"){
   S title=str();require(!title.empty(),"Expected file explorer label");
   folders=true;node("folder","folder",title,"Browse, search and preview files");
  }else if(op=="Hd"||op=="Hi"){
   if(op=="Hi"){number();expect(',');}
   S title=str(),detail=next();node("heading","heading",title,detail);
  }else if(op=="Sb"){
   int level=number();expect(',');S title=str(),detail=next();node("notice",to_string(level),title,detail);
  }else if(op=="Gr"){number();node("group","group","","",true);}
  else if(op=="Ic"){number();node("symbol","symbol",next());}
  else if(op=="Dc"){number();node("disclosure","disclosure",next(),"",true);}
  else if(op=="Ge"){require(stack.size()>1,"Unmatched Ge");stack.pop_back();}
  else if(op=="Iu"){
   S key=str(),value=next(),storage=next();stateName(key);stateName(value);
   require(storage=="memory","Native scene requires memory state");
   require(!states.count(key)&&states.size()<16,"Duplicate or excess state");
   int id=states.size();states[key]=id;stateInit+=escaped(value)+",";
  }else if(op=="Ib"||op=="Ig"){
   S first=str(),second=next(),key=next(),value=next();stateName(value);
   require(states.count(key),"Unknown UI state");
   if(op=="Ib")node("button",first,second);
   else node(first,second,"","",true);
   bindings+="["+to_string(total)+"]={"+to_string(states[key])+","+(op=="Ib"?"1":"2")+","+escaped(value)+"},";
  }else if(op=="Bx"||op=="El"){
   S tag=str(),cls=next();
   node(tag,cls,op=="El"?next():"","",op=="Bx");
  }else if(op=="Ui"||op=="Fd"){
   S type=str(),cls=next(),title=next(),data=next();
   if(op=="Ui"&&(surface||type=="surface")){view(type,cls,title,data);return;}
   if(op=="Ui"&&(analytics||type=="dashboard")){component(type,cls,title,data);return;}
   bool extra=type!="hero"&&type!="bars"&&type!="progress"&&type!="checkbox";
   S allowed=op=="Fd"?"|checkbox|text|date|search|email|range|color|":"|hero|metric|progress|badge|quote|profile|price|event|notice|checklist|switch|search|email|date|slider|swatch|notes|counter|stats|timeline|link|code|banner|bars|steps|receipt|initials|tile|";
   require(!type.empty()&&type.find('|')==S::npos&&allowed.find("|"+type+"|")!=S::npos,"Unsupported widget");
   if(type=="text")type="notes";
   if(type=="color")type="swatch";
   if(type=="range")type="slider";
   if(type=="counter"){
    S digits=data.substr(!data.empty()&&data[0]=='-');
    require(!digits.empty()&&digits.size()<=5&&digits.find_first_not_of("0123456789")==S::npos,"Invalid counter");
   }
   if(type=="swatch")require(data.size()==7&&data[0]=='#'&&data.find_first_not_of("0123456789abcdefABCDEF",1)==S::npos,"Invalid color");
   if(type=="link")require(data.rfind("https://",0)==0&&data.size()>8,"Expected HTTPS link");
   if(type=="steps"||type=="receipt"||type=="initials")require(!data.empty()&&data.front()!='|'&&data.back()!='|'&&data.find("||")==S::npos&&std::count(data.begin(),data.end(),'|')<8,"Invalid widget list");
   if(type=="checkbox")require(data=="true"||data=="false","Invalid checkbox");
   if(type=="bars"||type=="progress"||type=="slider"){
    require(!data.empty()&&data.size()<256&&data.back()!=',',"Invalid series");
    for(size_t p=0;p<data.size();){
     size_t e=data.find(',',p);S val=data.substr(p,e-p);
     require(val.size()&&val.size()<=3&&val.find_first_not_of("0123456789")==S::npos&&stoi(val)<=100,"Expected 0..100");
     if(e==S::npos)break;
     require(type=="bars","Expected one percentage");p=e+1;
    }
   }
   if(extra)widgets=true;
   node(extra?":"+type:type,cls,title,data);
  }else if(op=="Cs"){
   S selector=str(),cond="",style=next();
   if(eat(',')){cond=style;style=str();}
   rules+="{"+escaped(selector)+","+escaped(cond)+","+escaped(style)+"},\n";
  }else if(op=="Kf"){
   S key=str();expect(',');int percent=number();S def=next();
   require(percent>=0&&percent<=100&&!key.empty(),"Invalid keyframe");
   int x=0,y=0,end=0;
   require(sscanf(def.c_str(),"background-position:%d%% %d%%%n",&x,&y,&end)==2&&end==(int)def.size()&&x>=0&&x<=100&&y>=0&&y<=100,"Native keyframes support background-position percentages");
   frames+="{"+escaped(key)+","+to_string(percent)+","+to_string(x)+","+to_string(y)+"},\n";
  }else if(op=="T"||op=="Tx")node(op=="T"?"h1":"p","",str());
  else throw runtime_error("Unsupported scene instruction: "+op);
 }
