"""Link the virtual ps_3_0 register file to the client's 32 float4 slots."""
import struct

# Logical c80..85 is uploaded directly by the SDK. The other rows are staged.
AMBIENT = tuple(range(80,86))
# Preserve PSREG_FOG_PARAMS, PSREG_LINEAR_FOG_COLOR, PSREG_LIGHT_SCALE and c31.
SLOTS = (*range(6,12), *range(13,29))
ALLOWED = set(range(6)) | set(SLOTS)
LIVE = (64,69,70,71,86,87,88,89,90,119,36,41,46,47,49,52,53,55,144)
PRIORITY = (65,66,67,72,73,112,91,92,103,104,105,107,95,68,93,102,75,79,32,33,51,44,34,39)
DEF, COMMENT, END = 81, 65534, 65535

def decode(code):
    """Walk SM3 instruction lengths. Never treat DEF values or comment bytes as operands."""
    w=struct.unpack('<%dI'%(len(code)//4),code)
    if w[0]!=0xffff0300 or w[-1]!=END:
        raise ValueError("Expected ps_3_0")
    pos=1
    while pos<len(w)-1:
        op=w[pos]&65535
        n=(w[pos]>>16)&32767 if op==COMMENT else (w[pos]>>24)&15
        if pos+n>=len(w)-1 or op==END:
            raise ValueError("Bad SM3 instruction length")
        yield op,w[pos:pos+n+1]
        pos+=n+1

def constant(v):
    # D3DSPR_CONST, with the register type split over bits 28..30 and 11..12.
    return (v & 0xf0001800)==0xa0000000

def inspect(code):
    bindings=set()
    literals={}
    instructions=[]
    for op,t in decode(code):
        if op==COMMENT:
            continue # CTAB refers to pre-link registers
        if op==DEF:
            literals[t[1]&2047]=t[2:]
            continue
        if op in (47,48): # defb, defi
            instructions.append((t,()))
            continue
        indices=[]
        for k,x in enumerate(t[1:],1):
            if constant(x):
                if x & (1<<13):
                    raise ValueError("Relative constants cannot be compacted")
                indices.append(k)
                bindings.add(x&2047)
        instructions.append((t,indices))
    return bindings-literals.keys(),literals,instructions

def link(parsed, dynamic, frozen):
    used,literals,ops=parsed
    registers={r:i for i,r in enumerate(AMBIENT)}
    registers.update(zip(dynamic,SLOTS))
    if len(dynamic)>len(SLOTS) or len(registers)!=6+len(dynamic) or used-registers.keys()!=frozen.keys():
        raise ValueError("Incomplete PS32 plan")
    words=[0xffff0300]
    for index,(r,values) in enumerate(sorted({**literals,**frozen}.items()),32):
        if index>=224 or r in registers and r in used:
            raise ValueError("Overlapping constant registers")
        registers[r]=index
        words.extend([0x05000051,0xa00f0000|index,*values])
    for t,indices in ops:
        a=list(t)
        for k in indices:
            a[k]=(a[k]&~2047)|registers[a[k]&2047]
        words.extend(a)
    words.append(END)
    code=struct.pack('<%dI'%len(words),*words)
    if inspect(code)[0]!=set(SLOTS[:len(dynamic)])|{i for i,r in enumerate(AMBIENT) if r in used}:
        raise ValueError("Temporary constant escaped PS32")
    return code


# Keep the v1 coverage base and bump+MatCap layouts stable. These programs
# prioritize per-pass masks, transforms and coverage controls over color rows.
COVERAGE_PRIORITY = {
    511: (143, 145, 146),
    514: (57, 58, 59, 60, 68, 75, 79, 112, 129, 143, 145, 147),
}


def live_rows(index, used, *, pixel=False):
    """One deterministic upload layout per logical program, independent of VMTs."""
    used = used.difference(AMBIENT)
    live = used.intersection((*LIVE, 61, 62, 63) if pixel else LIVE)
    if len(live) > len(SLOTS):
        raise ValueError("Animated row budget exceeded")
    for row in (*COVERAGE_PRIORITY.get(index, ()), *PRIORITY, *sorted(used)):
        if len(live) == len(SLOTS):
            break
        if row in used:
            live.add(row)
    return sorted(live)


def specialize(index, parsed, rows=None):
    live = live_rows(index, parsed[0])
    fixed = parsed[0].difference(AMBIENT, live)
    if rows is None and fixed:
        raise ValueError(f"Shared program {index} requires material constants")
    return link(parsed, live, {r: rows[r] for r in fixed})
