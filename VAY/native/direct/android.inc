// Launch the installed Android host, never a script from the project.
static int androidCommand(int argc,wchar_t** argv) {
 const char* usage="vay android doctor | new DIR | build|pack|run|debug SOURCE OUT [-Sdk DIR] [-Jdk DIR] [-Ndk DIR | -Zig EXE] [-Abi ABI] [-Api LEVEL] [-Package ID] [-Serial DEVICE] [-Release -Keystore FILE -Alias NAME]";
 require(argc>=3,usage);
 wstring action=argv[2];
 bool project=action==L"new",doctor=action==L"doctor";
 require(project||doctor||action==L"build"||action==L"pack"||action==L"run"||action==L"debug",usage);
 int first=doctor?3:project?4:5;
 require(argc>=first,usage);
 wchar_t path[32768];
 DWORD len=GetModuleFileNameW(nullptr,path,32768);
 require(len&&len<32768,"Cannot resolve compiler location");
 wstring compiler(path),host=compiler.substr(0,compiler.find_last_of(L"\\/"))+L"\\android";
 if(auto overrideDir=_wgetenv(L"VAY_ANDROID_HOST")){
  host=overrideDir;
  require(host.size()>2&&host[1]==':'&&(host[2]=='\\'||host[2]=='/'),"VAY_ANDROID_HOST must be an absolute drive path");
 }
 wstring script=host+L"\\build.ps1";
 require(GetFileAttributesW(script.c_str())!=INVALID_FILE_ATTRIBUTES,"Install the android directory beside vay.exe or set VAY_ANDROID_HOST");
 len=GetSystemDirectoryW(path,32768);
 require(len&&len<32768,"Cannot resolve Windows system directory");
 wstring shell=wstring(path)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
 vector<wstring> args={shell,L"-NoProfile",L"-NonInteractive",L"-File",script,L"-Action",action,L"-Compiler",compiler};
 if(!doctor){
  if(!project)args.insert(args.end(),{L"-Source",argv[3]});
  args.insert(args.end(),{L"-Out",argv[first-1]});
 }
 for(int i=first;i<argc;++i){
  wstring key=argv[i];
  if(key==L"-Release"){args.push_back(key);continue;}
  require(key==L"-Sdk"||key==L"-Jdk"||key==L"-Ndk"||key==L"-Zig"||key==L"-Abi"||key==L"-Api"||key==L"-Package"||key==L"-Serial"||key==L"-Keystore"||key==L"-Alias"||key==L"-ToolsVersion",usage);
  require(++i<argc,usage);
  args.insert(args.end(),{key,argv[i]});
 }
 vector<const wchar_t*> raw;
 for(auto& arg:args){
  require(!arg.empty()&&arg.find_first_of(L"\"\r\n")==wstring::npos,"Invalid Android argument");
  auto last=arg.find_last_not_of(L'\\');
  arg=L"\""+arg+wstring(arg.size()-1-last,L'\\')+L"\"";
  raw.push_back(arg.c_str());
 }
 raw.push_back(nullptr);
 auto code=_wspawnv(_P_WAIT,shell.c_str(),raw.data());
 require(code!=-1,"Unable to run Windows PowerShell");
 return int(code);
}
