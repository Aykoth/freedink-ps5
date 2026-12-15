"""Compare decrypted ELF loadable segments, not SELF container metadata."""
import struct

def load_segments(data):
    if data[:6] != b'\x7fELF\x02\x01':
        raise ValueError("Expected little-endian ELF64")
    offset=struct.unpack_from("<Q",data,32)[0]
    size,count=struct.unpack_from("<HH",data,54)
    if size!=56 or not 0<count<=256 or offset+size*count>len(data):
        raise ValueError("Invalid ELF program headers")
    segments=[]
    for i in range(count):
        header=struct.unpack_from("<IIQQQQQQ",data,offset+i*size)
        kind,flags,start,va,pa,length,mem,align=header
        if kind==1:
            if start+length>len(data) or length>mem:
                raise ValueError("Invalid ELF segment")
            segments.append((header,data[start:start+length]))
    if not segments:
        raise ValueError("No loadable segments")
    return segments

def verify(actual,expected):
    if len(actual)!=len(expected) or load_segments(actual)!=load_segments(expected):
        raise IOError("ELF loadable segment verification failed")
