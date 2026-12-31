// Bounded streaming transport for Reduce i32. Never store the entire response.
#include <curl/curl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define LIMIT (1ULL<<32)
typedef struct {uint64_t count;int64_t sum;unsigned char word[4];} State;
static size_t receive(char *data,size_t size,size_t n,void *opaque){
 State *s=opaque;
 if(size&&n>(LIMIT-s->count)/size)return 0;
 size_t length=size*n,i=0;
 while((s->count%4)&&i<length){
  s->word[s->count++%4]=data[i++];
  if(!(s->count%4)){int32_t x;memcpy(&x,s->word,4);s->sum+=x;}
 }
 for(;length-i>=4;i+=4){int32_t x;memcpy(&x,data+i,4);s->sum+=x;s->count+=4;}
 while(i<length)s->word[s->count++%4]=data[i++];
 return length;
}
int main(int argc,char** argv){
 if(argc!=2)return 2;
 if(!strcmp(argv[1],"--smoke")){
  State test={0};int32_t data[]={INT32_MIN,INT32_MAX,-4,17,3};
  receive((char*)data,1,1,&test);receive((char*)data+1,1,sizeof(data)-1,&test);
  return test.sum!=15;
 }
 const char *url=argv[1];
 if(strlen(url)>4096||strchr(url,'#'))return 2;
 if(strncmp(url,"https://",8)&&strncmp(url,"http://127.0.0.1:",17)&&strncmp(url,"http://127.0.0.1/",17))return 2;
 if(curl_global_init(CURL_GLOBAL_DEFAULT))return 3;
 CURL *easy=curl_easy_init();
 CURLM *multi=curl_multi_init();
 int result=3,added=0,running=0;
 State state={0};
 if(!easy||!multi)goto end;
#define SET(k,v) if(curl_easy_setopt(easy,k,v)!=CURLE_OK)goto end
 SET(CURLOPT_URL,url);
 SET(CURLOPT_DISALLOW_USERNAME_IN_URL,1L);
 SET(CURLOPT_PROTOCOLS_STR,"http,https");
 SET(CURLOPT_PROXY,"");
 SET(CURLOPT_FOLLOWLOCATION,0L);
 SET(CURLOPT_SSL_VERIFYHOST,2L);
 SET(CURLOPT_SSL_VERIFYPEER,1L);
 SET(CURLOPT_CONNECTTIMEOUT_MS,5000L);
 SET(CURLOPT_TIMEOUT_MS,30000L);
 SET(CURLOPT_NOSIGNAL,1L);
 SET(CURLOPT_MAXFILESIZE_LARGE,(curl_off_t)LIMIT);
 SET(CURLOPT_WRITEFUNCTION,receive);
 SET(CURLOPT_WRITEDATA,&state);
 if(curl_multi_add_handle(multi,easy)!=CURLM_OK)goto end;
 added=1;
 do{
  if(curl_multi_perform(multi,&running)!=CURLM_OK)goto end;
  if(running&&curl_multi_poll(multi,NULL,0,1000,NULL)!=CURLM_OK)goto end;
 }while(running);
 int pending;CURLMsg *msg=curl_multi_info_read(multi,&pending);
 long status;curl_off_t expected;
 if(!msg||msg->msg!=CURLMSG_DONE||msg->data.result!=CURLE_OK||
    curl_easy_getinfo(easy,CURLINFO_RESPONSE_CODE,&status)||status!=200||
    curl_easy_getinfo(easy,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&expected)||
    expected<0||expected!=state.count||state.count%4)goto end;
 printf("{\"count\":%llu,\"sum\":%lld}\n",(unsigned long long)state.count/4,(long long)state.sum);
 result=0;
end:
 if(added)curl_multi_remove_handle(multi,easy);
 if(multi)curl_multi_cleanup(multi);
 if(easy)curl_easy_cleanup(easy);
 curl_global_cleanup();
 return result;
}
