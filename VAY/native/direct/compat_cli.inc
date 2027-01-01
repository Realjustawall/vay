#include <cmath>
#include <sstream>
#include <fstream>
#include <filesystem>
namespace compat {
struct Matrix {int n=0;vector<float> values;};
Matrix read(const wchar_t* name){
 ifstream file(filesystem::path(name),ios::binary|ios::ate);auto size=file.tellg();
 require(file&&size>0&&size<=16777216,"Matrix file size out of range");
 S data(size,' ');file.seekg(0);file.read(data.data(),size);require(file.good(),"Matrix read failed");
 if(data.substr(0,3)=="\xef\xbb\xbf")data.erase(0,3);
 auto trim=[](S &x){x.erase(x.find_last_not_of(" \r\n\t")+1);x.erase(0,x.find_first_not_of(" \r\n\t"));};
 trim(data);istringstream rows(data);S row;
 Matrix m;m.n=1+count(data.begin(),data.end(),'\n');require(m.n<=1024,"Matrix too large");
 while(getline(rows,row)){
  require(count(row.begin(),row.end(),',')==m.n-1,"Expected square matrix");
  istringstream fields(row);S field;
  while(getline(fields,field,',')){
   trim(field);require(!field.empty()&&field.find_first_not_of("0123456789+-eE.")==S::npos,"Invalid matrix cell");
   char *end=nullptr;double v=strtod(field.c_str(),&end);
   require(!*end&&isfinite(v)&&abs(v)<=1e6,"Invalid matrix value");m.values.push_back(float(v));
  }
 }
 require(m.values.size()==size_t(m.n*m.n),"Incomplete matrix");return m;
}
int matrix(const wchar_t *first,const wchar_t *second){
 auto a=read(first),b=read(second);require(a.n==b.n,"Mismatched matrix dimensions");
 int n=a.n;for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)swap(b.values[i*n+j],b.values[j*n+i]);
 for(int i=0;i<n;i++)for(int j=0;j<n;j++){
  double sum=0;for(int k=0;k<n;k++)sum+=double(a.values[i*n+k])*b.values[j*n+k];
  printf("%.9g%c",float(sum),j+1==n?'\n':',');
 }
 return ferror(stdout)?1:0;
}
int init(const wchar_t* name){
 wstring path=name;require(path.size()>4&&!_wcsicmp(path.c_str()+path.size()-4,L".vay"),"Expected .vay output");
 FILE* file=_wfopen(name,L"wbx");require(file,"Cannot create new file");
 auto result=fputs("@A.Nm{0,1,1,0}\n",file);auto close=fclose(file);
 require(result>=0&&!close,"Could not save starter");wprintf(L"%ls\n",name);return 0;
}
}
