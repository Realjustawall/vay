enum class Kind { TEXT,TITLE,INPUT,OUTPUT,ADD,SET,CALC };
struct RowIR { Kind kind; S label; int slot,a,b,op; size_t source; };
vector<RowIR> program;
vector<int> initial,privateSlots;
size_t instruction=0;
void row(Kind kind,S label,int slot=0,int a=0,int b=0,int op=0){
 program.push_back({kind,label,slot,a,b,op,instruction});
}
void finalize(){
 if(visual||workers)return;
 if(program.empty())row(Kind::TEXT,"");
 for(auto& r:program){
  if(r.slot>=256)r.slot=regs+(r.slot-256);
  if(r.kind>=Kind::INPUT){
   pos=r.source;
   require(r.slot>=0&&size_t(r.slot)<initial.size()+privateSlots.size(),"Invalid storage slot");
  }
 }
 initial.insert(initial.end(),privateSlots.begin(),privateSlots.end());
 if(initial.empty())initial.push_back(0);
 pos=src.size();
}
S reference(){
 S rows,values;
 for(int v:initial)values+=to_string(v)+",";
 for(auto& r:program)
  rows+="{"+to_string(int(r.kind))+","+escaped(r.label)+","+to_string(r.slot)+","+to_string(r.a)+","+to_string(r.b)+","+to_string(r.op)+"},\n";
 S out=machine;
 out.replace(out.find("/*values*/"),10,values);
 out.replace(out.find("/*rows*/"),8,rows);
 return out+"\n"+ui;
}
bool staticText()const{
 return all_of(program.begin(),program.end(),[](const RowIR& r){return r.kind<=Kind::TITLE;});
}
// Form rows are independent event handlers. A value is constant only
// when no input or event anywhere in this program can change it.
void optimizeForm(){
 vector<bool> modified(initial.size(),false);
 for(const auto& r:program)
  if(r.kind==Kind::INPUT||r.kind>=Kind::ADD)modified[r.slot]=true;
 for(auto& r:program)if(r.kind==Kind::CALC&&!modified[r.a]&&!modified[r.b]){
  long long a=initial[r.a],b=initial[r.b],v=0;
  switch(r.op){
   case 0:v=a+b;break;
   case 1:v=a-b;break;
   case 2:v=a*b;break;
   case 3:if(!b||a%b)continue;v=a/b;break;
  }
  // 32-bit operands fit a signed 64-bit product. Fold only exact
  // results representable by the existing SET immediate.
  if(v < -2147483647LL || v>INT_MAX)continue;
  r.kind=Kind::SET;r.a=int(v);r.b=r.op=0;
 }
 vector<int> slots(initial.size(),-1),live;
 auto mapSlot=[&](int& id){
  if(slots[id]<0){slots[id]=int(live.size());live.push_back(initial[id]);}
  id=slots[id];
 };
 for(auto& r:program){
  if(r.kind>=Kind::INPUT)mapSlot(r.slot);
  if(r.kind==Kind::CALC){mapSlot(r.a);mapSlot(r.b);}
 }
 if(live.empty())live.push_back(0);
 initial.swap(live);
}
S assembly(){
 optimizeForm();
 S out=".data\n.balign 8\n.globl values\nvalues:\n";
 for(int v:initial)out+=".double "+to_string(v)+".0\n";
 out+=".bss\n.balign 8\n.globl controls\ncontrols:\n.space "+to_string(program.size()*8);
 out+="\n.section .rdata,\"dr\"\n.balign 8\n.globl vay_count\nvay_count:\n.quad "+to_string(program.size())+"\n.globl rows\nrows:\n";
 S strings;
 map<S,int> pool;
 bool used[4]={};
 for(auto& r:program){
  auto id=pool.emplace(r.label,int(pool.size()));
  S name=".Lstr"+to_string(id.first->second);
  if(id.second){
   strings+=name+":\n.byte ";
   for(unsigned char c:r.label)strings+=to_string(c)+",";
   strings+="0\n";
  }
  if(r.kind==Kind::CALC)used[r.op]=true;
  out+=".long "+to_string(int(r.kind))+",0\n.quad "+name+"\n.long "+to_string(r.slot)+","+to_string(r.a)+","+to_string(r.b)+","+to_string(r.op)+"\n";
 }
 if(staticText())return out+strings;
 out+=strings+".text\n.globl vay_calc\nvay_calc:\n";
 // Windows x64 ABI: xmm0/1 operands, r8d operation. Runtime validates inputs.
 const char* ops[]={"addsd","subsd","mulsd","divsd"};
 // Only compiler-validated operations can reach this private entry point.
 if(count_if(used,used+4,[](bool flag){return flag;})==1){
  int op=int(find(used,used+4,true)-used);
  return out+ops[op]+" %xmm1,%xmm0\nret\n";
 }
 for(int i=0;i<4;i++)if(used[i]){
  S id=to_string(i);
  out+="cmpl $"+id+",%r8d\njne .Lskip"+id+"\n"+ops[i]+" %xmm1,%xmm0\nret\n.Lskip"+id+":\n";
 }
 return out+"ud2\n";
}
