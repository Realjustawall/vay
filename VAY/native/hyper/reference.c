// Same three-slot ABI and failure semantics as form.vay.
static int valid(double x){return x>=-9007199254740991.0 && x<=9007199254740991.0;}
int vay_event_v1(double *v,unsigned n,unsigned row,double input){
    if(!v || n<3)return 1;
    if(row<2){v[row]=input;return 0;}
    if(row!=2)return 6;
    if(!valid(v[0])||!valid(v[1]))return 3;
    double z=v[0]*v[1];
    if(!valid(z))return 5;
    v[2]=z==0?0:z;
    return 0;
}
