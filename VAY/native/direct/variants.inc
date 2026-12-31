S variants;
void variant(const S& id,const S& parent,const S& options){
 require(!styles.count(id)&&styles.count(parent),"Expected new variant and earlier style");
 int index=int(styles.size());styles[id]=index;
 styleRows+="{},\n";
 variants+="{auto& v=styles["+to_string(index)+"];v=styles["+to_string(styles.at(parent))+"];if(!v.custom){v.custom=1;v.alpha=255;v.ms=180;}\n";
 vector<S> seen;
 for(auto pair:split(options)){
  auto p=pair.find('=');require(p!=S::npos,"Expected property=value");
  S key=pair.substr(0,p),val=pair.substr(p+1);
  require(find(seen.begin(),seen.end(),key)==seen.end(),"Duplicate property");seen.push_back(key);
  bool small=key.rfind("small.",0)==0;if(small)key.erase(0,6);
  S code;
  auto put=[&](const char* field,int n){code+=S("v.")+field+"="+to_string(n)+";";};
  if(key=="bg")put("bg",token(val));
  else if(key=="fg"){require(val!="-","Foreground required");put("fg",token(val));}
  else if(key=="end")put("end",token(val)+1);
  else if(key=="border")put("stroke",token(val)+1);
  else if(key=="width")put("width",bounded(val,0,12));
  else if(key=="size")put("px",bounded(val,9,72));
  else if(key=="pad")put("pad",bounded(val,0,80));
  else if(key=="gap")put("gap",bounded(val,0,80));
  else if(key=="height")put("minH",bounded(val,0,2048));
  else if(key=="alpha")put("alpha",bounded(val,0,255));
  else if(key=="motion")put("ms",bounded(val,0,3000));
  else if(key=="shadow")put("shadow",bounded(val,0,12));
  else if(key=="angle")put("angle",bounded(val,0,360)+1);
  else if(key=="align"){
   require(val=="left"||val=="center"||val=="right","Invalid alignment");
   put("align",val=="left"?1:val=="center"?2:3);
  }else if(key=="weight"){
   require(val=="regular"||val=="semibold"||val=="bold","Invalid weight");
   put("weight",val=="regular"?1:val=="semibold"?2:3);
  }else if(key=="radius"){
   auto r=partsOf(val,',');require(r.size()==1||r.size()==4,"Expected one or four radii");
   put("radius",bounded(r[0],0,128));put("corners",r.size()==4);
   if(r.size()==4)for(int j=0;j<4;j++)put(("r["+to_string(j)+"]").c_str(),bounded(r[j],0,128));
  }else throw runtime_error("Unknown variant property");
  variants+=(small?"if(small){"+code+"}":code)+"\n";
 }
 variants+="}\n";
}
void checkVector(S label){
 auto commands=split(label);require(commands.size()>=2&&commands.size()<=64,"Vector needs commands");
 bool active=false,drawn=false;
 for(auto item:commands){
  auto args=partsOf(item,',');S op=args[0];
  require(((op=="M"||op=="L")&&args.size()==3)||(op=="C"&&args.size()==7)||(op=="Z"&&args.size()==1),"Expected M,L,C,Z");
  require(active||op=="M","Path must start with M");
  if(op=="L"||op=="C")drawn=true;
  active=op!="Z";
  for(size_t j=1;j<args.size();j++)bounded(args[j],0,1000);
 }
 require(drawn,"Empty vector");
}
