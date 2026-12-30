import struct
def symbols(path):
    data = path.read_bytes()
    shoff = struct.unpack_from('<I',data,32)[0]
    stride,count = struct.unpack_from('<HH',data,46)
    sections = [struct.unpack_from('<10I',data,shoff+i*stride) for i in range(count)]
    result = {}
    for s in sections:
        if s[1] != 2: continue
        namesec = sections[s[6]]
        names = data[namesec[4]:namesec[4]+namesec[5]]
        for off in range(s[4],s[4]+s[5],s[9]):
            name,value,size,info,other,index = struct.unpack_from('<IIIBBH',data,off)
            if index:
                name = names[name:names.index(0,name)].decode()
                result[name] = value
    return result
