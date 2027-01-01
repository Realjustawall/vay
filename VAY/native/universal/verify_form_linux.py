"""Linux: python3 verify_form_linux.py ./form.so"""
import ctypes as c
from pathlib import Path
import sys
m=c.CDLL(str(Path(sys.argv[1]).resolve()))
assert m.vay_slots_v1()==3 and m.vay_rows_v1()==4
v=(c.c_double*3)()
event=m.vay_event_v1
event.argtypes=[c.POINTER(c.c_double),c.c_uint,c.c_uint,c.c_double]
for a in range(-50,51):
    for b in range(-50,51):
        assert not m.vay_init_v1(v,3)
        assert not event(v,3,0,a) and not event(v,3,1,b) and not event(v,3,2,0)
        assert v[2]==a*b
        assert event(v,3,3,0)==6 and v[2]==a*b
print("Linux: 10201 products and 10201 output-row rejection checks passed")
