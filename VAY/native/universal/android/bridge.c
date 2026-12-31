// Primitive-only JNI ABI. No Java references survive a call.
// Callers serialize restore -> event -> snapshot on the UI thread.
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API __attribute__((visibility("default")))
#endif
#define METHOD(name) Java_dev_vay_form_Core_##name
#define ENV void *env,void *type
static double state[sizeof(values)/sizeof(*values)];
API int METHOD(count)(ENV,int slots){
 return slots?vay_slots_v1():vay_rows_v1();
}
API int METHOD(meta)(ENV,int row,int field){
 if((unsigned)row>=vay_rows_v1())return -1;
 const Row *r=&rows[row];
 if(field==-2)return r->kind;
 if(field==-1)return r->slot;
 if(field<0||field>=512)return -1;
 const unsigned char *p=(const unsigned char *)r->label;
 for(int i=0;i<field;i++)if(!p[i])return -1;
 return p[field]?p[field]:-1;
}
API double METHOD(initial)(ENV,int slot){
 return (unsigned)slot<vay_slots_v1()?values[slot]:0;
}
API void METHOD(restore)(ENV,int slot,double value){
 if((unsigned)slot<vay_slots_v1())state[slot]=value;
}
API double METHOD(read)(ENV,int slot){
 return (unsigned)slot<vay_slots_v1()?state[slot]:0;
}
API int METHOD(event)(ENV,int id,double input){
 return vay_event_v1(state,vay_slots_v1(),id,input);
}
