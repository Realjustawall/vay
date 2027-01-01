typedef int (*Event)(double*,unsigned,unsigned,double);
double batch(Event fn,unsigned iterations){
    double v[3]={0},total=0;
    for(unsigned i=0;i<iterations;i++){
        if(fn(v,3,0,i&255)||fn(v,3,1,(i>>8)&255)||fn(v,3,2,0))return -1;
        total+=v[2];
    }
    return total;
}
