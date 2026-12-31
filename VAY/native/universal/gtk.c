// GTK 3 opaque ABI. Linked using the target sysroot, no browser or external host.
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
typedef void *Widget;
typedef void (*Callback)(void);
extern int gtk_init_check(int*,char***);
extern Widget gtk_window_new(int),gtk_box_new(int,int),gtk_label_new(const char*),gtk_entry_new(void);
extern Widget gtk_scrolled_window_new(void*,void*),gtk_button_new_with_label(const char*);
extern void gtk_window_set_title(Widget,const char*),gtk_window_set_default_size(Widget,int,int);
extern void gtk_container_add(Widget,Widget),gtk_container_set_border_width(Widget,unsigned);
extern void gtk_box_pack_start(Widget,Widget,int,int,unsigned);
extern void gtk_entry_set_text(Widget,const char*),gtk_label_set_text(Widget,const char*);
extern const char *gtk_entry_get_text(Widget),*gtk_label_get_text(Widget);
extern void gtk_widget_show_all(Widget),gtk_widget_destroy(Widget),gtk_button_clicked(Widget);
extern void gtk_main(void),gtk_main_quit(void);
extern unsigned long g_signal_connect_data(Widget,const char*,Callback,void*,void*,int);
extern unsigned g_idle_add(int(*)(void*),void*);
extern void gtk_style_context_add_class(Widget,const char*);
extern Widget gtk_widget_get_style_context(Widget);
extern double g_ascii_strtod(const char*,char**);
extern char *g_ascii_formatd(char*,int,const char*,double);

extern void gtk_label_set_mnemonic_widget(Widget,Widget),gtk_label_set_selectable(Widget,int);
extern void gtk_editable_select_region(Widget,int,int),gtk_editable_copy_clipboard(Widget);
extern Widget gtk_clipboard_get(void*);
extern char *gtk_clipboard_wait_for_text(Widget);
extern void g_free(void*);
// GDK_SELECTION_CLIPBOARD is the predefined GDK atom 69.
static int clipboard_test(Widget entry){
 gtk_editable_select_region(entry,0,-1);
 gtk_editable_copy_clipboard(entry);
 char *copy=gtk_clipboard_wait_for_text(gtk_clipboard_get((void*)69));
 int ok=copy&&!strcmp(copy,gtk_entry_get_text(entry));
 g_free(copy);
 return ok;
}
#define COUNT (sizeof(rows)/sizeof(rows[0]))
static Widget controls[COUNT],status,window;
static int syncing,testing,failed;
static void format(char *buf,double v){
 for(int precision=1;precision<=17;++precision){
  char fmt[20];snprintf(fmt,sizeof fmt,"%%.%dg",precision);
  g_ascii_formatd(buf,64,fmt,v);
  if(g_ascii_strtod(buf,NULL)==v)break;
 }
}
static void refresh(int changed){
 syncing=1;
 for(unsigned i=0;i<COUNT;++i){
  const Row *r=&rows[i];
  if(r->slot!=changed||(r->kind!=2&&r->kind!=3))continue;
  char buf[64];
  if(isfinite(values[changed]))format(buf,values[changed]);else strcpy(buf,"—");
  if(r->kind==3)gtk_label_set_text(controls[i],buf);
  else gtk_entry_set_text(controls[i],buf);
 }
 syncing=0;
}
static void action(Widget sender,void *data){
 if(syncing)return;
 const Row *r=data;
 unsigned id=r-rows;
 double input=0;
 if(r->kind==2){
  const char *s=gtk_entry_get_text(sender);
  char *end;input=g_ascii_strtod(s,&end);
  if(s==end||*end||!isfinite(input))input=NAN;
 }
 int code=vay_event_v1(values,vay_slots_v1(),id,input);
 static const char *errors[]={"","Invalid storage.","Enter a valid number.","Enter two valid numbers.",
 "Cannot divide by zero.","Number exceeds the supported range.","Invalid event."};
 gtk_label_set_text(status,errors[code]);
 if(code)return;
 if(r->kind==2){
  for(unsigned i=0;i<COUNT;i++)if(rows[i].kind==3&&rows[i].slot==r->slot){
   char text[64];
   if(isfinite(input))format(text,input);else strcpy(text,"—");
   gtk_label_set_text(controls[i],text);
  }
 }else refresh(r->slot);
}
static void quit(Widget sender,void *data){gtk_main_quit();}
static int exercise(void *unused){
 int n=0;
 for(unsigned i=0;i<COUNT;i++)if(rows[i].kind==2){
  gtk_entry_set_text(controls[i],n++?"3":"15");
  if(!clipboard_test(controls[i]))failed=1;
 }
 for(unsigned i=0;i<COUNT;i++)if(rows[i].kind>=4){
  gtk_button_clicked(controls[i]);
  printf("event %u",i);
  for(unsigned j=0;j<COUNT;j++)if(rows[j].kind==3)printf(" %s",gtk_label_get_text(controls[j]));
  printf(" [%s]\n",gtk_label_get_text(status));
 }
 gtk_widget_destroy(window);return 0;
}
int main(int argc,char **argv){
 testing=argc==2&&!strcmp(argv[1],"--ui-test");
 if(!gtk_init_check(&argc,&argv)){fprintf(stderr,"No GTK display available\n");return 3;}
 window=gtk_window_new(0);
 gtk_window_set_default_size(window,480,520);gtk_window_set_title(window,"VAY");
 Widget scroll=gtk_scrolled_window_new(NULL,NULL),box=gtk_box_new(1,10);
 gtk_container_add(window,scroll);gtk_container_add(scroll,box);
 gtk_container_set_border_width(box,24);
 status=gtk_label_new("");
 for(unsigned i=0;i<COUNT;i++){
  const Row *r=&rows[i];
  Widget line=gtk_box_new(0,12);
  gtk_box_pack_start(box,line,0,0,0);
  Widget label=NULL;
  if(r->kind<=3){
   label=gtk_label_new(r->label);
   gtk_box_pack_start(line,label,0,0,0);
   if(r->kind==1)gtk_window_set_title(window,r->label);
   if(r->kind<2)continue;
  }
  Widget w=controls[i]=r->kind==2?gtk_entry_new():r->kind==3?gtk_label_new(""):gtk_button_new_with_label(r->label);
  if(label)gtk_label_set_mnemonic_widget(label,w);
  if(r->kind==3)gtk_label_set_selectable(w,1);
  gtk_box_pack_start(line,w,1,1,0);
  if(r->kind!=3)g_signal_connect_data(w,r->kind==2?"changed":"clicked",(Callback)action,(void*)r,NULL,0);
  if(r->kind==6)gtk_style_context_add_class(gtk_widget_get_style_context(w),"suggested-action");
 }
 gtk_box_pack_start(box,status,0,0,0);
 for(unsigned i=0;i<vay_slots_v1();i++)refresh(i);
 g_signal_connect_data(window,"destroy",(Callback)quit,NULL,NULL,0);
 gtk_widget_show_all(window);
 if(testing)g_idle_add(exercise,NULL);
 gtk_main();return failed?4:0;
}
