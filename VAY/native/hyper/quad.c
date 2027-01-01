// One Linux process. Blood exports a non-null Slots pointer and traps on NULL.
// The comparison uses valid pointers to exactly three contiguous doubles.
#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <assert.h>
#include <math.h>
typedef int (*Event)(double*,unsigned,unsigned,double);
extern int product(double*,unsigned,unsigned,double);
extern double batch(Event,unsigned);
static uint64_t ns(void){
 struct timespec t;
 if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
 return 1000000000ull*t.tv_sec+t.tv_nsec;
}
int __wrap_main(void){
 const char* names[]={"blood","vay","c","rust"};
 Event f[]={product,NULL,NULL,NULL};
 for(int i=0;i<4;i++){
  if(i){
   char path[48];snprintf(path,sizeof path,"./%s.so",names[i]);
   void *lib=dlopen(path,RTLD_NOW|RTLD_LOCAL);
   if(!lib){fprintf(stderr,"%s\n",dlerror());return 2;}
   f[i]=(Event)dlsym(lib,"vay_event_v1");
   if(!f[i])return 3;
  }
  double v[3]={NAN,2,42};
  if(f[i](v,3,2,0)!=3||v[2]!=42||f[i](v,2,0,1)!=1||f[i](v,3,3,0)!=6)return 4;
  v[0]=v[1]=1e10;
  if(f[i](v,3,2,0)!=5||v[2]!=42)return 5;
  for(int a=-50;a<=50;a++)for(int b=-50;b<=50;b++){
   if(f[i](v,3,0,a)||f[i](v,3,1,b)||f[i](v,3,2,0)||v[2]!=a*b)return 6;
  }
 }
 unsigned order[]={0,1,2,3},seed=57231;
 puts("trial,language,ns");
 for(int t=0;t<31;t++){
  for(int j=3;j;j--){
   seed=1664525*seed+1013904223;
   int k=(seed>>8)%(j+1);
   unsigned tmp=order[j];order[j]=order[k];order[k]=tmp;
  }
  for(int j=0;j<4;j++){
   unsigned i=order[j];
   uint64_t start=ns();double sum=batch(f[i],1048576);uint64_t end=ns();
   if(!start||end<=start||sum!=16.0*32640*32640)return 7;
   printf("%d,%s,%llu\n",t,names[i],(unsigned long long)(end-start));
  }
 }
 return 0;
}
