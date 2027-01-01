/*records*/
#include <shlobj.h>
static string schemaFor(int r){return code[r].op=="Kb"?"lane:t,title:t,priority:q,note:t?":code[r].text;}
namespace database {
using Handle=void*;
static Handle db;
static HMODULE dll;
template<class T> static T api(const char *name){
 auto p=GetProcAddress(dll,name);guard(p!=nullptr,L"System SQLite API missing");return reinterpret_cast<T>(p);
}
static void sql(const char* query){
 guard(!api<int(*)(Handle,const char*,void*,void*,void*)>("sqlite3_exec")(db,query,nullptr,nullptr,nullptr),L"Database statement failed");
}
struct Statement{
 Handle st=nullptr;
 Statement(const char *text){
  guard(!api<int(*)(Handle,const char*,int,Handle*,void*)>("sqlite3_prepare_v2")(db,text,-1,&st,nullptr),L"Invalid database query");
 }
 ~Statement(){api<int(*)(Handle)>("sqlite3_finalize")(st);}
 void bind(int index,const W &data){
  guard(!api<int(*)(Handle,int,const void*,int,void*)>("sqlite3_bind_text16")(st,index,data.c_str(),data.size()*2,(void*)-1),L"Database binding failed");
 }
 bool row(){
  int rc=api<int(*)(Handle)>("sqlite3_step")(st);guard(rc==100||rc==101,L"Database read or write failed");return rc==100;
 }
 W get(int col){
  auto p=api<const wchar_t*(*)(Handle,int)>("sqlite3_column_text16")(st,col);guard(p,L"Invalid stored value");return p;
 }
};
static void open(bool test){
 if(db)return;
 dll=LoadLibraryExW(L"winsqlite3.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);guard(dll,L"Windows SQLite unavailable");
 W path=L":memory:";
 if(!test){
  wchar_t dir[MAX_PATH];guard(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir)),L"Cannot locate local data");
  path=W(dir)+L"\\VAY";CreateDirectoryW(path.c_str(),nullptr);path+=L"\\workspace-v1.sqlite";
 }
 guard(!api<int(*)(const wchar_t*,Handle*)>("sqlite3_open16")(path.c_str(),&db),L"Cannot open local database");
 sql("CREATE TABLE IF NOT EXISTS collections(app TEXT PRIMARY KEY,schema TEXT NOT NULL,revision INTEGER NOT NULL);"
     "CREATE TABLE IF NOT EXISTS cells(app TEXT NOT NULL,r INTEGER NOT NULL,c INTEGER NOT NULL,v TEXT NOT NULL,PRIMARY KEY(app,r,c))");
}
static W name(int r){return identity+L"/"+num(code[r].a);}
static W revision[256];
static void read(int r,Table &t){
 W id=name(r);auto fields=fieldsFor(schemaFor(r));W schema=wide(schemaFor(r).c_str());
 vector<W> labels;
 for(auto &field:fields)labels.push_back(wide(field.name.c_str()));
 t.rows={labels};
 Statement info("SELECT schema,revision FROM collections WHERE app=?");
 info.bind(1,id);if(!info.row()){
  if(code[r].op=="Kb"){
   VayBoard board(code[r].detail,code[r].extra);
   for(auto &card:board.cards){vector<W> row;for(auto &s:card)row.push_back(wide(s.c_str()));t.rows.push_back(row);}
  }
  return;
 }
 W prior=info.get(0);revision[r]=info.get(1);
 size_t previous=1+count(prior.begin(),prior.end(),L',');
 if(schema!=prior){
  guard(schema.find(prior+L",")==0,L"Incompatible schema");
  for(size_t i=previous;i<fields.size();i++)guard(fields[i].marker=='?',L"New fields must be optional");
 }
 Statement cells("SELECT r,c,v FROM cells WHERE app=? ORDER BY r,c");
 cells.bind(1,id);size_t index=0;
 while(cells.row()){
  guard(index/previous<10000&&cells.get(0)==num(index/previous)&&cells.get(1)==num(index%previous),L"Invalid table contents");
  if(index%previous==0)t.rows.emplace_back(fields.size());
  t.rows.back()[index%previous]=cells.get(2);index++;
 }
 guard(!(index%previous),L"Incomplete stored row");
}
static void write(int r,const Rows &rows){
 W id=name(r),schema=wide(schemaFor(r).c_str());I next=revision[r].empty()?1:parse(revision[r],false)+1;
 sql("BEGIN IMMEDIATE");
 try{
  {
   Statement info("SELECT revision FROM collections WHERE app=?");info.bind(1,id);
   guard((info.row()?info.get(0):L"")==revision[r],L"Table changed. Reopen to avoid losing edits.");
  }
  Statement meta("INSERT OR REPLACE INTO collections VALUES(?,?,?)");meta.bind(1,id);meta.bind(2,schema);meta.bind(3,num(next));meta.row();
  Statement clear("DELETE FROM cells WHERE app=?");clear.bind(1,id);clear.row();
  Statement insert("INSERT INTO cells VALUES(?,?,?,?)");insert.bind(1,id);
  for(size_t i=1;i<rows.size();i++){
   insert.bind(2,num(i-1));
   for(size_t j=0;j<rows[i].size();j++){
    insert.bind(3,num(j));insert.bind(4,rows[i][j]);insert.row();
    api<int(*)(Handle)>("sqlite3_reset")(insert.st);
   }
  }
  sql("COMMIT");revision[r]=num(next);
 }catch(...){sql("ROLLBACK");throw;}
}
}
static void validateRow(int r,vector<W>& row,const Rows& rows,int skip){
 auto fields=fieldsFor(schemaFor(r));
 if(code[r].op=="Kb"){
  VayBoard board(code[r].detail,code[r].extra);bool valid=false;
  for(auto &name:board.lanes)if(row[0]==wide(name.c_str()))valid=true;
  guard(valid&&row[1].size()<=100&&row[3].size()<=240&&parse(row[2],false)>=0&&parse(row[2],false)<=2,L"Use an existing lane and priority 0, 1 or 2");
 }
 guard(fields.size()==row.size(),L"Wrong field count");
 for(size_t j=0;j<fields.size();j++){
  auto f=fields[j];auto &x=row[j];
  if(x.empty()){guard(f.marker=='?',L"Missing required value");continue;}
  if(f.type=='t')guard(x.size()<=(code[r].op=="Kb"&&j==3?240:160),L"Text exceeds 160 characters");
  else if(f.type=='b')guard(x==L"true"||x==L"false",L"Use true or false");
  else if(f.type=='d'){
   guard(x.size()==10&&x[4]=='-'&&x[7]=='-',L"Use YYYY-MM-DD");
   int y=parse(x.substr(0,4),false),m=parse(x.substr(5,2),false),day=parse(x.substr(8,2),false);
   int last[]={0,31,28+(y%4==0&&(y%100!=0||y%400==0)),31,30,31,30,31,31,30,31,30,31};
   guard(y>=1&&m>=1&&m<=12&&day>=1&&day<=last[m],L"Invalid date");
  }else{
   I n=parse(x,false);
   guard(f.type=='m'?abs(n)<=maxMoney:(n<=(I)INT_MAX&&n>=(f.type=='q'?0:INT_MIN)),L"Value outside field range");
   x=num(n);
  }
  if(f.marker=='!')for(int i=1;i<(int)rows.size();i++)if(i!=skip)guard(rows[i][j]!=x,L"Duplicate unique value");
 }
}
static HWND fields[256][8];
static void editRows(int i,int action){
 int r=code[i].op=="Kb"?i:source[code[i].a];auto &t=tables[i];
 int selected=ListView_GetNextItem(outputs[i],-1,LVNI_SELECTED);
 guard(action==1||(selected>=0&&selected<(int)t.visible.size()),L"Select a row");
 int index=action==1?-1:t.visible[selected];
 Rows rows=t.rows;
 if(action==3){
  if(MessageBoxW(root,L"Remove this row?",L"Confirm",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
  rows.erase(rows.begin()+index);
 }else{
  vector<W> row;
  for(size_t j=0;j<rows[0].size();j++)row.push_back(readText(fields[i][j]));
  validateRow(r,row,rows,index);
  if(action==1){guard(rows.size()<=(code[r].op=="Kb"?200:10000),L"Table full");rows.push_back(row);}
  else rows[index]=row;
 }
 database::write(r,rows);t.rows=move(rows);t.filter();
}
