#include <vector>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <random>
#include <cstdlib>
#include <fstream>
#include <algorithm>
using Buf=std::vector<float>;
static int ac;
static char** av;
void v_check(bool b){if(!b)throw std::runtime_error("Invalid input or dimensions");}
int v_size(double n){v_check(n>=0&&n<=268435456&&n==std::floor(n));return int(n);}
const char* arg(int i){v_check(i>0&&i<ac);return av[i];}
int v_argc(){return ac-1;}
int v_arg(int i){char* end;auto a=arg(i);errno=0;auto n=strtol(a,&end,10);v_check(!errno&&end!=a&&!*end&&n>=0&&n<=2147483647);return n;}
int v_len(const Buf& x){return int(x.size());}
double v_exp(double x){return std::exp(x);}
double v_sqrt(double x){return std::sqrt(x);}
double v_log(double x){return std::log(x);}
double v_pow(double x,double y){return std::pow(x,y);}
double v_random(){static std::mt19937 gen(711);static std::normal_distribution<float> dist;return dist(gen);}
void v_print(double x){printf("%.10g\n",x);}
void v_emit(int x){putchar(x);fflush(stdout);}
void v_fill(Buf& x,double a){std::fill(x.begin(),x.end(),a);}
void v_text(Buf& x,int i){auto p=arg(i);x.clear();while(*p)x.push_back((unsigned char)*p++);}
void v_read(Buf& x,int i,int unit){
 std::ifstream f(arg(i),std::ios::binary|std::ios::ate);v_check(bool(f)&&(unit==1||unit==4));
 auto n=f.tellg();v_check(n>=0&&n%unit==0);x.resize(v_size(n/unit));f.seekg(0);
 if(unit==4)f.read((char*)x.data(),n);
 else for(auto& a:x)a=f.get();
 v_check(bool(f));
}
void v_save(const Buf& x,int i){
 auto f=fopen(arg(i),"wbx");v_check(f);auto n=fwrite(x.data(),4,x.size(),f);
 auto rc=fclose(f);v_check(!rc&&n==x.size());
}


#include <cstring>
unsigned v_bits(const Buf& a,int i){unsigned n;memcpy(&n,&a.at(i),4);return n;}
int v_integer(double n){return v_size(n);}

void v_setbits(Buf& a,int i,unsigned n){memcpy(&a.at(i),&n,4);}
double v_decimal(int i){auto a=arg(i);char* e;auto x=strtod(a,&e);v_check(e!=a&&!*e&&std::isfinite(x));return x;}
void v_copy(Buf& dst,int start,const Buf& src,int pos,int n){
 v_check(start>=0&&pos>=0&&n>=0&&double(start)+n<=dst.size()&&double(pos)+n<=src.size());
 if(n)memmove(dst.data()+start,src.data()+pos,4ULL*n);
}

int v_i8(const Buf& a,int byte){
 v_check(byte>=0&&size_t(byte)<a.size()*4);
 int x=reinterpret_cast<const unsigned char*>(a.data())[byte];
 return x<128?x:x-256;
}

void v_resize(Buf& a,double n){a.resize(v_size(n));}

unsigned v_checksum(const Buf& a){
 unsigned h=2166136261u;
 for(size_t i=0;i<a.size()*4;++i)h=(h^reinterpret_cast<const unsigned char*>(a.data())[i])*16777619u;
 return h;
}
