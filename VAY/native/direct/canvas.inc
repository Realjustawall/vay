 bool canvasMode=false,audioEnabled=false;
 S layers,imageFile;
 int cw=0,ch=0,cols=1,rowsArt=1,nesting=0;
 int val(int low,int high){int v=number();require(v>=low&&v<=high,"Canvas value out of range");return v;}
 int arg(int low,int high){expect(',');return val(low,high);}
 void layer(S type,int x,int y,int w,int h,int a=0,int b=0,S color="",S name=""){
  if(!color.empty()){
   require(color.size()==7&&color[0]=='#'&&color.find_first_not_of("0123456789abcdefABCDEF",1)==S::npos,"Use #rrggbb");
  }
  layers+="{"+type+","+to_string(x)+","+to_string(y)+","+to_string(w)+","+to_string(h)+","+to_string(a)+","+to_string(b)+",0xff"+(color.empty()?"ffffff":color.substr(1))+","+escaped(name)+"},\n";
 }
 void canvasOp(S op){
  if(op=="Viewport"){
   require(!nesting,"Viewport must be top level");
   int limit=val(100,8192),w=arg(100,4096),h=arg(100,4096);
   layer("VIEW",limit,0,w,h);return;
  }
  if(op=="Initial"){S key=str();int v=arg(0,9999);layer("INITVAL",0,0,0,0,v,0,"",key);return;}
  if(op=="Audio"){audioEnabled=true;return;}
  if(op=="Atlas"){
   require(imageFile.empty(),"One atlas per canvas");
   imageFile=str();require(imageFile.size()>4&&imageFile.size()<120&&imageFile.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")==S::npos&&imageFile.substr(imageFile.size()-4)==".png","Expected sibling PNG");
   cols=arg(1,32);rowsArt=arg(1,32);return;
  }
  if(op=="When"){S key=str();int state=arg(-1,9999);require(++nesting<=16,"Condition nesting limit");layer("COND",0,0,0,0,state,0,"",key);return;}
  if(op=="End"){require(nesting>0,"Unexpected End");--nesting;layer("FIN",0,0,0,0);return;}
  int x=val(-8192,8192),y=arg(-8192,8192),w=arg(1,8192),h=arg(1,8192);
  if(op=="Rect"||op=="Fade"){
   int r=arg(0,4096);S color=next();int v=0;
   if(op=="Fade"){S bottom=next();require(bottom.size()==7&&bottom[0]=='#'&&bottom.find_first_not_of("0123456789abcdefABCDEF",1)==S::npos,"Invalid gradient");v=stoi(bottom.substr(1),nullptr,16);}
   layer(op=="Rect"?"BOX":"FADE",x,y,w,h,r,v,color);
  }else if(op=="Label"||op=="Glyph"){
   int px=arg(6,256),weight=arg(100,900);S color=next(),name=next();
   if(op=="Glyph")require(name.size()==4&&name.find_first_not_of("0123456789abcdefABCDEF")==S::npos,"Expected icon code");
   layer(op=="Glyph"?"ICONIC":"TEXTUAL",x,y,w,h,px,weight,color,name);
  }else if(op=="Art"){
   require(!imageFile.empty(),"Declare Atlas first");int r=arg(0,4096),id=arg(0,cols*rowsArt-1);
   layer("IMAGECELL",x,y,w,h,r,id);
  }else if(op=="Cycle"){
   S key=next();int delta=arg(-1,1),range=arg(2,10000);require(delta!=0,"Cycle needs a direction");
   layer("TAP",x,y,w,h,delta==1?-1:-2,range,"",key);
  }else if(op=="Tap"||op=="Meter"){
   S key=next();require(!key.empty(),"Missing control name");int v=arg(0,op=="Tap"?9999:100);
   layer(op=="Tap"?"TAP":"METER",x,y,w,h,v,0,"",key);
  }else throw runtime_error("Unknown canvas instruction: "+op);
 }
 S canvasSource(){
  require(!nesting&&!layers.empty(),"Unclosed or empty canvas");
  return S(audioEnabled?"#define AUDIO_V 1\n":"")+"#define WIDTH_V "+to_string(cw)+"\n#define HEIGHT_V "+to_string(ch)+"\n#define COLUMNS_V "+to_string(cols)+"\n#define ROWS_V "+to_string(rowsArt)+"\n"+S(artRuntime)+"\nLayer items[]={\n"+layers+"{DONE}};\n";
 }
 void attach(wstring path,wstring dest){
  if(imageFile.empty())return;
  path=path.substr(0,path.find_last_of(L"\\/")+1)+wstring(imageFile.begin(),imageFile.end());
  DWORD flags=GetFileAttributesW(path.c_str());require(flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),"Missing or invalid atlas");
  FILE* f=_wfopen(path.c_str(),L"rb");require(f,"Cannot read image");
  fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
  if(size<24||size>16777216){fclose(f);throw runtime_error("Invalid image size");}
  vector<unsigned char> data(size);int got=fread(data.data(),1,size,f);fclose(f);
  auto dimension=[&](int p){return (unsigned)data[p]<<24|data[p+1]<<16|data[p+2]<<8|data[p+3];};
  require(got==size&&!memcmp(data.data(),"\x89PNG\r\n\x1a\n",8)&&dimension(16)<=4096&&dimension(20)<=4096,"Expected PNG up to 4096 square");
  if(dest.empty())return;
  HANDLE update=BeginUpdateResourceW(dest.c_str(),FALSE);require(update,"Unable to embed art");
  BOOL ok=UpdateResourceW(update,MAKEINTRESOURCEW(10),MAKEINTRESOURCEW(111),0,data.data(),size);
  if(audioEnabled&&layers.find("\"library\"")!=S::npos){
   const int n=64;
   vector<unsigned char> bitmap(40+n*n*4+n*n/8,0);
   BITMAPINFOHEADER header={};header.biSize=40;header.biWidth=n;header.biHeight=2*n;header.biPlanes=1;header.biBitCount=32;
   memcpy(bitmap.data(),&header,40);
   for(int y=0;y<n;y++)for(int x=0;x<n;x++){
    double dx=x-31.5,dy=y-31.5;
    bool inside=dx*dx+dy*dy<970;
    bool mark=y>15&&y<50&&abs(dx)<(51-y)*0.46+5&&abs(dx)>(39-y)*0.46;
    unsigned color=inside?(mark?0xff0a0a0a:0xff1ed760):0;
    memcpy(bitmap.data()+40+4*((n-1-y)*n+x),&color,4);
   }
   unsigned char group[]={0,0,1,0,1,0,64,64,0,0,1,0,32,0,0,0,0,0,1,0};
   DWORD len=bitmap.size();memcpy(group+14,&len,4);
   ok=ok&&UpdateResourceW(update,MAKEINTRESOURCEW(3),MAKEINTRESOURCEW(1),0,bitmap.data(),len)
    &&UpdateResourceW(update,MAKEINTRESOURCEW(14),MAKEINTRESOURCEW(1),0,group,sizeof(group));
  }
  require(EndUpdateResourceW(update,!ok)&&ok,"Atlas embedding failed");
 }

