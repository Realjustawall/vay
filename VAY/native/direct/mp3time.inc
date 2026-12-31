// Xing/Info duration uses encoded sample count minus encoder delay and padding.
static ULONGLONG mp3Duration(const Text& path){
 if(_wcsicmp(path.c_str()+path.size()-4,L".mp3"))return 0;
 FILE* f=_wfopen(path.c_str(),L"rb");if(!f)return 0;
 unsigned char buf[2048]={};
 size_t size=fread(buf,1,10,f);
 if(size!=10){fclose(f);return 0;}
 long off=0;
 if(!memcmp(buf,"ID3",3)){
  off=10;for(int j=6;j<10;j++)off+=long(buf[j]&127)<<(7*(9-j));
  if(buf[5]&16)off+=10;
 }
 fseek(f,off,SEEK_SET);size=fread(buf,1,sizeof(buf),f);fclose(f);
 if(size<48||buf[0]!=255||(buf[1]&0xe6)!=0xe2)return 0;
 int ver=(buf[1]>>3)&3,sample=(buf[2]>>2)&3;
 if(ver==1||sample==3)return 0;
 int rates[]={44100,48000,32000};
 int rate=rates[sample]/(ver==3?1:ver==2?2:4);
 bool mono=(buf[3]&192)==192;
 size_t pos=4+(ver==3?(mono?17:32):(mono?9:17));
 if(memcmp(buf+pos,"Xing",4)&&memcmp(buf+pos,"Info",4))return 0;
 auto read32=[&](size_t p){return (unsigned(buf[p])<<24)|(buf[p+1]<<16)|(buf[p+2]<<8)|buf[p+3];};
 unsigned flags=read32(pos+4);if(!(flags&1))return 0;
 ULONGLONG samples=ULONGLONG(read32(pos+8))*(ver==3?1152:576);
 pos+=12+((flags&2)?4:0)+((flags&4)?100:0)+((flags&8)?4:0);
 if(pos+24<=size&&(!memcmp(buf+pos,"LAME",4)||!memcmp(buf+pos,"Lav",3))){
  unsigned cut=(buf[pos+21]<<4)+(buf[pos+22]>>4)+((buf[pos+22]&15)<<8)+buf[pos+23];
  if(samples>cut)samples-=cut;
 }
 return samples>ULONGLONG(rate)*86400*7?0:samples*10000000ULL/rate;
}
