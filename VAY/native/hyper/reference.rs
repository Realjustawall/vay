#![no_std]
fn valid(x:f64)->bool {x>=-9007199254740991.0 && x<=9007199254740991.0}
#[no_mangle]
pub unsafe extern "C" fn vay_event_v1(v:*mut f64,n:u32,row:u32,input:f64)->i32 {
    if v.is_null() || n<3 {return 1}
    if row<2 {*v.add(row as usize)=input;return 0}
    if row!=2 {return 6}
    if !valid(*v) || !valid(*v.add(1)) {return 3}
    let z=*v * *v.add(1);
    if !valid(z) {return 5}
    *v.add(2)=if z==0.0 {0.0} else {z};
    0
}
