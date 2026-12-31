static Graphics* g;
static Color rgb(int c,int a=255){return Color(a,c>>16,(c>>8)&255,c&255);}
static void box(int x,int y,int w,int h,int r,int c){
 if(w<=0||h<=0)return;
 SolidBrush b(rgb(c));int d=min(2*r,min(w,h));
 if(!d){g->FillRectangle(&b,x,y,w,h);return;}
 GraphicsPath p;
 p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
 p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();g->FillPath(&b,&p);
}
static void text(const wchar_t*s,int x,int y,int w,int h,int size,int c,bool bold=false,int align=0){
 if(w<1||y+h<0||y>H)return;
 Font f(L"Segoe UI",float(size),bold?FontStyleBold:FontStyleRegular,UnitPixel);
 SolidBrush b(rgb(c));StringFormat fmt;
 fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);
 fmt.SetAlignment(StringAlignment(align));fmt.SetLineAlignment(StringAlignmentCenter);
 g->DrawString(s,-1,&f,RectF(float(x),float(y),float(w),float(h)),&fmt,&b);
}
