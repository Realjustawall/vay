// Generated Win64 console target. Input is little-endian signed int32.
#include <wchar.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <emmintrin.h>
#define BLOCK (256*1024)
#define LIMIT (1ULL<<32)

static int64_t sum32(const unsigned char* p,DWORD bytes){
 __m128i sums=_mm_setzero_si128();
 DWORD j=0;
 for(;j+16<=bytes;j+=16){
  __m128i x=_mm_loadu_si128((const __m128i*)(p+j));
  __m128i sign=_mm_srai_epi32(x,31);
  sums=_mm_add_epi64(sums,_mm_unpacklo_epi32(x,sign));
  sums=_mm_add_epi64(sums,_mm_unpackhi_epi32(x,sign));
 }
 int64_t total=_mm_cvtsi128_si64(_mm_add_epi64(sums,_mm_srli_si128(sums,8)));
 for(;j<bytes;j+=4){int32_t x;memcpy(&x,p+j,4);total+=x;}
 return total;
}
static int report(uint64_t bytes,int64_t sum){
 printf("{\"count\":%llu,\"sum\":%lld}\n",(unsigned long long)(bytes/4),(long long)sum);
 return 0;
}
#if NETWORK
#include <winhttp.h>
static int request(const wchar_t* url){
 URL_COMPONENTS u={0};
 u.dwStructSize=sizeof u;u.dwHostNameLength=u.dwUrlPathLength=u.dwExtraInfoLength=(DWORD)-1;
 u.dwUserNameLength=u.dwPasswordLength=(DWORD)-1;
 if(wcslen(url)>4096||!WinHttpCrackUrl(url,0,0,&u)||!u.dwHostNameLength||u.dwHostNameLength>255||
    u.dwUserNameLength||u.dwPasswordLength||wcschr(url,L'#'))return 2;
 wchar_t host[256],path[4100];
 wmemcpy(host,u.lpszHostName,u.dwHostNameLength);host[u.dwHostNameLength]=0;
 BOOL tls=u.nScheme==INTERNET_SCHEME_HTTPS;
 if(!tls&&(u.nScheme!=INTERNET_SCHEME_HTTP||wcscmp(host,L"127.0.0.1")))return 2;
 if(u.dwUrlPathLength){wmemcpy(path,u.lpszUrlPath,u.dwUrlPathLength);path[u.dwUrlPathLength]=0;}
 else wcscpy(path,L"/");
 if(u.dwExtraInfoLength)wcsncat(path,u.lpszExtraInfo,u.dwExtraInfoLength);
 HINTERNET session=WinHttpOpen(L"VAY/1",WINHTTP_ACCESS_TYPE_NO_PROXY,NULL,NULL,0),connection=NULL,r=NULL;
 unsigned char* buf=NULL;int rc=3;
 if(!session||!WinHttpSetTimeouts(session,5000,5000,10000,10000))goto done;
 connection=WinHttpConnect(session,host,u.nPort,0);if(!connection)goto done;
 r=WinHttpOpenRequest(connection,L"GET",path,NULL,NULL,NULL,tls?WINHTTP_FLAG_SECURE:0);
 DWORD flags=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
 if(!r||!WinHttpSetOption(r,WINHTTP_OPTION_DISABLE_FEATURE,&flags,sizeof flags)||
    !WinHttpSendRequest(r,NULL,0,NULL,0,0,0)||!WinHttpReceiveResponse(r,NULL))goto done;
 DWORD code,size=sizeof code;
 if(!WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&size,NULL)||code!=200)goto done;
 wchar_t length[32];size=sizeof length;uint64_t expected=0;
 if(!WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_LENGTH,NULL,length,&size,NULL)||!*length)goto done;
 for(wchar_t* q=length;*q;q++){
  if(*q<L'0'||*q>L'9')goto done;
  expected=expected*10+(*q-L'0');if(expected>LIMIT)goto done;
 }
 if(expected%4)goto done;
 buf=HeapAlloc(GetProcessHeap(),0,BLOCK+4);if(!buf)goto done;
 uint64_t bytes=0;int64_t sum=0;DWORD tail=0;
 for(;;){
  DWORD got=0;if(!WinHttpReadData(r,buf+tail,BLOCK,&got))goto done;
  if(!got)break;
  bytes+=got;if(bytes>expected)goto done;
  DWORD n=(tail+got)&~3u;sum+=sum32(buf,n);
  tail=tail+got-n;memmove(buf,buf+n,tail);
 }
 if(!tail&&bytes==expected)rc=report(bytes,sum);
done:
 if(buf)HeapFree(GetProcessHeap(),0,buf);
 if(r)WinHttpCloseHandle(r);if(connection)WinHttpCloseHandle(connection);if(session)WinHttpCloseHandle(session);
 return rc;
}
#else
typedef struct {HANDLE file;uint64_t bytes,offset;int64_t sum;int success;} Job;
static DWORD WINAPI reduceBlocks(void* arg){
 Job* job=arg;
 HANDLE event=CreateEventW(NULL,TRUE,FALSE,NULL);
 unsigned char* buf=HeapAlloc(GetProcessHeap(),0,BLOCK);
 if(!event||!buf)goto done;
 for(uint64_t off=job->offset;off<job->bytes;off+=(uint64_t)BLOCK*WORKERS){
  OVERLAPPED ov={0};ov.Offset=(DWORD)off;ov.OffsetHigh=(DWORD)(off>>32);ov.hEvent=event;
  DWORD want=(DWORD)min((uint64_t)BLOCK,job->bytes-off),got=0;
  if(!ReadFile(job->file,buf,want,NULL,&ov)&&GetLastError()!=ERROR_IO_PENDING)goto done;
  if(!GetOverlappedResult(job->file,&ov,&got,TRUE)||got!=want)goto done;
  job->sum+=sum32(buf,got);
 }
 job->success=1;
done:
 if(buf)HeapFree(GetProcessHeap(),0,buf);if(event)CloseHandle(event);return 0;
}
static int readFile(const wchar_t* path){
 HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
 if(file==INVALID_HANDLE_VALUE)return 3;
 LARGE_INTEGER length;
 if(GetFileType(file)!=FILE_TYPE_DISK||!GetFileSizeEx(file,&length)||length.QuadPart<0||
    (uint64_t)length.QuadPart>LIMIT||length.QuadPart%4){CloseHandle(file);return 2;}
 uint64_t bytes=length.QuadPart;
 Job jobs[WORKERS]={0};HANDLE threads[WORKERS]={0};
 int count=(int)min((uint64_t)WORKERS,(bytes+BLOCK-1)/BLOCK);
 for(int i=0;i<count;i++){
  jobs[i]=(Job){file,bytes,(uint64_t)i*BLOCK,0,0};
  if(i)threads[i]=CreateThread(NULL,0,reduceBlocks,&jobs[i],0,NULL);
 }
 int64_t sum=0;int ok=1;
 for(int i=0;i<count;i++){
  if(threads[i]){WaitForSingleObject(threads[i],INFINITE);CloseHandle(threads[i]);}
  else reduceBlocks(&jobs[i]);
  sum+=jobs[i].sum;ok&=jobs[i].success;
 }
 CloseHandle(file);
 return ok?report(bytes,sum):3;
}
#endif
int wmain(int argc,wchar_t** argv){
 if(argc==2&&!wcscmp(argv[1],L"--smoke")){
  int32_t sample[]={INT32_MIN,INT32_MAX,-4,17,3};
  return sum32((const unsigned char*)sample,sizeof sample)==15?0:1;
 }
 if(argc!=2){fprintf(stderr,"Expected one input\n");return 2;}
#if NETWORK
 int rc=request(argv[1]);
#else
 int rc=readFile(argv[1]);
#endif
 if(rc)fprintf(stderr,"Input rejected or incomplete (status %d)\n",rc);
 return rc;
}
