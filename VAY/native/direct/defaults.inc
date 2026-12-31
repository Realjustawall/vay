// Semantic roles are compiled only for auto roots. Explicit design systems retain their ABI.
bool defaults=false;
int density=0;
void installDefaults(S mode){
 defaults=true;
 density=mode=="auto-compact"?-1:mode=="auto-spacious"?1:0;
 view("theme","light","-","paper=#F5F6FA;panel=#FFFFFF;ink=#191D2C;muted=#596176;accent=#5145CD;onAccent=#FFFFFF;edge=#DFE2EB;track=#E9EAF3;subtle=#EEEDFF;link=#4738B8;success=#126B50;warning=#905209;danger=#AF293E;focus=#5548D2;disabled=#656B7C;shadow=#101528");
 view("theme","dark","light","paper=#101117;panel=#1C1E27;ink=#F6F7FC;muted=#B3BACD;accent=#B9B2FF;onAccent=#211852;edge=#363A49;track=#353749;subtle=#302E50;link=#C8C2FF;success=#6EDDB2;warning=#FFCC87;danger=#FF94A9;focus=#C4BEFF;disabled=#ABB2C5");
 auto role=[&](S name,S bg,S fg,int size,int r,int pad,int gap,S stroke="-"){
  int adjust=density*(pad>=20?6:pad>=8?2:0);
  view("style",name,bg,fg+";"+to_string(size)+";"+to_string(r)+";"+to_string(pad+adjust)+";"+to_string(gap?gap+2*density:0)+";-;"+stroke+";"+(stroke=="-"?"0":"1")+";255;160");
 };
 role("page","paper","ink",16,0,40,16);
 role("card","panel","ink",16,16,24,14,"edge");
 role("dialog","panel","ink",16,18,28,18,"edge");
 role("group","-","ink",16,0,0,12);
 role("columns","-","ink",16,0,0,20);
 role("title","-","ink",34,0,0,0);
 role("heading","-","ink",20,0,0,0);
 role("body","-","ink",16,0,0,0);
 role("muted","-","muted",15,0,0,0);
 role("caption","-","muted",13,0,0,0);
 role("primary","accent","onAccent",15,10,11,0);
 role("secondary","panel","ink",15,10,11,0,"edge");
 role("quiet","-","link",15,10,11,0);
 role("field","panel","ink",16,10,12,0,"edge");
 role("progress","track","accent",9,5,0,0);
 role("list","panel","ink",15,12,16,10,"edge");
 role("badge","subtle","link",13,9,8,0);
 for(S name:{"success","warning","danger"})role(name,"-",name,15,0,0,0);
}
S defaultStyle(S kind){
 if(kind=="define")return "card";
 if(kind=="label")return "body";
 if(kind=="button")return "primary";
 if(kind=="meter")return "progress";
 if(kind=="each")return "list";
 if(kind=="grid")return "columns";
 if(kind=="overlay")return "dialog";
 if(kind=="edit")return "field";
 return "group";
}
