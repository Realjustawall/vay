// Console debug host, compiled only for build-debug. Uses the actual event ABI.
static S debugModule(const Compiler& c){
 S code=formModule(c);
 code+="\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n";
 code+="static double slots["+to_string(c.initial.size())+"];\n";
 code+="static const unsigned offsets[]={";
 for(const auto& r:c.program)code+=to_string(r.source)+",";
 return code+R"DBG(};
static void snapshot(int row,int status){
 printf("{\"row\":%d,\"byte\":%d,\"status\":%d,\"slots\":[",row,row<0?-1:(int)offsets[row],status);
 for(unsigned i=0;i<vay_slots_v1();i++)printf("%s%.17g",i?",":"",slots[i]);
 puts("]}");fflush(stdout);
}
int main(void){
 char line[256];
 vay_init_v1(slots,vay_slots_v1());
 snapshot(-1,0);
 while(fgets(line,sizeof line,stdin)){
  if(!strchr(line,'\n'))return 2;
  line[strcspn(line,"\r\n")]=0;
  if(!strcmp(line,"quit"))return 0;
  if(!strcmp(line,"reset")){vay_init_v1(slots,vay_slots_v1());snapshot(-1,0);continue;}
  if(!strcmp(line,"watch")){snapshot(-1,0);continue;}
  char *p,*end;
  long id=strtol(line,&p,10);
  if(p==line||*p!=' '||id<0||(unsigned)id>=vay_rows_v1()){snapshot(-1,6);continue;}
  double input=strtod(p+1,&end);
  if(end==p+1||*end||!in_range(input)){snapshot(id,2);continue;}
  snapshot(id,vay_event_v1(slots,vay_slots_v1(),id,input));
 }
 return ferror(stdin)?1:0;
}
)DBG";
}
