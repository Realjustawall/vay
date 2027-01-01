/* Shell selection and preview. Never execute selected files. */

static char selectedPath[N][1024];
static HRESULT browseLocal(HWND owner,int i,int probe){
 HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
 if(FAILED(init))return init;
 IFileOpenDialog *dialog=NULL;
 HRESULT hr=CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dialog);
 if(SUCCEEDED(hr)){
  FILEOPENDIALOGOPTIONS options;
  hr=dialog->lpVtbl->GetOptions(dialog,&options);
  if(SUCCEEDED(hr))hr=dialog->lpVtbl->SetOptions(dialog,options|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_DONTADDTORECENT|FOS_FORCEPREVIEWPANEON|FOS_NOCHANGEDIR);
  if(SUCCEEDED(hr))hr=dialog->lpVtbl->SetOkButtonLabel(dialog,L"Inspect");
  if(SUCCEEDED(hr)&&!probe){
   hr=dialog->lpVtbl->Show(dialog,owner);
   IShellItem *item=NULL;
   if(SUCCEEDED(hr))hr=dialog->lpVtbl->GetResult(dialog,&item);
   if(SUCCEEDED(hr)){
    PWSTR path=NULL;
    hr=item->lpVtbl->GetDisplayName(item,SIGDN_FILESYSPATH,&path);
    if(SUCCEEDED(hr)){
     WIN32_FILE_ATTRIBUTE_DATA a;
     if(GetFileAttributesExW(path,GetFileExInfoStandard,&a)){
      FILETIME local;SYSTEMTIME time={0};
      if(FileTimeToLocalFileTime(&a.ftLastWriteTime,&local))FileTimeToSystemTime(&local,&time);
      ULARGE_INTEGER size;size.LowPart=a.nFileSizeLow;size.HighPart=a.nFileSizeHigh;
      WCHAR details[512];
      swprintf(details,512,L"%llu bytes   |   %04d-%02d-%02d %02d:%02d",size.QuadPart,time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute);
      if(!WideCharToMultiByte(CP_UTF8,0,path,-1,selectedPath[i],1024,NULL,NULL))
       strcpy(selectedPath[i],"File selected");
      n[i].value=selectedPath[i];
      MessageBoxW(owner,path,details,MB_OK|MB_ICONINFORMATION);
      InvalidateRect(owner,NULL,FALSE);
     }else hr=HRESULT_FROM_WIN32(GetLastError());
     CoTaskMemFree(path);
    }
    item->lpVtbl->Release(item);
   }
  }
  dialog->lpVtbl->Release(dialog);
 }
 CoUninitialize();
 return hr;
}
static void inspectFile(HWND owner,int i){
 HRESULT hr=browseLocal(owner,i,0);
 if(FAILED(hr)&&hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED))
  MessageBoxW(owner,L"Unable to inspect the selected file.",L"File details",MB_ICONWARNING);
}
