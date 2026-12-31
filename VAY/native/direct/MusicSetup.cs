using System;
using System.IO;
using System.Drawing;
using System.Reflection;
using System.Windows.Forms;
using System.Diagnostics;
using Microsoft.Win32;
class MusicSetup {
 static string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs","VayFy");
 static string exe=Path.Combine(dir,"VayFy.exe");
 static string link=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs),"VayFy.lnk");
 const string uninstallKey=@"Software\Microsoft\Windows\CurrentVersion\Uninstall\VayFy";
 const string classes=@"Software\Classes\";
 static void FileCopy(string path,string resource="Player"){
  using(Stream src=Assembly.GetExecutingAssembly().GetManifestResourceStream(resource))
  using(var dst=new FileStream(path,FileMode.CreateNew,FileAccess.Write))src.CopyTo(dst);
 }
 static void Set(string k,string name,string value){
  using(var key=Registry.CurrentUser.CreateSubKey(k))key.SetValue(name,value);
 }
 static bool openWith=true,shortcut=true,launch=true;
 static bool Welcome(bool remove){
  using(var f=new Form()){
   f.Text=remove?"Remove VayFy":"VayFy Setup";
   f.Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
   f.StartPosition=FormStartPosition.CenterScreen;f.FormBorderStyle=FormBorderStyle.FixedDialog;
   f.MaximizeBox=false;f.MinimizeBox=false;f.ClientSize=new Size(570,390);
   f.BackColor=Color.FromArgb(18,19,20);f.ForeColor=Color.White;
   f.Font=new Font("Segoe UI",10);
   var logo=new PictureBox{Left=32,Top=28,Width=54,Height=54,SizeMode=PictureBoxSizeMode.Zoom,Image=new Icon(f.Icon,64,64).ToBitmap()};
   var heading=new Label{Text=remove?"Remove VayFy":"Welcome to VayFy",Left=30,Top=97,Width=520,Height=48,Font=new Font("Segoe UI",22,FontStyle.Bold)};
   var badge=new Label{Text="VayFy    /    0.2.0 preview 2",Left=100,Top=46,Width=360,ForeColor=Color.FromArgb(50,247,117)};
   var details=new Label{Left=33,Top=152,Width=500,Height=100,ForeColor=Color.Gainsboro,Text=remove?"Remove the player and Open With entries. Your tracks, saved library and listening history stay on this device.":"Listen to local music offline. No account required.\n\nInstall for this Windows user in\n"+dir};
   var options=new CheckedListBox{Left=32,Top=189,Width=500,Height=95,BorderStyle=BorderStyle.None,BackColor=f.BackColor,ForeColor=Color.White,CheckOnClick=true,Visible=false};
   options.Items.Add("Add VayFy to Open With",true);options.Items.Add("Create Start menu shortcut",true);options.Items.Add("Launch after installation",true);
   var cancel=new Button{Text="Cancel",Left=262,Top=318,Width=120,Height=42,FlatStyle=FlatStyle.Flat,DialogResult=DialogResult.Cancel};
   var next=new Button{Text=remove?"Remove":"Continue",Left=395,Top=318,Width=140,Height=42,FlatStyle=FlatStyle.Flat,BackColor=badge.ForeColor,ForeColor=Color.Black};
   next.FlatAppearance.BorderSize=0;
   next.Click+=delegate{
    if(!remove&&!options.Visible){heading.Text="Make it yours";details.Text="Choose how VayFy integrates with Windows.";details.Height=32;options.Visible=true;next.Text="Install";return;}
    openWith=options.GetItemChecked(0);shortcut=options.GetItemChecked(1);launch=options.GetItemChecked(2);
    f.DialogResult=DialogResult.OK;
   };
   f.Controls.AddRange(new Control[]{logo,badge,heading,details,options,cancel,next});
   f.CancelButton=cancel;f.AcceptButton=next;
   return f.ShowDialog()==DialogResult.OK;
  }
 }
 [STAThread]static int Main(string[] args){
  try{
   if(args.Length==2&&args[0]=="--extract"){FileCopy(args[1]);return 0;}
   string setup=Path.Combine(dir,"Uninstall.exe");
   bool remove=args.Length==1&&args[0]=="--remove";
   Application.EnableVisualStyles();if(!Welcome(remove))return 0;
   if(remove){
    if(!File.Exists(setup)||!String.Equals(Application.ExecutablePath,setup,StringComparison.OrdinalIgnoreCase))throw new Exception("Run the installed uninstaller.");
    File.Delete(exe);File.Delete(link);File.Delete(Path.Combine(dir,"covers.webp"));
    foreach(string ext in new[]{".mp3",".wav",".m4a",".ogg",".wma"})using(var k=Registry.CurrentUser.OpenSubKey(classes+ext+@"\OpenWithProgids",true)){if(k!=null)k.DeleteValue("VayFy.Audio",false);}
    foreach(string key in new[]{classes+"VayFy.Audio",classes+@"Applications\VayFy.exe",uninstallKey})Registry.CurrentUser.DeleteSubKeyTree(key,false);
    MessageBox.Show("Removed. The uninstaller and any library data remain in "+dir+".","VayFy");
    return 0;
   }
   Directory.CreateDirectory(dir);
   if(File.Exists(exe))throw new Exception("Uninstall the existing version first.");
   string artwork=Path.Combine(dir,"covers.webp");
   if(File.Exists(artwork))throw new Exception("Move the existing covers.webp out of the install folder first.");
   string notice=Path.Combine(dir,"WEBP-LICENSE.txt");
   if(!File.Exists(notice))FileCopy(notice,"Notice");
   FileCopy(artwork,"Artwork");
   try{FileCopy(exe);}catch{File.Delete(artwork);throw;}
   File.Copy(Application.ExecutablePath,setup,true);
   if(openWith){
   string cmd="\""+exe+"\" \"%1\"";
   Set(classes+@"Applications\VayFy.exe\shell\open\command","",cmd);
   Set(classes+@"Applications\VayFy.exe","FriendlyAppName","VayFy");
   Set(classes+@"VayFy.Audio\shell\open\command","",cmd);
   Set(classes+@"VayFy.Audio","", "VayFy audio");
   foreach(string ext in new[]{".mp3",".wav",".m4a",".ogg",".wma"}){
    Set(classes+@"Applications\VayFy.exe\SupportedTypes",ext,"");
    Set(classes+ext+@"\OpenWithProgids","VayFy.Audio","");
   }
   }
   Set(uninstallKey,"DisplayName","VayFy");Set(uninstallKey,"DisplayIcon",exe);
   Set(uninstallKey,"UninstallString","\""+setup+"\" --remove");
   if(shortcut){
   dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
   dynamic sc=shell.CreateShortcut(link);sc.TargetPath=exe;sc.WorkingDirectory=dir;sc.Save();
   }
   if(launch)Process.Start(exe);return 0;
  }catch(Exception e){MessageBox.Show(e.Message,"VayFy");return 1;}
 }
}
