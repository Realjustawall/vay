// Parse field definitions in both the compiler and the Windows runtime.
struct VayField{std::string name;char type,marker;};
static std::vector<VayField> fieldsFor(const std::string& schema){
 std::vector<VayField> fields;
 for(size_t at=0;;){
  size_t end=schema.find(',',at);
  std::string token=schema.substr(at,end-at);
  auto sep=token.find(':');
  if(sep<1||sep>20||token.size()<sep+2||token.size()>sep+3||fields.size()>=8)return {};
  auto name=token.substr(0,sep);
  if(name[0]<'a'||name[0]>'z'||name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")!=std::string::npos)return {};
  for(auto &f:fields)if(f.name==name)return {};
  char type=token[sep+1],suffix=token.size()==sep+3?token.back():0;
  if(std::string("tqimbd").find(type)==std::string::npos||(suffix&&suffix!='?'&&suffix!='!'))return {};
  fields.push_back({name,type,suffix});
  if(end==std::string::npos)return fields;
  at=end+1;
 }
}
