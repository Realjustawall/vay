struct VayBoard {
 std::vector<std::string> lanes;
 std::vector<std::vector<std::string>> cards;
 std::string s;size_t pos=0;
 void check(bool ok){if(!ok)throw std::runtime_error("Invalid board definition");}
 bool take(char c){
  while(pos<s.size()&&isspace((unsigned char)s[pos]))++pos;
  if(pos<s.size()&&s[pos]==c){pos++;return true;}return false;
 }
 std::string text(int limit,bool empty=false){
  check(take('"'));std::string t;
  while(pos<s.size()&&s[pos]!='"'){
   char c=s[pos++];check((unsigned char)c>=32);
   if(c=='\\'){check(pos<s.size());c=s[pos++];check(c=='\\'||c=='"'||c=='/');}
   t+=c;
  }
  check(take('"')&&(empty||t.find_first_not_of(" ")!=std::string::npos));
  check(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,t.c_str(),-1,NULL,0)<=limit+1);
  return t;
 }
 int digit(int n){
  for(int i=0;i<n;i++)if(take('0'+i))return i;
  check(false);return 0;
 }
 VayBoard(std::string cols,std::string seed):s(cols){
  check(take('['));
  do{
   auto name=text(30);check(name.front()!=' '&&name.back()!=' ');
   for(auto &l:lanes)check(l!=name);
   lanes.push_back(name);
  }while(take(','));
  check(take(']')&&pos==s.size()&&lanes.size()>=2&&lanes.size()<=6);
  s=seed;pos=0;check(take('['));
  if(!take(']')){
   do{
    check(take('['));int lane=digit(lanes.size());check(take(','));
    auto title=text(100);check(take(','));int priority=digit(3);
    auto note=take(',')?text(240,true):"";
    check(take(']'));cards.push_back({lanes[lane],title,std::to_string(priority),note});
   }while(take(','));
   check(take(']'));
  }
  check(pos==s.size()&&cards.size()<=200);
 }
};
