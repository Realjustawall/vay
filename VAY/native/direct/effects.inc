static unsigned *frame;
static int animated,testing;
static struct {Str key;int percent,x,y;} frames[]={/*frames*/{0}};
static int offset(Str animation,int w,int h){
 char key[128];double seconds;
 if(sscanf(animation,"%127s %lfs",key,&seconds)!=2||!(seconds>=0.1&&seconds<=3600))return 0;
 double pos=testing?0:(GetTickCount64()%(int)(seconds*2000))*0.1/seconds;
 if(pos>100)pos=strstr(animation,"alternate")?200-pos:pos-100;
 int a=-1,b=-1;
 for(int i=0;frames[i].key;i++)if(eq(key,frames[i].key)){
  int p=frames[i].percent;
  if(p<=pos&&(a<0||frames[a].percent<p))a=i;
  if(p>=pos&&(b<0||frames[b].percent>p))b=i;
 }
 if(a<0||b<0)return 0;
 animated=1;
 double t=(pos-frames[a].percent)/max(1,frames[b].percent-frames[a].percent);
 double x=frames[a].x*(1-t)+frames[b].x*t,y=frames[a].y*(1-t)+frames[b].y*t;
 return ((int)((y*h+x*w/27)*0.004))%16;
}
static void blend(int x,int y,COLORREF c,int a){
 if(x<0||x>=W||y<0||y>=H)return;
 unsigned *p=frame+y*W+x,v=*p;
 unsigned b=GetRValue(c)*65536+GetGValue(c)*256+GetBValue(c);
 *p=((((v&0xff00ff)*(256-a)+(b&0xff00ff)*a)>>8)&0xff00ff)|
     ((((v&0xff00)*(256-a)+(b&0xff00)*a)>>8)&0xff00);
}
static void halo(int i,int x,int y,int w,int h){
 Str shadow=prop(i,"box-shadow",""),p=strchr(shadow,'#');
 if(!p)return;
 int blur=0;if(sscanf(shadow,"0 0 %d",&blur)!=1||blur<1||blur>300)return;
 COLORREF c=color(p);
 int cx=x+w/2,cy=y+h/2,r=w/2;
 GdiFlush();
 for(int b=max(y-blur,0);b<min(H,y+h+blur);b++)
 for(int a=max(x-blur,0);a<min(W,x+w+blur);a++){
  double dx=a-cx,dy=b-cy,d=dx*dx+dy*dy;
  double u=(d-(double)r*r)/(blur*(2.*r+blur));
  if(u>0&&u<1)blend(a,b,c,92*(1-u)*(1-u));
 }
}
static void overlay(int i,int x,int y,int w,int h,int r){
 if(!i||strlen(n[i].cls)>490)return;
 char after[520];snprintf(after,sizeof after,"%s/after",n[i].cls);
 Str cls=n[i].cls;n[i].cls=after;
 Str s=prop(i,"background",""),border=prop(i,"border","");
 int phase=offset(prop(i,"animation",""),w,h);
 n[i].cls=cls;
 if(!strncmp(s,"repeating-linear-gradient",25)){

  GdiFlush();
  for(int a=max(0,x);a<min(W,x+w);a++)
   for(int b=max(y,0)+((a-x)/27+phase)%16;b<min(H,y+h-5);b+=16)
    blend(a,b,RGB(255,255,255),23);
 }else if(strstr(s,"transparent")&&strchr(s,'#')){
  COLORREF c=color(strchr(s,'#'));GdiFlush();
  for(int b=max(0,y+h/2);b<min(H,y+h);b++){
   int alpha=155*(b-y-h/2)/max(1,h/2);
   for(int a=max(0,x);a<min(W,x+w);a++){
    int dx=min(a-x,x+w-a-1),dy=y+h-b-1;
    if(dx<r&&dy<r&&(r-dx)*(r-dx)+(r-dy)*(r-dy)>r*r)continue;
    blend(a,b,c,alpha);
   }
  }
 }else if(strchr(border,'#')&&w==h){
  int d=w*28/100;HPEN pen=CreatePen(PS_SOLID,1,RGB(239,193,174));
  HGDIOBJ old=SelectObject(dc,pen),brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
  Ellipse(dc,x-d,y-d,x+w+d,y+h+d);SelectObject(dc,brush);SelectObject(dc,old);DeleteObject(pen);
 }
}

