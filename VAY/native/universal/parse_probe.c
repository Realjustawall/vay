/* Same retained integer grammar and bounds as the direct compiler. */
#include <stdio.h>
#include <time.h>
#include <limits.h>
#ifdef __cplusplus
#include <charconv>
#endif
static int parse(const char *start,const char *end,int *v){
 if(start==end||end-start>11)return 0;
#ifdef __cplusplus
 auto result=std::from_chars(start,end,*v);
 return result.ec==std::errc() && result.ptr==end && *v!=INT_MIN;
#else
 int negative=*start=='-';
 start+=negative;
 if(start==end)return 0;
 int value=0;
 while(start!=end){
  unsigned digit=(unsigned)(*start++-'0');
  if(digit>9||value>(INT_MAX-(int)digit)/10)return 0;
  value=value*10+(int)digit;
 }
 *v=negative?-value:value;
 return 1;
#endif
}
int main(void){
 char tokens[4096][16];int lengths[4096];
 for(int i=0;i<4096;i++)lengths[i]=sprintf(tokens[i],"%d",(i-2048)*999983);
 int v=0;volatile long long checksum=0;
 const char *bad="2147483648";if(parse(bad,bad+10,&v))return 2;
 clock_t begin=clock();
 for(int r=0;r<1024;r++)for(int i=0;i<4096;i++){
  if(!parse(tokens[i],tokens[i]+lengths[i],&v))return 3;
  checksum+=v;
 }
 printf("%lld %.3f\n",checksum,1000.*(clock()-begin)/CLOCKS_PER_SEC);
 return 0;
}
