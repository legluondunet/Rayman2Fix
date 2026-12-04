#!/usr/bin/env python3
"""Offline RGB565 calibration using a local retail vignette.cnt and Log=1 logs.

No game changes, external dependencies or artwork output. This is diagnostic
only: a good fit on the small patches is not authorization for runtime recovery.
Usage: python tools/gameframe/calibrate_loading_art.py DATA/vignette.cnt runtime.log [runtime2.log]
"""
import argparse
import itertools
import re
import struct
from pathlib import Path

W, H, FW, FH = 640, 480, 1024, 768
PATCH = re.compile(r"LOADING-CALIBRATION: name=(\S+) x=(\d+) y=(\d+) w=8 h=8 words565=([0-9a-fA-F]{256})(?![0-9a-fA-F])")


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def read_patches(paths):
    result = {}
    for path in paths:
        for line in Path(path).read_text(encoding="utf-8-sig", errors="replace").splitlines():
            match = PATCH.search(line)
            if not match:
                continue
            name, x, y, words = match.groups()
            x, y = int(x), int(y)
            if x + 8 > FW or y + 8 > FH:
                raise ValueError("calibration patch outside frame")
            # Deduplicate identical patches, even across sessions.
            result.setdefault(name.lower(), set()).add((x, y, words.lower()))
    return result


def decode_gf(data):
    if len(data) < 14 or struct.unpack_from("<III", data) != (888, W, H) or data[12] != 3:
        raise ValueError("unsupported GF header")
    marker, pos = data[13], 14
    planes = []
    for _ in range(3):
        plane = bytearray()
        while len(plane) < W * H:
            value = data[pos]
            pos += 1
            count = 1
            if value == marker:
                value, count = data[pos:pos+2]
                pos += 2
            if not count or len(plane) + count > W * H:
                raise ValueError("invalid GF run")
            plane.extend(bytes([value]) * count)
        planes.append(plane)
    if pos != len(data):
        raise ValueError("trailing GF bytes")
    return planes[::-1]  # RGB


def archive_images(path, wanted):
    path = Path(path)
    if path.stat().st_size > 64 * 1024 * 1024:
        raise ValueError("archive exceeds size limit")
    data = path.read_bytes()
    if len(data) < 12 or u32(data, 0) != 0 or data[8] != 1:
        raise ValueError("unsupported CNT header")
    n, key, pos = u32(data, 4), data[10], 12
    if not 1 <= n <= 128:
        raise ValueError("invalid CNT entry count")
    entries = []
    for _ in range(n):
        sentinel, size = struct.unpack_from("<II", data, pos)
        pos += 8
        if sentinel != 0xffffffff or not 4 <= size <= 128:
            raise ValueError("invalid CNT entry")
        name = bytes(c ^ key for c in data[pos:pos+size]).decode("ascii").lower()
        pos += size
        if not re.fullmatch(r"[a-z0-9_.-]+\.gf", name):
            raise ValueError("unsupported entry name")
        xor = data[pos:pos+4]
        offset, length = struct.unpack_from("<II", data, pos+8)
        pos += 16
        entries.append((name, xor, offset, length))
    end = pos
    found = {}
    for name, xor, offset, length in entries:
        if offset < end or not 14 <= length <= 9*W*H+14 or offset+length > len(data):
            raise ValueError("invalid CNT data bounds")
        end = offset+length
        if name not in wanted:
            continue
        if name in found:
            raise ValueError("duplicate requested image name")
        gf = bytearray(data[offset:end])
        for i in range(length//4*4):
            gf[i] ^= xor[i%4]
        found[name] = decode_gf(gf)
    return found


def axis(p, src, dst, mode, precision):
    if mode == "nearest-origin":
        return p*src//dst, p*src//dst, 0
    if mode == "nearest-center":
        i = min(src-1, (2*p+1)*src//(2*dst))
        return i, i, 0
    if mode == "origin":
        v = p*src*precision//dst
    elif mode == "center":
        v = ((2*p+1)*src*precision)//(2*dst)-precision//2
    else:
        v = p*(src-1)*precision//(dst-1)
    v = min((src-1)*precision, max(0, v))
    i, f = divmod(v, precision)
    return i, min(src-1, i+1), f


def quant(v, maximum, mode):
    shift = 2 if maximum == 63 else 3
    if mode == "shift":
        return v >> shift
    if mode == "round-shift":
        return min(maximum, (v+(1<<(shift-1)))>>shift)
    return (v*maximum+(127 if mode == "round" else 0))//255


def interpolate(a,b,c,d,fx,fy,p,rounding):
    if rounding == "separate-floor" or rounding == "separate-round":
        bias = p//2 if rounding.endswith("round") else 0
        top = (a*(p-fx)+b*fx+bias)//p
        bottom = (c*(p-fx)+d*fx+bias)//p
        return (top*(p-fy)+bottom*fy+bias)//p
    bias = p*p//2 if rounding == "round" else 0
    return ((a*(p-fx)+b*fx)*(p-fy)+(c*(p-fx)+d*fx)*fy+bias)//(p*p)


def unpack565(word):
    return (word>>11, (word>>5)&63, word&31)


def observations(patches):
    points = {}
    for x,y,words in sorted(patches):
        for i in range(64):
            coord = (x+i%8,y+i//8)
            points.setdefault(coord,set()).add(int(words[i*4:i*4+4],16))
    # Exclude changing pixels (e.g. progress indicators) across observations.
    return [(x,y,unpack565(next(iter(values)))) for (x,y),values in sorted(points.items())
            if len(values)==1 and next(iter(values))!=0]


def rank(planes, points):
    if not points:
        return []
    results = []
    modes = ("nearest-origin","nearest-center","origin","center","endpoints")
    for flip,mode,precision in itertools.product((False,True),modes,(16,256,65536)):
        if mode.startswith("nearest") and precision != 256:
            continue
        samples = []
        for x,y,target in points:
            x0,x1,fx = axis(x,W,FW,mode,precision)
            y0,y1,fy = axis(y,H,FH,mode,precision)
            if flip:
                y0,y1 = H-1-y0,H-1-y1
            positions = (y0*W+x0,y0*W+x1,y1*W+x0,y1*W+x1)
            samples.append((fx,fy,target,tuple(tuple(c[i] for i in positions) for c in planes)))
        for rounding, qmode, order in itertools.product(
                ("floor","round","separate-floor","separate-round"),
                ("shift","floor","round","round-shift"),("rgb-first","565-first")):
            if mode.startswith("nearest") and (rounding!="floor" or order!="rgb-first"):
                continue
            exact, error = 0, 0
            for fx,fy,target,channels in samples:
                result=[]
                for values,maximum in zip(channels,(31,63,31)):
                    if order=="565-first":
                        values=tuple(quant(v,maximum,qmode) for v in values)
                    v=interpolate(*values,fx,fy,precision,rounding)
                    result.append(quant(v,maximum,qmode) if order=="rgb-first" else v)
                exact+=tuple(result)==target
                error+=sum(abs(a-b) for a,b in zip(result,target))
            results.append((exact,error,flip,mode,precision,rounding,qmode,order))
    return sorted(results,key=lambda r:(-r[0],r[1],r[2:]))


def self_test():
    assert axis(0,W,FW,"center",256)==(0,1,0)
    assert axis(FW-1,W,FW,"endpoints",256)==(W-1,W-1,0)
    assert unpack565(0xffff)==(31,63,31)
    assert quant(128,31,"floor")==15
    assert quant(128,31,"round")==16
    assert interpolate(0,100,100,200,128,128,256,"round")==100
    # Solid synthetic GF and exact RGB565 samples, no game assets needed.
    data=bytearray(struct.pack("<III",888,W,H)+bytes((3,255)))
    for value in (12,100,230):
        left=W*H
        while left:
            n=min(left,254)
            data.extend((255,value,n))
            left-=n
    planes=decode_gf(data)
    assert [p[0] for p in planes]==[230,100,12]
    points=[(25,25,(28,25,1)),(33,33,(28,25,1))]
    assert rank(planes,points)[0][0]==len(points)
    print("Synthetic self-test passed.")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive",nargs="?")
    parser.add_argument("logs",nargs="*")
    parser.add_argument("--self-test",action="store_true")
    args=parser.parse_args()
    if args.self_test:
        self_test()
        return
    if not args.archive or not args.logs:
        parser.error("archive and at least one runtime log required")
    patches=read_patches(args.logs)
    if not patches:
        parser.error("no complete LOADING-CALIBRATION patches found")
    images=archive_images(args.archive,patches)
    for name, blocks in sorted(patches.items()):
        points=observations(blocks)
        print(f"{name}: {len(blocks)} unique patches, {len(points)} stable nonblack pixels")
        if name not in images:
            print("  image not present in archive")
            continue
        for exact,error,flip,mode,precision,rounding,qmode,order in rank(images[name],points)[:12]:
            print(f"  {exact}/{len(points)} exact ({100*exact/len(points):.2f}%), error={error}, flip={flip} scale={mode} precision={precision} interpolation={rounding} quant={qmode} order={order}")
    print("Diagnostic only. Do not change runtime guards based on patch scores alone.")


if __name__=="__main__":
    main()
