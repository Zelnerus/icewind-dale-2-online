import struct, re

raw_path = "dplayx_raw.dll"
out_path = "dplayx.dll"

data = bytearray(open(raw_path, "rb").read())
pe = struct.unpack_from("<I", data, 0x3C)[0]
nsec = struct.unpack_from("<H", data, pe + 6)[0]
optsz = struct.unpack_from("<H", data, pe + 20)[0]
optoff = pe + 24
exprva = struct.unpack_from("<I", data, optoff + 96)[0]
secs = [struct.unpack_from("<8sIIII", data, optoff + optsz + i*40) for i in range(nsec)]

def r2o(rva):
    for _, vsz, va, rsz, rp in secs:
        if va <= rva < va + max(vsz, rsz):
            return rp + (rva - va)
    raise ValueError(f"Bad RVA 0x{rva:X}")

eo = r2o(exprva)
chars, ts, maj, minv, name_rva, base, nfuncs, nnames, af_rva, an_rva, ao_rva = struct.unpack_from("<IIHHIIIIIII", data, eo)

def undecorate(nm):
    m = re.match(r"^_([A-Za-z0-9_]+)@\d+$", nm)
    return m.group(1) if m else nm

entries = []
for i in range(nnames):
    nrva = struct.unpack_from("<I", data, r2o(an_rva) + i*4)[0]
    noff = r2o(nrva)
    end = data.find(b"\0", noff)
    raw_nm = data[noff:end].decode("ascii")
    clean_nm = undecorate(raw_nm)
    # Write clean undecorated name in-place (always <= raw_nm length!)
    raw_len = end - noff + 1
    clean_bytes = clean_nm.encode("ascii") + b"\0"
    assert len(clean_bytes) <= raw_len
    data[noff:noff + raw_len] = clean_bytes.ljust(raw_len, b"\0")

    ord_idx = struct.unpack_from("<H", data, r2o(ao_rva) + i*2)[0]
    fn_rva = struct.unpack_from("<I", data, r2o(af_rva) + ord_idx*4)[0]
    entries.append((clean_nm, nrva, fn_rva))

# Official Microsoft dplayx.dll ordinal map (1-based, Base=1):
TARGET_ORDINALS = {
    "DirectPlayCreate": 1,
    "DirectPlayEnumerateA": 2,
    "DirectPlayEnumerateW": 3,
    "DirectPlayLobbyCreateA": 4,
    "DirectPlayLobbyCreateW": 5,
    "DllCanUnloadNow": 6,
    "DllGetClassObject": 7,
    "DllRegisterServer": 8,
    "DirectPlayEnumerate": 9,
    "DllUnregisterServer": 10,
    "gdwDPlaySPRefCount": 11,
}

assert nfuncs == 11 and nnames == 11 and base == 1
assert set(e[0] for e in entries) == set(TARGET_ORDINALS.keys()), f"Got: {[e[0] for e in entries]}"

# Sort entries strictly by clean undecorated name so Win32 binary search on AddressOfNames works!
entries.sort(key=lambda e: e[0])

name_to_fn_rva = {e[0]: e[2] for e in entries}

# Rewrite AddressOfFunctions (indexed by ordinal - 1)
for nm, target_ord in TARGET_ORDINALS.items():
    struct.pack_into("<I", data, r2o(af_rva) + (target_ord - 1)*4, name_to_fn_rva[nm])

# Rewrite sorted AddressOfNames and parallel AddressOfNameOrdinals
for i, (clean_nm, nrva, _) in enumerate(entries):
    struct.pack_into("<I", data, r2o(an_rva) + i*4, nrva)
    struct.pack_into("<H", data, r2o(ao_rva) + i*2, TARGET_ORDINALS[clean_nm] - 1)

open(out_path, "wb").write(data)

print("Verified patched dplayx.dll exports (both by Ordinal and by Name):")
for ord_num in range(1, 12):
    fn_rva = struct.unpack_from("<I", data, r2o(af_rva) + (ord_num - 1)*4)[0]
    matched = [k for k, r in name_to_fn_rva.items() if r == fn_rva]
    print(f"  Ordinal #{ord_num:2d} -> RVA 0x{fn_rva:06X} ({matched[0]})")
