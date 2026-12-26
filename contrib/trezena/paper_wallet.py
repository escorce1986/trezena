#!/usr/bin/env python3
"""Creates a Trezena paper wallet. Works offline, with nothing to install.

  python3 paper_wallet.py           creates the sheet and shows where it is
  python3 paper_wallet.py --test    checks the program without creating a wallet

The private key is generated on this computer and is never sent anywhere.
"""
import hashlib, html, io, os, secrets, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import segno

P = 2**256 - 2**32 - 977
N = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141
G = (0x79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798,
     0x483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8)
HRP, WIF_PREFIX = "trzn", 193

def add(a, b):
    if a is None: return b
    if b is None: return a
    if a[0] == b[0]:
        if (a[1] + b[1]) % P == 0: return None
        l = 3 * a[0] * a[0] * pow(2 * a[1], -1, P) % P
    else:
        l = (b[1] - a[1]) * pow(b[0] - a[0], -1, P) % P
    x = (l * l - a[0] - b[0]) % P
    return x, (l * (a[0] - x) - a[1]) % P

def public_key(k):
    r, q = None, G
    while k:
        if k & 1: r = add(r, q)
        q = add(q, q); k >>= 1
    return bytes([2 + (r[1] & 1)]) + r[0].to_bytes(32, "big")

def ripemd160(msg):
    # Own implementation: many OpenSSL versions no longer ship RIPEMD-160.
    RL = [list(range(16)), [7,4,13,1,10,6,15,3,12,0,9,5,2,14,11,8], [3,10,14,4,9,15,8,1,2,7,0,6,13,11,5,12],
          [1,9,11,10,0,8,12,4,13,3,7,15,14,5,6,2], [4,0,5,9,7,12,2,10,14,1,3,8,11,6,15,13]]
    RR = [[5,14,7,0,9,2,11,4,13,6,15,8,1,10,3,12], [6,11,3,7,0,13,5,10,14,15,8,12,4,9,1,2],
          [15,5,1,3,7,14,6,9,11,8,12,2,10,0,4,13], [8,6,4,1,3,11,15,0,5,12,2,13,9,7,10,14], [12,15,10,4,1,5,8,7,6,2,13,14,0,3,9,11]]
    SL = [[11,14,15,12,5,8,7,9,11,13,14,15,6,7,9,8], [7,6,8,13,11,9,7,15,7,12,15,9,11,7,13,12],
          [11,13,6,7,14,9,13,15,14,8,13,6,5,12,7,5], [11,12,14,15,14,15,9,8,9,14,5,6,8,6,5,12], [9,15,5,11,6,8,13,12,5,12,13,14,11,8,5,6]]
    SR = [[8,9,9,11,13,15,15,5,7,7,8,11,14,14,12,6], [9,13,15,7,12,8,9,11,7,7,12,7,6,15,13,11],
          [9,7,15,11,8,6,6,14,12,13,5,14,13,13,7,5], [15,5,8,11,14,14,6,14,6,9,12,9,12,5,15,8], [8,5,12,9,12,5,14,6,8,13,6,5,15,13,11,11]]
    KL = [0, 0x5a827999, 0x6ed9eba1, 0x8f1bbcdc, 0xa953fd4e]; KR = [0x50a28be6, 0x5c4dd124, 0x6d703ef3, 0x7a6d76e9, 0]
    M = 0xffffffff
    F = [lambda x,y,z: x^y^z, lambda x,y,z: (x&y)|(~x&z), lambda x,y,z: (x|~y)^z, lambda x,y,z: (x&z)|(y&~z), lambda x,y,z: x^(y|~z)]
    rol = lambda x, n: ((x << n) | (x >> (32 - n))) & M
    h = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0]
    m = msg + b"\x80" + b"\0" * ((55 - len(msg)) % 64) + struct.pack("<Q", 8 * len(msg))
    for o in range(0, len(m), 64):
        X = struct.unpack("<16I", m[o:o+64]); sides = []
        for R, S, K, inv in ((RL, SL, KL, False), (RR, SR, KR, True)):
            a, b, c, d, e = h
            for j in range(5):
                f = F[4 - j if inv else j]
                for i in range(16):
                    t = (rol((a + (f(b, c, d) & M) + X[R[j][i]] + K[j]) & M, S[j][i]) + e) & M
                    a, e, d, c, b = e, d, rol(c, 10), b, t
            sides.append((a, b, c, d, e))
        A, B = sides
        h = [(h[(i+1) % 5] + A[(i+2) % 5] + B[(i+3) % 5]) & M for i in range(5)]
    return struct.pack("<5I", *h)

CS = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"
def polymod(v):
    c = 1
    for x in v:
        t = c >> 25; c = (c & 0x1ffffff) << 5 ^ x
        for i, g in enumerate((0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3)):
            if t >> i & 1: c ^= g
    return c

def address(pub, hrp=HRP):
    h = ripemd160(hashlib.sha256(pub).digest())
    n = int.from_bytes(h, "big")
    d = [0] + [n >> s & 31 for s in range(155, -1, -5)]
    pre = [ord(c) >> 5 for c in hrp] + [0] + [ord(c) & 31 for c in hrp]
    chk = polymod(pre + d + [0]*6) ^ 1
    return hrp + "1" + "".join(CS[x] for x in d + [chk >> 5*(5-i) & 31 for i in range(6)])

def wif(k):
    b = bytes([WIF_PREFIX]) + k.to_bytes(32, "big") + b"\x01"
    b += hashlib.sha256(hashlib.sha256(b).digest()).digest()[:4]
    n, s = int.from_bytes(b, "big"), ""
    while n: n, r = divmod(n, 58); s = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"[r] + s
    return s

def self_test():
    assert ripemd160(b"abc").hex() == "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc"
    assert public_key(1).hex() == "0279be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798"
    # Official BIP-173 test vector (Bitcoin network)
    assert address(public_key(1), "bc") == "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4"

def qr(t):
    b = io.BytesIO(); segno.make(t, error="m", micro=False).save(b, kind="svg", scale=5, xmldecl=False, svgns=True, border=4, omitsize=True)
    return b.getvalue().decode()

def sheet(e, w):
    grouped = " ".join(w[i:i+4] for i in range(0, len(w), 4))
    return f"""<!doctype html><html lang="en"><meta charset="utf-8"><title>Trezena paper wallet</title>
<style>@page{{size:A4;margin:15mm}}body{{font:12pt/1.45 sans-serif;color:#000;background:#fff;max-width:180mm;margin:auto}}
h1{{font-size:20pt;margin:0 0 4mm}}section{{border:1.5pt solid #000;padding:6mm;margin:0 0 10mm;break-inside:avoid;display:flex;gap:8mm;align-items:center}}
h2{{font-size:14pt;margin:0 0 2mm}}code{{font:12pt/1.5 monospace;word-break:break-all;display:block;margin-top:3mm}}svg{{width:42mm;height:42mm;flex:none}}
.cut{{border-top:1pt dashed #000;margin:0 0 10mm}}</style>
<h1>Trezena (TRZN) paper wallet</h1>
<section>{qr(e)}<div><h2>Address (public)</h2>For receiving coins. Safe to show to anyone.<code>{html.escape(e)}</code></div></section>
<div class="cut"></div>
<section>{qr(w)}<div><h2>Private key (SECRET)</h2>Whoever has this key can take all the coins. Do not photograph it, type it into websites or send it to anyone.<code>{html.escape(grouped)}</code></div></section>
<p>Keep two copies in different places, away from water and fire. If you lose the key, nobody can recover the coins. Type the key without the spaces.</p></html>"""

def main():
    self_test()
    if "--test" in sys.argv: print("All good: the self-tests passed."); return
    k = secrets.randbelow(N - 1) + 1
    e, w = address(public_key(k)), wif(k)
    # /dev/shm lives in memory: it is gone when the computer shuts down.
    folder = "/dev/shm" if os.path.isdir("/dev/shm") else os.getcwd()
    path = os.path.join(folder, "trezena-paper-wallet.html")
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8") as f: f.write(sheet(e, w))
    print(f"""Public address (safe to share):
  {e}

The sheet to print is at:
  {path}
1. Open it in a browser and print 2 copies.
2. Check that the key and the QR codes are readable.
3. Delete the sheet:  rm {path}""")

if __name__ == "__main__":
    try: main()
    except FileExistsError as x: sys.exit(f"A sheet already exists at {x.filename}. Print and delete it before creating another.")
