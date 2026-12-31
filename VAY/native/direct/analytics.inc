// Native Ui specialization. No new public opcodes.
bool analytics=false;
S parts;
vector<S> ids,groups;
int cards=0,records=0;
bool trend=false,donut=false,ledger=false;
void component(S type,S id,S title,S data){
 static const S registry=
 #define VIEW(name) "|" #name
 #include "analytics.def"
 #undef VIEW
 "|";
 require(!type.empty()&&type.find('|')==S::npos&&registry.find("|"+type+"|")!=S::npos,"Unknown analytics component");
 require(!id.empty()&&find(ids.begin(),ids.end(),id)==ids.end(),"Expected unique component id");
 require(!title.empty()&&title.size()<=96,"Expected title of 1..96 bytes");
 ids.push_back(id);
 if(type=="dashboard"){
  require(!analytics&&count==2&&total==0&&data.size()==7&&data[0]=='#'&&data.find_first_not_of("0123456789abcdefABCDEF",1)==S::npos,"Start with Cn, dashboard and #RRGGBB accent");
  analytics=true;
 }else if(type=="kpi"){
  require(++cards<=4&&(data=="sum"||data=="count"||data=="average"||data=="max"),"Expected up to four aggregate cards");
 }else if(type=="sample"){
  auto a=data.find('|'),b=data.rfind('|');
  require(a!=S::npos&&a<b&&b>a+1,"Expected days|category|USD");
  auto day=data.substr(0,a),group=data.substr(a+1,b-a-1),value=data.substr(b+1);
  require(day.size()&&day.size()<=2&&day.find_first_not_of("0123456789")==S::npos&&stoi(day)<30,"Day must be 0..29");
  require(value.size()&&value.size()<=6&&value.find_first_not_of("0123456789")==S::npos,"Amount must be 0..999999");
  require(group.size()<=32&&group.find('|')==S::npos,"Invalid category");
  if(find(groups.begin(),groups.end(),group)==groups.end())groups.push_back(group);
  require(groups.size()<=4,"Maximum four categories");
  records++;
 }else{
  bool& used=type=="trend"?trend:type=="donut"?donut:ledger;
  require(!used&&data=="sum","Expected unique view with sum binding");used=true;
 }
 parts+="{"+escaped(type)+","+escaped(id)+","+escaped(title)+","+escaped(data)+"},\n";
}
