#!/usr/bin/env python3
"""Reproduces the one-time draw of the order of the 4 phases of each year.

Anyone can run it and compare with src/consensus/trezena.h.
Method: Fisher-Yates using SHA256("<phrase>|<year>|<step>") mod n.
"""
import hashlib
PHRASE = "Trezena TRZN - sorteio unico das fases - 2026-12-26"
YEARS = [50, 35, 25, 15, 10, 9, 8, 7, 6, 5, 4, 3, 2]

def order(year):
    p = [120, 110, 90, 80]
    for i in range(3, 0, -1):
        h = hashlib.sha256(f"{PHRASE}|{year}|{i}".encode()).digest()
        j = int.from_bytes(h, "big") % (i + 1)
        p[i], p[j] = p[j], p[i]
    return p

if __name__ == "__main__":
    for n, v in enumerate(YEARS, 1):
        p = order(n)
        print("    {%3d, %3d, %3d, %3d}, // year %2d (average %2d): %s" % (*p, n, v, " -> ".join(f"{v*x/100:g}" for x in p)))
