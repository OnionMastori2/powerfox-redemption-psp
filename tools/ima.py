import ctypes,numpy as np
from paths import WORK
L=ctypes.CDLL(f'{WORK}/imac.so')
def enc(p):
    n=len(p)
    if not n: return b''
    b=ctypes.create_string_buffer((n+503)//504*256+256); a=np.ascontiguousarray(p); k=L.enc(a.ctypes.data_as(ctypes.c_void_p),n,b); return b.raw[:k]
