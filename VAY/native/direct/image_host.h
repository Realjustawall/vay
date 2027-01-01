// VAY appends form data and leaf operations to separate read-only and executable sections.
#define UNICODE
#include <windows.h>
#include <stdint.h>
typedef double (*Operation)(const double *);
static double *values;
static Row *rows;
static void **controls;
static Operation *vay_ops;
static size_t COUNT;
static int load_image(void){
    unsigned char *base=(unsigned char*)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS64 *nt=(IMAGE_NT_HEADERS64*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    unsigned n=nt->FileHeader.NumberOfSections;
    IMAGE_SECTION_HEADER *table=IMAGE_FIRST_SECTION(nt),*data=NULL,*code=NULL;
    for(unsigned i=0;i<n;i++){
        if(!memcmp(table[i].Name,".vayir",6)||!memcmp(table[i].Name,".rdata",6))data=table+i;
        if(!memcmp(table[i].Name,".vayop",6)||!memcmp(table[i].Name,".text",5))code=table+i;
    }
    if(!data||!code||data->Misc.VirtualSize<4||code->Misc.VirtualSize<4)return 0;
    const unsigned char *end=base+data->VirtualAddress+data->Misc.VirtualSize-4;
    unsigned char *code_end=base+code->VirtualAddress+code->Misc.VirtualSize-4;
    uint32_t ir_len,op_len;
    memcpy(&ir_len,end,4);memcpy(&op_len,code_end,4);
    if(ir_len>data->Misc.VirtualSize-4||op_len>code->Misc.VirtualSize-4)return 0;
    const unsigned char *p=end-ir_len;
    if(end-p<8)return 0;
    uint32_t slots,number;
    memcpy(&slots,p,4);memcpy(&number,p+4,4);p+=8;
    if(!number||number>4096||!slots||slots>4096||end-p<slots*8)return 0;
    COUNT=number;
    values=malloc(slots*8);rows=calloc(number,sizeof(Row));
    controls=calloc(number,sizeof(void*));vay_ops=calloc(number,sizeof(Operation));
    if(!values||!rows||!controls||!vay_ops)return 0;
    memcpy(values,p,slots*8);p+=slots*8;
    for(unsigned i=0;i<number;i++){
        int32_t r[6];
        if(end-p<sizeof(r))return 0;
        memcpy(r,p,sizeof r);p+=sizeof r;
        const unsigned char *q=memchr(p,0,end-p);
        if(!q||r[0]<0||r[0]>VAY_CALC||(unsigned)r[1]>=slots)return 0;
        rows[i]=(Row){r[0],(const char*)p,r[1],r[2],r[3],r[4]};
        if(r[0]==VAY_CALC){
            if((unsigned)r[2]>=slots||(unsigned)r[3]>=slots||r[5]<0||
               (unsigned)r[5]+17>op_len)return 0;
            vay_ops[i]=(Operation)(code_end-op_len+r[5]);
        }
        p=q+1;
    }
    return p==end;
}
