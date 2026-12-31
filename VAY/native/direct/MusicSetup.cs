using System;
using System.IO;
using System.Reflection;
using System.Windows.Forms;
using System.Diagnostics;
using Microsoft.Win32;
class MusicSetup {
 static string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs","VAY Music");
 static string exe=Path.Combine(dir,"VayMusic.exe");
 static string link=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs),"VAY Music.lnk");
 const string uninstallKey=@"Software\Microsoft\Windows\CurrentVersion\Uninstall\VayMusic";
 const string classes=@"Software\Classes\";
 static void FileCopy(string path){
  using(Stream src=Assembly.GetExecutingAssembly().GetManifestResourceStream("Player"))
  using(var dst=new FileStream(path,FileMode.CreateNew,FileAccess.Write))src.CopyTo(dst);
 }
 static void Set(string k,string name,string value){
  using(var key=Registry.CurrentUser.CreateSubKey(k))key.SetValue(name,value);
 }
 [STAThread]static int Main(string[] args){
  try{
   if(args.Length==2&&args[0]=="--extract"){FileCopy(args[1]);return 0;}
   string setup=Path.Combine(dir,"Uninstall.exe");
   bool remove=args.Length==1&&args[0]=="--remove";
   if(MessageBox.Show(remove?"Remove VAY Music and its Open With entries? Library and history files will be kept.":"Install VAY Music for this user and add it to Open With for MP3 and WAV?\n\n"+dir,"VAY Music",MessageBoxButtons.YesNo)!=DialogResult.Yes)return 0;
   if(remove){
    if(!File.Exists(setup)||!String.Equals(Application.ExecutablePath,setup,StringComparison.OrdinalIgnoreCase))throw new Exception("Run the installed uninstaller.");
    File.Delete(exe);File.Delete(link);
    foreach(string ext in new[]{".mp3",".wav"})using(var k=Registry.CurrentUser.OpenSubKey(classes+ext+@"\OpenWithProgids",true)){if(k!=null)k.DeleteValue("VayMusic.Audio",false);}
    foreach(string key in new[]{classes+"VayMusic.Audio",classes+@"Applications\VayMusic.exe",uninstallKey})Registry.CurrentUser.DeleteSubKeyTree(key,false);
    MessageBox.Show("Removed. The uninstaller and any library data remain in "+dir+".","VAY Music");
    return 0;
   }
   Directory.CreateDirectory(dir);
   if(File.Exists(exe))throw new Exception("Uninstall the existing version first.");
   FileCopy(exe);File.Copy(Application.ExecutablePath,setup,true);
   string cmd="\""+exe+"\" \"%1\"";
   Set(classes+@"Applications\VayMusic.exe\shell\open\command","",cmd);
   Set(classes+@"Applications\VayMusic.exe","FriendlyAppName","VAY Music");
   Set(classes+@"VayMusic.Audio\shell\open\command","",cmd);
   Set(classes+@"VayMusic.Audio","", "VAY Music audio");
   foreach(string ext in new[]{".mp3",".wav"}){
    Set(classes+@"Applications\VayMusic.exe\SupportedTypes",ext,"");
    Set(classes+ext+@"\OpenWithProgids","VayMusic.Audio","");
   }
   Set(uninstallKey,"DisplayName","VAY Music");Set(uninstallKey,"DisplayIcon",exe);
   Set(uninstallKey,"UninstallString","\""+setup+"\" --remove");
   dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
   dynamic sc=shell.CreateShortcut(link);sc.TargetPath=exe;sc.WorkingDirectory=dir;sc.Save();
   Process.Start(exe);return 0;
  }catch(Exception e){MessageBox.Show(e.Message,"VAY Music");return 1;}
 }
}
