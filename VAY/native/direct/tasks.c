#define UNICODE
#include <windows.h>
#include <wchar.h>
#include <wctype.h>

typedef struct { WCHAR title[241]; DWORD done; } Task;
typedef struct { DWORD format,count; Task rows[128]; } Tasks;
static Tasks current={1,0};
static HWND input,list;
static HKEY store;
static BOOL blocked;

static BOOL valid(const Tasks *t){
 if(t->format!=1 || t->count>128)return FALSE;
 for(DWORD i=0;i<t->count;i++)
  if(!t->rows[i].title[0] || t->rows[i].title[240] || t->rows[i].done>1)return FALSE;
 return TRUE;
}
static BOOL change(int op,int index,WCHAR *text){
 if(blocked)return FALSE;
 Tasks next=current;
 if(op!=1 && (index<0 || (DWORD)index>=next.count))return FALSE;
 if(op==1 || op==2){
  while(iswspace(*text))text++;
  size_t n=wcslen(text);
  while(n && iswspace(text[n-1]))n--;
  if(!n || n>240)return FALSE;
  if(op==1){
   if(next.count>=128)return FALSE;
   index=next.count++;
  }
  SecureZeroMemory(next.rows[index].title,sizeof(next.rows[index].title));
  memcpy(next.rows[index].title,text,n*sizeof(WCHAR));
 }else if(op==3)next.rows[index].done^=1;
 else if(op==4){
  next.count--;
  memmove(next.rows+index,next.rows+index+1,sizeof(Task)*(next.count-index));
  SecureZeroMemory(next.rows+next.count,sizeof(Task));
 }else return FALSE;
 if(!valid(&next))return FALSE;
 if(store && RegSetValueExW(store,L"Tasks",0,REG_BINARY,(BYTE*)&next,sizeof(next))!=ERROR_SUCCESS)return FALSE;
 current=next;
 return TRUE;
}
static void refresh(int selected){
 SendMessageW(list,LB_RESETCONTENT,0,0);
 for(DWORD i=0;i<current.count;i++){
  WCHAR line[256];
  wcscpy(line,current.rows[i].done?L"[x]  ":L"[ ]  ");
  wcscat(line,current.rows[i].title);
  SendMessageW(list,LB_ADDSTRING,0,(LPARAM)line);
 }
 SendMessageW(list,LB_SETCURSEL,selected,0);
 SetWindowTextW(input,L"");
}
static LRESULT CALLBACK events(HWND window,UINT msg,WPARAM w,LPARAM l){
 if(msg==WM_CREATE){
  input=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|ES_AUTOHSCROLL,12,12,460,30,window,NULL,NULL,NULL);
  SendMessageW(input,EM_SETLIMITTEXT,241,0);
  list=CreateWindowW(L"LISTBOX",L"",WS_CHILD|WS_VISIBLE|WS_BORDER|WS_VSCROLL|LBS_NOTIFY,12,94,460,300,window,(HMENU)5,NULL,NULL);
  const WCHAR *names[]={L"Add",L"Save edit",L"Toggle",L"Remove"};
  for(int i=0;i<4;i++)CreateWindowW(L"BUTTON",names[i],WS_CHILD|WS_VISIBLE,12+116*i,50,110,32,window,(HMENU)(INT_PTR)(i+1),NULL,NULL);
  refresh(-1);
  return 0;
 }
 if(msg==WM_COMMAND){
  int id=LOWORD(w),i=(int)SendMessageW(list,LB_GETCURSEL,0,0);
  if(id==5 && HIWORD(w)==LBN_SELCHANGE && i>=0 && (DWORD)i<current.count)
   SetWindowTextW(input,current.rows[i].title);
  if(id>=1 && id<=4){
   WCHAR text[242];GetWindowTextW(input,text,242);
   if(change(id,i,text))refresh(-1);
   else MessageBoxW(window,L"Check your selection, task title (1–240 characters), list size and storage permissions.",L"Cannot save",MB_ICONWARNING);
  }
  return 0;
 }
 if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
 return DefWindowProcW(window,msg,w,l);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE old,LPSTR cmd,int show){
 if(!strcmp(cmd,"--smoke")){
  if(!change(1,0,L" first ") || wcscmp(current.rows[0].title,L"first") ||
     !change(3,0,NULL) || !change(2,0,L"second") || !current.rows[0].done ||
     !change(4,0,NULL) || current.count || change(1,0,L" "))return 1;
  for(int i=0;i<128;i++)if(!change(1,0,L"x"))return 2;
  if(change(1,0,L"overflow"))return 3;
  blocked=TRUE;
  return change(4,0,NULL)?4:0;
 }
 HANDLE lock=CreateMutexW(NULL,FALSE,L"Local\\VayTaskListV1");
 if(!lock || GetLastError()==ERROR_ALREADY_EXISTS)return 1;
 blocked=RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\VAY\\TaskList",0,NULL,0,KEY_QUERY_VALUE|KEY_SET_VALUE,NULL,&store,NULL)!=ERROR_SUCCESS;
 if(!blocked){
  Tasks saved;DWORD bytes=sizeof(saved),type=0;
  LONG rc=RegQueryValueExW(store,L"Tasks",NULL,&type,(BYTE*)&saved,&bytes);
  if(rc==ERROR_SUCCESS && type==REG_BINARY && bytes==sizeof(saved) && valid(&saved))current=saved;
  else if(rc!=ERROR_FILE_NOT_FOUND)blocked=TRUE;
 }
 if(blocked){MessageBoxW(NULL,L"Cannot read saved tasks. No data was changed.",L"Tasks",MB_ICONERROR);return 1;}
 WNDCLASSW wc={0};wc.lpfnWndProc=events;wc.hInstance=instance;wc.lpszClassName=L"VayTasks";
 wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
 if(!RegisterClassW(&wc))return 1;
 HWND win=CreateWindowW(wc.lpszClassName,L"Tasks",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,506,448,NULL,NULL,instance,NULL);
 if(!win)return 1;
 ShowWindow(win,show);MSG msg;
 while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 RegCloseKey(store);CloseHandle(lock);return 0;
}
