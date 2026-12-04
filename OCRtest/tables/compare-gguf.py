#!/usr/bin/env python3
"""Compare the tensors of two GGUF files: are the weights the same bytes?

Two artifacts of the same model in different containers are functionally the
same when their quantized weights are the same — the same tensors, the same
bytes. The comparison reads the tensor table of both files and compares the
tensor data of the tensors they have in common.

The GGML type table is the one of llama.cpp `b8100`
(`gguf-py/gguf/constants.py`, the same numbers as the `type_traits` table of
`ggml/src/ggml.c`): the type number, the elements of a block and the bytes of
a block.

    python3 compare-gguf.py ours.gguf community.gguf
"""
import struct
import sys

TYPES = {
    "F32": (0, 1, 4),
    "F16": (1, 1, 2),
    "Q4_0": (2, 32, 18),
    "Q4_1": (3, 32, 20),
    "Q5_0": (6, 32, 22),
    "Q5_1": (7, 32, 24),
    "Q8_0": (8, 32, 34),
    "Q8_1": (9, 32, 40),
    "Q2_K": (10, 256, 84),
    "Q3_K": (11, 256, 110),
    "Q4_K": (12, 256, 144),
    "Q5_K": (13, 256, 176),
    "Q6_K": (14, 256, 210),
    "Q8_K": (15, 256, 292),
    "IQ2_XXS": (16, 256, 66),
    "IQ2_XS": (17, 256, 74),
    "IQ3_XXS": (18, 256, 98),
    "IQ1_S": (19, 256, 50),
    "IQ4_NL": (20, 32, 18),
    "IQ3_S": (21, 256, 110),
    "IQ2_S": (22, 256, 82),
    "IQ4_XS": (23, 256, 136),
    "I8": (24, 1, 1),
    "I16": (25, 1, 2),
    "I32": (26, 1, 4),
    "I64": (27, 1, 8),
    "F64": (28, 1, 8),
    "IQ1_M": (29, 256, 56),
    "BF16": (30, 1, 2),
    "TQ1_0": (34, 256, 54),
    "TQ2_0": (35, 256, 66),
    "MXFP4": (39, 32, 17),
}

TYPE_NAMES = {number: name for name, (number, _, _) in TYPES.items()}
BLOCK_BYTES = {number: (block, size) for _, (number, block, size) in TYPES.items()}


def read_header(f):
    magic = f.read(4)
    if magic != b"GGUF":
        raise ValueError(f"not a GGUF file: {magic!r}")
    version, = struct.unpack("<I", f.read(4))
    n_tensors, n_kv = struct.unpack("<QQ", f.read(16))

    def rstr():
        (n,) = struct.unpack("<Q", f.read(8))
        return f.read(n).decode("utf-8", "replace")

    def rval(t):
        if t == 0:
            return struct.unpack("<B", f.read(1))[0]
        if t == 1:
            return struct.unpack("<b", f.read(1))[0]
        if t == 2:
            return struct.unpack("<H", f.read(2))[0]
        if t == 3:
            return struct.unpack("<h", f.read(2))[0]
        if t == 4:
            return struct.unpack("<I", f.read(4))[0]
        if t == 5:
            return struct.unpack("<i", f.read(4))[0]
        if t == 6:
            return struct.unpack("<f", f.read(4))[0]
        if t == 7:
            return bool(f.read(1)[0])
        if t == 8:
            return rstr()
        if t == 9:
            et = struct.unpack("<I", f.read(4))[0]
            n = struct.unpack("<Q", f.read(8))[0]
            return [rval(et) for _ in range(n)]
        if t == 10:
            return struct.unpack("<Q", f.read(8))[0]
        if t == 11:
            return struct.unpack("<q", f.read(8))[0]
        if t == 12:
            return struct.unpack("<d", f.read(8))[0]
        raise ValueError(t)

    kv = {}
    for _ in range(n_kv):
        key = rstr()
        t = struct.unpack("<I", f.read(4))[0]
        kv[key] = rval(t)

    tensors = []
    for _ in range(n_tensors):
        name = rstr()
        n_dims = struct.unpack("<I", f.read(4))[0]
        dims = list(struct.unpack("<%dQ" % n_dims, f.read(8 * n_dims)))
        ttype = struct.unpack("<I", f.read(4))[0]
        offset = struct.unpack("<Q", f.read(8))[0]
        tensors.append({"name": name, "dims": dims, "type": ttype, "offset": offset})

    alignment = kv.get("general.alignment", 32)
    pos = f.tell()
    pos += (-pos) % alignment
    return {"version": version, "kv": kv, "tensors": tensors, "data_start": pos}


def tensor_size(tensor):
    """The size of a tensor's data in bytes."""
    elements = 1
    for dim in tensor["dims"]:
        elements *= dim
    block, size = BLOCK_BYTES[tensor["type"]]
    return elements // block * size


def differing_bytes(left, left_start, right, right_start, size):
    """The bytes that differ between the two ranges of the same length."""
    differing = 0
    left.seek(left_start)
    right.seek(right_start)
    while size > 0:
        span = min(size, 1 << 20)
        left_chunk = left.read(span)
        right_chunk = right.read(span)
        if left_chunk != right_chunk:
            differing += sum(1 for a, b in zip(left_chunk, right_chunk) if a != b)
        size -= span
    return differing


def main():
    left_path, right_path = sys.argv[1], sys.argv[2]
    with open(left_path, "rb") as left, open(right_path, "rb") as right:
        lhead = read_header(left)
        rhead = read_header(right)
        ltypes = {t["name"]: t for t in lhead["tensors"]}
        rtypes = {t["name"]: t for t in rhead["tensors"]}
        common = sorted(set(ltypes) & set(rtypes))
        only_left = sorted(set(ltypes) - set(rtypes))
        only_right = sorted(set(rtypes) - set(ltypes))
        print(f"tensors: {len(ltypes)} vs {len(rtypes)}; common: {len(common)}")
        if only_left:
            print(f"only in the left file: {only_left[:8]}")
        if only_right:
            print(f"only in the right file: {only_right[:8]}")

        same = 0
        compared = 0
        differ = []
        for name in common:
            lt, rt = ltypes[name], rtypes[name]
            if lt["type"] != rt["type"] or lt["dims"] != rt["dims"]:
                differ.append((name, "shape or type"))
                continue
            size = tensor_size(lt)
            compared += size
            if differing_bytes(left, lhead["data_start"] + lt["offset"],
                               right, rhead["data_start"] + rt["offset"], size):
                differ.append((name, "bytes"))
            else:
                same += 1
        print(f"identical tensors: {same} of {len(common)}")
        print(f"bytes compared: {compared}")
        for name, why in differ[:10]:
            print(f"  differs: {name} ({why})")
        print("SAME WEIGHTS" if not differ and len(common) == len(ltypes) == len(rtypes)
              else "DIFFERENT WEIGHTS")


if __name__ == "__main__":
    main()
