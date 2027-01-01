#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cwctype>
#include <cstdio>
#include <cstdlib>
#include <climits>
using namespace std;
using W=wstring;
using I=long long;
struct Ins{string op;int a,b,c,z,r;const char *text,*detail,*extra;};
static Ins code[]={/*instructions*/};
constexpr int total=sizeof(code)/sizeof(*code);
static I reg[256];static bool invalid[256];
static vector<int> functions;
static vector<W> trace;
static W wide(const char *s,int len=-1){
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,len,nullptr,0);
 if(!n)return L"";
 W result(n,0);MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,len,result.data(),n);
 if(len<0)result.pop_back();return result;
}
static W num(I n){return to_wstring(n);}
static void guard(bool ok,const wchar_t *reason){if(!ok)throw reason;}
static I checked(__int128 x,I limit=9007199254740991LL){
 guard(x>=-limit&&x<=limit,L"Integer range exceeded");return (I)x;
}
static I value(int i){guard(!invalid[i],L"Invalid input");return reg[i];}
static I arithmetic(I a,I b,int op){
 if(op==3||op==4)guard(b!=0,L"Cannot divide by zero");
 switch(op){
  case 0:return checked(a+b);case 1:return checked(a-b);case 2:return checked((__int128)a*b);
  case 3:return a/b;case 4:return a%b;case 5:return a<b;case 6:return a==b;
  case 7:return a>b;case 8:return min(a,b);default:return max(a,b);
 }
}
static I vm(int fn,I arg,int &fuel,bool debug){
 vector<I> stack;
 auto pop=[&](){guard(!stack.empty(),L"Empty VM stack");I x=stack.back();stack.pop_back();return x;};
 for(int pc=functions[fn];pc<total;pc++){
  auto &p=code[pc];auto &k=p.op;
  if(k=="Re")return pop();
  guard(fuel-->0,L"Instruction budget exceeded");
  if(debug){
   W row=L"fn "+num(fn)+L"("+num(arg)+L")   #"+num(pc)+L"  "+wide(k.c_str())+L"    [";
   for(I x:stack)row+=num(x)+L" ";
   trace.push_back(row+L"]");
  }
  I x=0;
  if(k=="Pa")x=arg;
  else if(k=="Im")x=p.a;
  else if(k=="Ld")x=value(p.a);
  else if(k=="Op"){I b=pop();x=arithmetic(pop(),b,p.a);}
  else if(k=="Se"){I no=pop(),yes=pop();x=pop()?yes:no;}
  else if(k=="Br"){int f=pop()?p.a:p.b;x=vm(f,pop(),fuel,debug);}
  else {
   x=pop();
   if(k=="Wh"){for(int j=0;j<p.c&&vm(p.a,x,fuel,debug);j++)x=vm(p.b,x,fuel,debug);}
   else for(int j=0;j<(k=="Rp"?p.b:1);j++)x=vm(p.a,x,fuel,debug);
  }
  stack.push_back(x);
 }
 throw L"Missing return";
}
static I evaluate(int fn,I arg,bool debug=false){int fuel=4096;return vm(fn,checked(arg),fuel,debug);}
static const I maxMoney=9000000000000LL;
static I exact(I a,I b,int op){
 __int128 n=a,d=1;
 if(op==0)n+=b;
 if(op==1)n-=b;
 if(op==2){n*=b;d=100;}
 if(op==3){guard(b!=0,L"Cannot divide by zero");n*=100;d=b;}
 if(d<0){d=-d;n=-n;}
 return checked((n+(n<0?-d/2:d/2))/d,maxMoney);
}
static W money(I x){I m=abs(x);return W(x<0?L"-":L"")+num(m/100)+L"."+num((m/10)%10)+num(m%10);}
static I parse(const W &s,bool cents){
 guard(!s.empty()&&s.size()<=18,L"Invalid number");
 size_t j=s[0]=='-';guard(j<s.size()&&iswdigit(s[j]),L"Expected digits");
 __int128 x=0;
 while(j<s.size()&&s[j]>='0'&&s[j]<='9')x=x*10+s[j++]-'0';
 if(cents){
  if(j<s.size())guard(s[j++]=='.',L"Invalid decimal");
  for(int t=0;t<2;t++){
   x*=10;if(j<s.size()){guard(s[j]>='0'&&s[j]<='9',L"Invalid decimal");x+=s[j++]-'0';}
  }
 }
 guard(j==s.size(),L"Invalid number");
 return checked(s[0]=='-'?-x:x,cents?maxMoney:9007199254740991LL);
}
static HWND root,inputs[256],outputs[256],nav;
static HFONT font,bold;
static int page=0,scroll=0,height=0;
static bool rtl=false,building=false,dark=false,testing=false;
static HBRUSH background;
static W identity,activity;
static vector<W> pages;
static W readText(HWND h){
 W result(GetWindowTextLengthW(h)+1,0);result.resize(GetWindowTextW(h,result.data(),(int)result.size()));return result;
}
static HWND control(const wchar_t* type,const W &text,int id,int x,int y,int w,int h,DWORD flags=0,bool big=false){
 HWND child=CreateWindowExW(0,type,text.c_str(),WS_VISIBLE|WS_CHILD|flags,x,y,w,h,root,(HMENU)(INT_PTR)id,nullptr,nullptr);
 SendMessageW(child,WM_SETFONT,(WPARAM)(big?bold:font),TRUE);
 return child;
}
static W key(int r){return L"Software\\VAY\\Programs\\"+identity+L"\\slot"+num(code[r].a);}
static vector<W> stored[256];
static void save(int r,const vector<W>& rows){
 W data;
 for(auto &s:rows){data+=s;data+=wchar_t(0);}
 data+=wchar_t(0);if(rows.empty())data+=wchar_t(0);
 guard(RegSetKeyValueW(HKEY_CURRENT_USER,key(r).c_str(),L"Rows",REG_MULTI_SZ,data.data(),(DWORD)data.size()*2)==ERROR_SUCCESS,L"Cannot save changes");
 stored[r]=rows;
}
static void load(int r){
 DWORD bytes=0;
 auto rc=RegGetValueW(HKEY_CURRENT_USER,key(r).c_str(),L"Rows",RRF_RT_REG_MULTI_SZ,nullptr,nullptr,&bytes);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return;
 guard(!rc&&bytes<=4194304,L"Invalid saved data");
 vector<wchar_t> data(bytes/2+2);
 guard(!RegGetValueW(HKEY_CURRENT_USER,key(r).c_str(),L"Rows",RRF_RT_REG_MULTI_SZ,nullptr,data.data(),&bytes),L"Cannot read saved data");
 for(auto p=data.data();*p;p+=wcslen(p)+1)stored[r].push_back(p);
}
static int source[256];
static void init(bool smoke){
 for(int i=0;i<total;i++){
  auto &p=code[i];auto k=p.op;
  if(k=="A")identity=wide(p.text);
  if(k=="Ln")rtl=p.a;
  if(k=="Th")dark=p.z==2;
  if(k=="Fn")functions.push_back(i+1);
  if(k=="G")pages.push_back(wide(p.text));
  if(p.r>=0){
   source[p.r]=i;reg[p.r]=p.a;
   if(k=="E"||k=="Q"||k=="K"){
    if(!smoke)load(i);
    if(k=="K"){reg[p.r]=stored[i].empty()?p.b:parse(stored[i][0],false);guard(reg[p.r]>=0&&reg[p.r]<=32767,L"Invalid stock");}
    else if(k=="E"){
     reg[p.r]=stored[i].empty()?p.b:parse(stored[i][0],true);
     guard(reg[p.r]>=0,L"Invalid balance");
    }else{
     guard(stored[i].size()<=128,L"Invalid task list");
     for(auto &s:stored[i])guard(s.size()>=2&&s.size()<=241&&(s[0]=='0'||s[0]=='1'),L"Invalid task");
    }
   }
  }
 }
}
using Rows=vector<vector<W>>;
struct Table{
 Rows rows;vector<int> visible;int column=-1;bool reverse=false;W query;
 void filter(){
  visible.clear();
  for(size_t i=1;i<rows.size();i++){
   for(auto &field:rows[i])if(query.empty()||FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE,field.c_str(),-1,query.c_str(),-1,nullptr,nullptr,nullptr,0)>=0){
    visible.push_back(i);break;
   }
  }
  if(column>=0)stable_sort(visible.begin(),visible.end(),[&](int a,int b){
   auto &x=rows[a][column],&y=rows[b][column];
   int c=CompareStringEx(LOCALE_NAME_USER_DEFAULT,SORT_DIGITSASNUMBERS|NORM_IGNORECASE,x.c_str(),-1,y.c_str(),-1,nullptr,nullptr,0);
   return c==(reverse?CSTR_GREATER_THAN:CSTR_LESS_THAN);
  });
 }
};
static Table tables[256];
#include <stdexcept>
/*board*/
/*storage*/
static Rows csv(const W& s){
 Rows rows;vector<W> row;W field;int mode=0;
 auto endField=[&](){guard(row.size()<64,L"Too many columns");row.push_back(field);field.clear();mode=0;};
 auto endRow=[&](){
  endField();guard(rows.size()<=100000,L"Too many rows");
  guard(rows.empty()||row.size()==rows[0].size(),L"Column count differs");
  rows.push_back(move(row));row.clear();
 };
 for(size_t i=(!s.empty()&&s[0]==0xfeff);i<s.size();i++){
  wchar_t c=s[i];guard(c!=0,L"Embedded NUL");
  if(mode==1){
   if(c=='"'){
    if(i+1<s.size()&&s[i+1]=='"'){field+=c;i++;}
    else mode=2;
   }else field+=c;
  }else if(c==',')endField();
  else if(c=='\n'||c=='\r'){if(c=='\r'&&i+1<s.size()&&s[i+1]=='\n')i++;endRow();}
  else {
   guard(mode!=2,L"Unexpected text after quoted field");
   if(c=='"'){guard(field.empty(),L"Unexpected quote");mode=1;}
   else field+=c;
  }
  guard(field.size()<=32768,L"Field exceeds 32768 characters");
 }
 guard(mode!=1,L"Unclosed quoted field");
 if(mode||!field.empty()||!row.empty())endRow();
 guard(!rows.empty(),L"Empty file");
 for(size_t i=0;i<rows[0].size();i++){
  auto &name=rows[0][i];guard(name.find_first_not_of(L" \t\r\n")!=W::npos,L"Empty column name");
  for(size_t j=0;j<i;j++)guard(rows[0][j]!=name,L"Duplicate column");
 }
 return rows;
}
static void openTable(int i,W path=L""){
 wchar_t name[32768]={};OPENFILENAMEW f={sizeof(f)};
 f.hwndOwner=root;f.lpstrFile=name;f.nMaxFile=32768;
 f.lpstrFilter=L"CSV files\0*.csv\0All files\0*.*\0";
 f.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
 if(path.empty()){if(!GetOpenFileNameW(&f))return;}else wcscpy(name,path.c_str());
 FILE *file=_wfopen(name,L"rb");guard(file,L"Cannot open file");
 fseek(file,0,SEEK_END);long size=ftell(file);rewind(file);
 if(size<=0||size>64*1024*1024){fclose(file);throw L"Expected a CSV file up to 64 MiB";}
 string bytes(size,0);auto n=fread(bytes.data(),1,size,file);fclose(file);
 guard(n==bytes.size(),L"Cannot read file");
 Table tmp;tmp.rows=csv(wide(bytes.data(),size));tmp.filter();tables[i]=move(tmp);
}
static void populate(int i){
 auto &t=tables[i];HWND grid=outputs[i];
 t.filter();ListView_SetItemState(grid,-1,0,LVIS_SELECTED|LVIS_FOCUSED);ListView_SetItemCount(grid,t.visible.size());InvalidateRect(grid,nullptr,TRUE);
 SetWindowTextW(GetDlgItem(root,8000+i),(num(t.visible.size())+L" rows").c_str());
}
static void refresh(){
 for(int i=0;i<total;i++)if(outputs[i]){
  auto &p=code[i];auto &k=p.op;W s=wide(p.text),data;
  try{
   if(k=="Al"){
    int count=0;
    for(int t=0;t<total;t++)if(code[t].op=="Ed"&&code[t].a==p.a){
     auto &rows=tables[t].rows;
     for(size_t j=1;j<rows.size();j++)if(!rows[j][p.b].empty()&&parse(rows[j][p.b],false)<=p.c)count++;
     break;
    }
    data=num(count);
   }else if(k=="Mt"||k=="Pr"||k=="W")data=num(value(p.a));
   else if(k=="Dv")data=num(evaluate(p.a,value(p.b)));
   else if(k=="F")data=money(value(p.a));
   else if(k=="U"){
    auto &rows=stored[source[p.a]];for(size_t j=1;j<rows.size();j++)data+=rows[j]+L"\r\n";
   }else if(k=="Ch"){
    I results[8],low=0,high=0,start=value(p.b);
    for(int j=0;j<8;j++){results[j]=evaluate(p.a,start+j);low=min(low,results[j]);high=max(high,results[j]);}
    for(int j=0;j<8;j++)data+=L"\r\n"+num(start+j)+L"    "+W(1+(int)(30.0*(results[j]-low)/max(1LL,high-low)),L'\u2588')+L"   "+num(results[j]);
   }else if(k=="J"){s=L"Calculation";data=activity;}
   else continue;
  }catch(const wchar_t* e){data=e;}
  SetWindowTextW(outputs[i],(s+L"   "+data).c_str());
 }
}
static int debugAt[256];
static int selectedTab[256],tabOwner[256];
static bool expanded[256];
static W drafts[256][8],pending[256];
static HWND lanes[256][6];
static vector<int> laneRows[256][6];
static int laneSelected[256];
static void remember(){
 for(int i=0;i<total;i++){
  if(inputs[i])pending[i]=readText(inputs[i]);
  for(int j=0;j<8;j++)if(fields[i][j])drafts[i][j]=readText(fields[i][j]);
 }
}
static bool group(const string &k){
 return k=="Gr"||k=="Ag"||k=="Sp"||k=="Md"||k=="Ts"||k=="Pn"||k=="Dc";
}
static int closeAt(int i){
 int depth=1;
 for(int j=i+1;j<total;j++){
  if(group(code[j].op))depth++;
  if(code[j].op=="Ge"&&!--depth)return j;
 }
 return total;
}
static void boardView(int i,int width,int y){
 auto &t=tables[i];VayBoard board(code[i].detail,code[i].extra);
 int cols=board.lanes.size(),w=width/cols;
 for(int j=0;j<cols;j++){
  W name=wide(board.lanes[j].c_str());int left=20+j*w;
  control(L"STATIC",name,0,left,y,w-4,26,SS_NOPREFIX);
  auto list=lanes[i][j]=control(L"LISTBOX",L"",14000+j*1000+i,left,y+28,w-6,160,WS_VSCROLL|WS_TABSTOP|WS_BORDER|LBS_NOTIFY);
  laneRows[i][j].clear();
  for(auto row:t.visible)if(t.rows[row][0]==name){
   W title=L"["+t.rows[row][2]+L"] "+t.rows[row][1];
   SendMessageW(list,LB_ADDSTRING,0,(LPARAM)title.c_str());laneRows[i][j].push_back(row);
  }
  control(L"BUTTON",L"Move here",20000+j*1000+i,left,y+190,w-6,32,WS_TABSTOP);
 }
}

/*media*/
static void redraw();
static void act(int i,int action){
 auto &p=code[i];auto k=p.op;
 if(k=="Ms"||k=="Av"||k=="Pi"||k=="Fb"){media(i,action);return;}
 if(k=="Mx"){matrix(i,action==2);return;}
 if(k=="Bt"){
  wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
  W dest=W(path).substr(0,W(path).find_last_of(L"\\")+1)+wide(p.detail+2);
  guard(GetFileAttributesW(dest.c_str())!=INVALID_FILE_ATTRIBUTES,L"CSV file not found beside the executable");
  for(int j=i+1;j<total;j++)if(code[j].op=="Tb"){openTable(j,dest);redraw();return;}
  throw L"No CSV viewer";
 }
 if(k=="Ev"){reg[p.c]=evaluate(p.a,value(p.b));invalid[p.c]=false;
  if(inputs[p.c])SetWindowTextW(inputs[p.c],num(reg[p.c]).c_str());
 }else if(k=="H"){
  I a=value(p.a),b=value(p.b);reg[p.c]=exact(a,b,p.z);
  activity=money(a)+L" "+W(1,L"+-*/"[p.z])+L" "+money(b)+L" = "+money(reg[p.c]);
 }else if(k=="R"){
  I amount=value(p.b);guard(amount>0,L"Enter a positive amount");
  I balance=exact(value(p.a),amount,p.c);guard(balance>=0,L"Insufficient funds");
  auto rows=stored[source[p.a]];if(rows.empty())rows.emplace_back();
  rows[0]=money(balance);W entry=wide(p.text)+L" "+money(amount)+L" = "+rows[0];
  rows.insert(rows.begin()+1,entry);if(rows.size()>129)rows.resize(129);
  save(source[p.a],rows);activity=entry;reg[p.a]=balance;
 }else if(k=="L"){
  int r=source[p.a];auto rows=stored[r];auto selected=SendMessageW(outputs[i],LB_GETCURSEL,0,0);
  if(action!=1)guard(selected>=0&&selected<(int)rows.size(),L"Select a task");
  if(action<=2){
   W title=readText(inputs[p.b]);auto a=title.find_first_not_of(L" \t\r\n");
   guard(a!=W::npos,L"Enter a task");title=title.substr(a,title.find_last_not_of(L" \t\r\n")-a+1);
   guard(title.size()<=240,L"Title too long");
   if(action==1){guard(rows.size()<128,L"Task limit reached");rows.push_back(L"0"+title);}
   else rows[selected]=rows[selected].substr(0,1)+title;
  }else if(action==3)rows[selected][0]=rows[selected][0]=='0'?'1':'0';
  else rows.erase(rows.begin()+selected);
  save(r,rows);SetWindowTextW(inputs[p.b],L"");redraw();return;
 }else if(k=="M"){
  I quantity=value(p.a)+(p.c?-p.b:p.b);guard(quantity>=0&&quantity<=32767,L"Stock out of range");
  save(source[p.a],{num(quantity)});reg[p.a]=quantity;
 }else if(k=="Ed"||k=="Kb"){editRows(i,action);for(HWND field:fields[i])if(field)SetWindowTextW(field,L"");redraw();return;}
 else if(k=="Tb"){openTable(i);redraw();return;}
 else if(k=="Vm"){
  trace.clear();try{I result=evaluate(p.a,value(p.b),true);trace.push_back(L"Return "+num(result));}
  catch(const wchar_t *e){trace.push_back(e);}
  auto &j=debugAt[i];j=action==3?0:action==2?(int)trace.size()-1:min(j+1,(int)trace.size()-1);
  W lines;
  for(int t=max(0,j-6);t<=j;t++)lines+=trace[t]+L"\r\n";
  SetWindowTextW(outputs[i],lines.c_str());return;
 }
 refresh();
}
static void redraw(){
 building=true;remember();closeMedia();
 for(auto &row:fields)fill_n(row,8,nullptr);
 for(auto &row:lanes)fill_n(row,6,nullptr);
 fill_n(laneSelected,256,-1);
 while(HWND h=GetWindow(root,GW_CHILD))DestroyWindow(h);
 fill_n(inputs,256,nullptr);fill_n(outputs,256,nullptr);
 RECT rect;GetClientRect(root,&rect);int width=max(480L,rect.right-60),y=20-scroll,tab=-1;
 auto label=[&](W txt,int h=32,bool large=false){
  HWND el=control(L"STATIC",txt,0,20,y,width,h,SS_NOPREFIX,large);y+=h+5;return el;
 };
 auto button=[&](W title,int id,int x,int w){return control(L"BUTTON",title,id,x,y,w,32,WS_TABSTOP);};
 if(!pages.empty()){
  int w=width/pages.size();
  for(int i=0;i<(int)pages.size();i++)button((page==i?L"\u2022 ":L"")+pages[i],9000+i,20+i*w,w-4);
  y+=48;
 }
 vector<pair<int,int>> tabs;
 for(int i=0;i<total;i++){
  auto &p=code[i];auto &k=p.op;W title=wide(p.text);
  if(k=="G"){tab++;continue;}if(tab>=0&&tab!=page)continue;
  if(k=="Ts"){
   label(title,36,true);
   int end=closeAt(i),depth=0;vector<int> keys={i};
   for(int j=i+1;j<end;j++){
    if(group(code[j].op))depth++;
    if(code[j].op=="Ge")depth--;
    if(!depth&&code[j].op=="Ta")keys.push_back(j);
   }
   int w=width/(int)keys.size();if(!selectedTab[i])selectedTab[i]=i;
   for(int j=0;j<(int)keys.size();j++){
    int key=keys[j];tabOwner[key]=i;
    button((selectedTab[i]==key?L"\u2022 ":L"")+wide(j?code[key].text:p.detail),13000+key,20+j*w,w-5);
   }
   y+=44;tabs.push_back({i,end});i=selectedTab[i];continue;
  }
  if(k=="Ta"&&!tabs.empty()){i=tabs.back().second;tabs.pop_back();continue;}
  if(k=="Ge"&&!tabs.empty()&&tabs.back().second==i){tabs.pop_back();continue;}
  if(k=="Md"||k=="Dc"){
   button((expanded[i]?L"-  ":L"+  ")+title,13000+i,20,width);y+=40;
   if(!expanded[i])i=closeAt(i);
   continue;
  }
  if(k=="Bt"||k=="Fb"){button(title,2000+i,20,width);y+=42;}
  if(k=="Mx"){
   label(title,36,true);button(L"Multiply on CPU",2000+i,20,200);button(L"Export CSV",3000+i,230,180);y+=40;outputs[i]=label(L"",38);
  }
  if(k=="Ms"||k=="Av"||k=="Pi"){
   bool picture=k=="Pi";
   label(k=="Ms"?title:wide(p.detail),36,true);
   if(k=="Ms")label(wide(p.detail));
   if(picture)label(wide(p.extra));
   outputs[i]=control(L"STATIC",L"",0,20,y,width,240,SS_BITMAP|SS_CENTERIMAGE);y+=250;
   button(k=="Ms"?L"Open media":picture?L"View image":L"Play",2000+i,20,120);
   if(!picture){
    button(L"Pause / resume",3000+i,150,150);button(L"Stop",4000+i,310,75);button(L"Speed",5000+i,395,90);
   }
   y+=46;
   if(!picture){
    for(int j=0;j<2;j++){
     control(L"STATIC",j?L"Volume":L"Seek",0,20,y,90,30);
     HWND slider=control(TRACKBAR_CLASSW,L"",11000+j*1000+i,112,y,width-92,32,TBS_NOTICKS);
     SendMessageW(slider,TBM_SETPOS,TRUE,j?100:0);y+=36;
    }
   }
  }
  if(k=="Hd"||k=="Hi"||k=="Pn"||k=="Ts"){label(title,40,true);label(wide(p.detail),46);}
  if(k=="Ta"||k=="Bg"||k=="Dc"||k=="Tx"||k=="T"||k=="Md")label(title,k=="Tx"?54:34,k!="Tx");
  if(k=="In"||k=="D"){
   label(title);inputs[p.r]=control(L"EDIT",invalid[p.r]?pending[p.r]:(k=="D"?money(reg[p.r]):num(reg[p.r])),1000+p.r,20,y,width,32,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
   y+=44;
  }
  if(k=="W"||k=="Al"||k=="Mt"||k=="F"||k=="J"||k=="Dv"||k=="Pr"||k=="Ch"||k=="U"){
   if(k=="U"){label(title);outputs[i]=control(L"EDIT",L"",0,20,y,width,220,ES_READONLY|ES_MULTILINE|WS_VSCROLL);y+=230;}
   else outputs[i]=label(L"",k=="Ch"?244:38,k=="Mt"||k=="Dv");
  }
  if(k=="M"||k=="Ev"||k=="R"||k=="H"){button(k=="H"?W(1,L"+-*/"[p.z]):title,2000+i,20,width);y+=41;}
  if(k=="Vm"){
   label(title,36,true);
   for(int j=0;j<3;j++)button(j==0?L"Step":j==1?L"Run":L"Restart",2000+j*1000+i,20+j*(width/3),width/3-4);
   y+=42;outputs[i]=label(L"",204);act(i,3);
  }
  if(k=="L"){
   inputs[p.b]=control(L"EDIT",pending[p.b],0,20,y,width,32,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);y+=42;
   const wchar_t* actions[]={L"Add",L"Edit",L"Toggle",L"Remove"};
   for(int j=0;j<4;j++)button(actions[j],2000+j*1000+i,20+j*(width/4),width/4-4);
   y+=42;outputs[i]=control(L"LISTBOX",L"",6000+i,20,y,width,210,LBS_NOTIFY|WS_BORDER|WS_TABSTOP|WS_VSCROLL);
   for(auto &s:stored[source[p.a]])SendMessageW(outputs[i],LB_ADDSTRING,0,(LPARAM)((s[0]=='1'?L"[x] ":L"[ ] ")+s.substr(1)).c_str());
   y+=218;
  }
  if(k=="Tb"||k=="Ed"||k=="Kb"){
   label(title,36,true);
   if(k=="Kb"){tables[i].filter();boardView(i,width,y);y+=235;}
   if(k=="Ed"||k=="Kb"){
    if(k!="Kb")label(wide(p.detail));auto schema=fieldsFor(schemaFor(k=="Kb"?i:source[p.a]));
    for(size_t j=0;j<schema.size();j++){
     W name=wide(schema[j].name.c_str())+L" ("+W(1,schema[j].type)+L")";
     control(L"STATIC",name,0,20,y,200,28);
     fields[i][j]=control(L"EDIT",drafts[i][j],0,224,y,width-204,28,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);y+=34;
    }
    for(int k=0;k<3;k++)button(k==0?L"Add":k==1?L"Save changes":L"Remove",2000+k*1000+i,20+k*(width/3),width/3-4);
    y+=42;control(L"STATIC",L"Search",0,20,y,130,30);
   }else button(L"Open CSV",2000+i,20,130);
   auto &t=tables[i];control(L"EDIT",t.query,7000+i,162,y,width-270,32,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
   control(L"STATIC",L"",8000+i,width-95,y,110,30);y+=42;
   auto grid=outputs[i]=control(WC_LISTVIEWW,L"",10000+i,20,y,width,365,LVS_REPORT|LVS_SINGLESEL|LVS_OWNERDATA|WS_TABSTOP|WS_BORDER);
   ListView_SetExtendedListViewStyle(grid,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
   if(!t.rows.empty()){
    int j=0;for(auto &name:t.rows.front()){
     LVCOLUMNW col={};col.mask=LVCF_TEXT|LVCF_WIDTH;col.cx=180;col.pszText=name.data();ListView_InsertColumn(grid,j++,&col);
    }
   }
   populate(i);y+=382;
  }
 }
 refresh();height=y+scroll;
 SCROLLINFO si={sizeof(si),SIF_RANGE|SIF_PAGE|SIF_POS,0,height,(UINT)rect.bottom,scroll};
 SetScrollInfo(root,SB_VERT,&si,TRUE);
 building=false;InvalidateRect(root,nullptr,TRUE);
}
static void moveTo(int next){
 RECT r;GetClientRect(root,&r);next=clamp(next,0,max(0,height-(int)r.bottom+1));
 ScrollWindowEx(root,0,scroll-next,nullptr,nullptr,nullptr,nullptr,SW_SCROLLCHILDREN|SW_INVALIDATE|SW_ERASE);
 scroll=next;SetScrollPos(root,SB_VERT,scroll,TRUE);
}
static LRESULT CALLBACK proc(HWND h,UINT message,WPARAM w,LPARAM l){
 try{
 if(message==WM_CTLCOLORSTATIC){
  SetBkMode((HDC)w,TRANSPARENT);SetTextColor((HDC)w,dark?RGB(238,240,246):RGB(24,32,48));return (LRESULT)background;
 }
 if(message==WM_HSCROLL&&l&&player){
  int id=GetDlgCtrlID((HWND)l);if(id%1000==mediaIndex){
   auto pos=SendMessageW((HWND)l,TBM_GETPOS,0,0);
   if(id/1000==12)player->SetVolume(float(pos)/100);
   else{
    PROPVARIANT duration={};
    if(SUCCEEDED(player->GetDuration(GUID_NULL,&duration))&&duration.vt==VT_I8){
     duration.hVal.QuadPart=duration.hVal.QuadPart*pos/100;player->SetPosition(GUID_NULL,&duration);
    }
    PropVariantClear(&duration);
   }
  }
  return 0;
 }
 if(message==WM_DESTROY){closeMedia();PostQuitMessage(0);return 0;}
 if(message==WM_SIZE&&root&&w!=SIZE_MINIMIZED&&!building){redraw();moveTo(scroll);return 0;}
 if(message==WM_MOUSEWHEEL){moveTo(scroll-GET_WHEEL_DELTA_WPARAM(w)/2);return 0;}
 if(message==WM_VSCROLL){
  int kind=LOWORD(w);moveTo(kind==SB_THUMBTRACK||kind==SB_THUMBPOSITION?HIWORD(w):scroll+(kind==SB_LINEUP?-32:kind==SB_LINEDOWN?32:kind==SB_PAGEUP?-300:kind==SB_PAGEDOWN?300:0));return 0;
 }
 if(message==WM_NOTIFY&&!building){
  auto hdr=(NMHDR*)l;int i=(int)hdr->idFrom-10000;
  if(i>=0&&i<total&&(code[i].op=="Tb"||(code[i].op=="Ed"||code[i].op=="Kb"))){
   auto &t=tables[i];
   if(hdr->code==LVN_ITEMCHANGED&&(code[i].op=="Ed"||code[i].op=="Kb")){
    auto change=(NMLISTVIEW*)l;
    if((change->uNewState&LVIS_SELECTED)&&(size_t)change->iItem<t.visible.size()){
     auto &row=t.rows[t.visible[change->iItem]];
     for(size_t j=0;j<row.size();j++)SetWindowTextW(fields[i][j],row[j].c_str());
    }
   }else if(hdr->code==LVN_GETDISPINFOW){
    auto &item=((NMLVDISPINFOW*)l)->item;
    if((item.mask&LVIF_TEXT)&&(size_t)item.iItem<t.visible.size()&&(size_t)item.iSubItem<t.rows[0].size())
     item.pszText=t.rows[t.visible[item.iItem]][item.iSubItem].data();
   }else if(hdr->code==LVN_COLUMNCLICK){
    int c=((NMLISTVIEW*)l)->iSubItem;t.reverse=c==t.column&&!t.reverse;t.column=c;populate(i);
   }
   return 0;
  }
 }
 if(message==WM_COMMAND&&!building){
  int id=LOWORD(w),i=id%1000,kind=id/1000;
  if(kind==9&&HIWORD(w)==BN_CLICKED){page=i;scroll=0;redraw();}
  if(i>=total)return 0;
  if(kind==13&&HIWORD(w)==BN_CLICKED){
   if(code[i].op=="Md"||code[i].op=="Dc")expanded[i]=!expanded[i];
   else selectedTab[tabOwner[i]]=i;
   redraw();moveTo(scroll);return 0;
  }
  if(kind>=14&&kind<=19&&HIWORD(w)==LBN_SELCHANGE){
   auto &ids=laneRows[i][kind-14];int j=SendMessageW((HWND)l,LB_GETCURSEL,0,0);
   if((size_t)j<ids.size()){
    int row=laneSelected[i]=ids[j];auto &t=tables[i];
    for(auto list:lanes[i])if(list&&list!=(HWND)l)SendMessageW(list,LB_SETCURSEL,-1,0);
    auto pos=find(t.visible.begin(),t.visible.end(),row);
    if(pos!=t.visible.end()){ListView_SetItemState(outputs[i],pos-t.visible.begin(),LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);}
    for(int f=0;f<4;f++)SetWindowTextW(fields[i][f],t.rows[row][f].c_str());
   }
   return 0;
  }
  if(kind>=20&&kind<=25&&HIWORD(w)==BN_CLICKED){
   int row=laneSelected[i];guard(row>0,L"Select a card");
   auto rows=tables[i].rows;VayBoard board(code[i].detail,code[i].extra);
   rows[row][0]=wide(board.lanes.at(kind-20).c_str());database::write(i,rows);
   tables[i].rows=move(rows);SetWindowTextW(fields[i][0],tables[i].rows[row][0].c_str());redraw();return 0;
  }
  if(kind==1&&HIWORD(w)==EN_CHANGE){
   try{reg[i]=parse(readText((HWND)l),code[source[i]].op=="D");invalid[i]=false;}
   catch(const wchar_t*){invalid[i]=true;}
   refresh();
   for(int j=0;j<total;j++)if(outputs[j]&&code[j].op=="Vm")act(j,3);
  }
  if(kind==6&&HIWORD(w)==LBN_SELCHANGE){
   auto &p=code[i];auto index=SendMessageW((HWND)l,LB_GETCURSEL,0,0);
   if(index>=0)SetWindowTextW(inputs[p.b],stored[source[p.a]][index].c_str()+1);
  }
  if(kind==7&&HIWORD(w)==EN_CHANGE){
   tables[i].query=readText((HWND)l);populate(i);
   if(code[i].op=="Kb"){
    laneSelected[i]=-1;VayBoard board(code[i].detail,code[i].extra);
    for(int j=0;j<(int)board.lanes.size();j++){
     auto list=lanes[i][j];SendMessageW(list,LB_RESETCONTENT,0,0);laneRows[i][j].clear();
     for(int row:tables[i].visible){
      auto &data=tables[i].rows[row];if(data[0]!=wide(board.lanes[j].c_str()))continue;
      W title=L"["+data[2]+L"] "+data[1];
      SendMessageW(list,LB_ADDSTRING,0,(LPARAM)title.c_str());laneRows[i][j].push_back(row);
     }
    }
   }
  }
  if(kind>=2&&kind<=5&&HIWORD(w)==BN_CLICKED)act(i,kind-1);
  return 0;
 }
 }catch(const wchar_t *e){if(testing){fwprintf(stderr,L"%ls\n",e);ExitProcess(9);}MessageBoxW(h,e,L"VAY",MB_ICONWARNING);return 0;}
 return DefWindowProcW(h,message,w,l);
}
static int smokeTest(){
 guard(exact(-1,50,2)==-1&&exact(3,200,3)==2&&parse(L"-1.05",true)==-105,L"Decimal mismatch");
 guard(csv(L"a,b\r\n1,\"x\"\"y\nz\"")[1][1]==L"x\"y\nz",L"CSV mismatch");
 for(int i=0;i<total;i++){
  auto &p=code[i];
  if(p.op=="Av"||p.op=="Pi"||p.op=="Tf"||p.op=="Nl"){
   guard(FindResourceW(nullptr,MAKEINTRESOURCEW(1002+i*2),MAKEINTRESOURCEW(10))!=nullptr,L"Missing embedded asset");
  }
  if(p.op=="Kb"){
   if(lanes[i][0]&&!laneRows[i][0].empty()){
    auto first=laneRows[i][0][0];VayBoard board(p.detail,p.extra);
    SendMessageW(lanes[i][0],LB_SETCURSEL,0,0);
    SendMessageW(root,WM_COMMAND,MAKEWPARAM(14000+i,LBN_SELCHANGE),(LPARAM)lanes[i][0]);
    guard(laneSelected[i]==first,L"Board selection failed");
    SendMessageW(root,WM_COMMAND,MAKEWPARAM(21000+i,BN_CLICKED),0);
    guard(tables[i].rows[first][0]==wide(board.lanes[1].c_str()),L"Board move failed");
   }
   auto rows=tables[i].rows;database::write(i,rows);Table loaded;database::read(i,loaded);
   guard(rows==loaded.rows,L"Board round trip failed");
  }
  if(p.op=="Ed"){
   int r=source[p.a];auto rows=tables[i].rows;
   vector<W> row;
   for(auto f:fieldsFor(code[r].text))row.push_back(f.type=='t'?L"Test":f.type=='d'?L"2024-02-29":f.type=='b'?L"true":L"1");
   validateRow(r,row,rows,-1);rows.push_back(row);database::write(r,rows);
   Table loaded;database::read(r,loaded);guard(loaded.rows==rows,L"SQLite round trip failed");
  }
  if(p.op=="Ev"||p.op=="H")act(i,1);
  if(p.op=="Ch")for(int j=0;j<8;j++)evaluate(p.a,value(p.b)+j);
  if(p.op=="Dv")evaluate(p.a,value(p.b));
 }
 for(int j=0;j<(int)pages.size();j++){page=j;redraw();}
 for(int i=0;i<total;i++)if(code[i].op=="Ta"){
  page=0;redraw();SendMessageW(root,WM_COMMAND,MAKEWPARAM(13000+i,BN_CLICKED),0);
  guard(selectedTab[tabOwner[i]]==i,L"Tab selection failed");
 }
 return 0;
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR cmd,int show){
 try{
 bool smoke=!strcmp(cmd,"--smoke");testing=smoke;
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 Gdiplus::GdiplusStartupInput startup;ULONG_PTR gdip=0;Gdiplus::GdiplusStartup(&gdip,&startup,nullptr);
 init(smoke||*cmd);
 for(int i=0;i<total;i++)if((code[i].op=="Ed"||code[i].op=="Kb")){
  database::open(smoke||*cmd);database::read(code[i].op=="Kb"?i:source[code[i].a],tables[i]);
 }
 int fn=0;long long arg=0;
 if(sscanf(cmd,"--eval %d %lld",&fn,&arg)==2){
  guard(fn>=0&&fn<(int)functions.size(),L"Function index out of range");
  I result=evaluate(fn,arg,true);printf("%lld %zu\n",result,trace.size());return 0;
 }
 INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_BAR_CLASSES};InitCommonControlsEx(&controls);
 background=CreateSolidBrush(dark?RGB(25,29,38):RGB(246,248,252));
 font=CreateFontW(-18,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
 bold=CreateFontW(-23,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
 WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
 wc.hbrBackground=background;wc.lpszClassName=L"VayWorkspace";if(!RegisterClassW(&wc))return 2;
 root=CreateWindowExW(rtl?WS_EX_LAYOUTRTL|WS_EX_RTLREADING:0,wc.lpszClassName,L"VAY",WS_OVERLAPPEDWINDOW|WS_VSCROLL,CW_USEDEFAULT,CW_USEDEFAULT,920,760,nullptr,nullptr,instance,nullptr);
 if(!root)return 3;
 redraw();if(smoke)return smokeTest();
 ShowWindow(root,show);MSG msg;
 while(GetMessageW(&msg,nullptr,0,0)>0)if(!IsDialogMessageW(root,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 return 0;
 }catch(const wchar_t *e){fwprintf(stderr,L"%ls\n",e);if(!*cmd)MessageBoxW(nullptr,e,L"VAY",MB_ICONERROR);return 1;}
}
