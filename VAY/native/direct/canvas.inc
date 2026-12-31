 bool webp=false,hasLibrary=false,canvasMode=false,audioEnabled=false;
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
   imageFile=str();webp=imageFile.size()>5&&imageFile.substr(imageFile.size()-5)==".webp";require(imageFile.size()>4&&imageFile.size()<120&&imageFile.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")==S::npos&&(webp||imageFile.substr(imageFile.size()-4)==".png"),"Expected sibling PNG or lossless WebP");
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
   if(op=="Tap"&&key=="library")hasLibrary=true;
   layer(op=="Tap"?"TAP":"METER",x,y,w,h,v,0,"",key);
  }else throw runtime_error("Unknown canvas instruction: "+op);
 }
 bool externalAtlas(){return webp&&GetEnvironmentVariableW(L"VAY_EXTERNAL_ATLAS",NULL,0)>0;}
 S canvasSource(){
  require(!nesting&&!layers.empty(),"Unclosed or empty canvas");
  return (externalAtlas()?S("#define ATLAS_NAME L\"")+imageFile+"\"\n":S())+S(webp?"#define WEBP_V 1\n":"")+S(audioEnabled?"#define AUDIO_V 1\n":"")+"#define WIDTH_V "+to_string(cw)+"\n#define HEIGHT_V "+to_string(ch)+"\n#define COLUMNS_V "+to_string(cols)+"\n#define ROWS_V "+to_string(rowsArt)+"\n"+S(artRuntime)+"\nLayer items[]={\n"+layers+"{DONE}};\n";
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
  if(webp){
   unsigned dims=data[21]|(unsigned(data[22])<<8)|(unsigned(data[23])<<16);
   require(got==size&&size>=25&&!memcmp(data.data(),"RIFF",4)&&!memcmp(data.data()+8,"WEBPVP8L",8)&&data[20]==47&&(dims&16383)<4096&&((dims>>14)|(unsigned(data[24]&15)<<10))<4096,"Expected lossless WebP up to 4096 square");
  }else require(got==size&&!memcmp(data.data(),"\x89PNG\r\n\x1a\n",8)&&dimension(16)<=4096&&dimension(20)<=4096,"Expected PNG up to 4096 square");
  if(dest.empty())return;
  HANDLE update=BeginUpdateResourceW(dest.c_str(),FALSE);require(update,"Unable to embed art");
  BOOL ok=externalAtlas()||UpdateResourceW(update,MAKEINTRESOURCEW(10),MAKEINTRESOURCEW(111),0,data.data(),size);
  if(audioEnabled&&hasLibrary){
   const int sizes[]={16,20,24,32,40,48,64,128,256};
   unsigned char group[6+14*9]={0,0,1,0,9,0};
   for(int id=1;id<=9;id++){
    int n=sizes[id-1],stride=((n+31)/32)*4;
    vector<unsigned char> bitmap(40+n*n*4+stride*n,0);
    BITMAPINFOHEADER header={};header.biSize=40;header.biWidth=n;header.biHeight=2*n;header.biPlanes=1;header.biBitCount=32;
    memcpy(bitmap.data(),&header,40);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
     int alpha=0,green=0;
     for(int a=0;a<4;a++)for(int b=0;b<4;b++){
      double u=(x+(a+.5)/4)*100/n,v=(y+(b+.5)/4)*100/n;
      double dx=max(0.,abs(u-50)-24),dy=max(0.,abs(v-50)-24);
      if(dx*dx+dy*dy>625)continue;
      alpha++;
      double t=u+(v-28)*.58;
      if(v>=28&&v<78&&((u>=9+.49*(v-28)&&u<=61-.55*(v-28)&&(v>=48||u<=25+.52*(v-28)||u>=46-.53*(v-28)))||
        (t>=67&&t<=(v<40?92:v>=47&&v<58?88:77))))green++;
     }
     int k=40+4*((n-1-y)*n+x);
     if(alpha){
      bitmap[k]=17+100*green/alpha;bitmap[k+1]=16+231*green/alpha;
      bitmap[k+2]=12+38*green/alpha;bitmap[k+3]=(255*alpha+8)/16;
     }else bitmap[40+4*n*n+(n-1-y)*stride+x/8]|=128>>(x%8);
    }
    auto entry=group+6+14*(id-1);entry[0]=entry[1]=(unsigned char)n;entry[4]=1;entry[6]=32;entry[12]=id;
    DWORD len=bitmap.size();memcpy(entry+8,&len,4);
    ok=ok&&UpdateResourceW(update,MAKEINTRESOURCEW(3),MAKEINTRESOURCEW(id),0,bitmap.data(),len);
   }
   ok=ok&&UpdateResourceW(update,MAKEINTRESOURCEW(14),MAKEINTRESOURCEW(1),0,group,sizeof(group));
  }
  require(EndUpdateResourceW(update,!ok)&&ok,"Atlas embedding failed");
 }

