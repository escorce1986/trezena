# Trezena (TRZN)

An experimental proof-of-work coin based on Litecoin Core 24.0.1. The block reward steps down for
13 years and then stays at 1 TRZN forever.

> **The main network has not launched yet.** This version accepts no blocks on it. Only the test
> network works, and test coins are worthless.

## Rules

| | |
|---|---|
| Algorithm | Scrypt |
| Block time | 3 minutes |
| Difficulty | Adjusts every block (ASERT, 3-hour half-life) |
| First block | 100 TRZN |
| Average reward, years 1 to 13 | 50, 35, 25, 15, 10, 9, 8, 7, 6, 5, 4, 3, 2 |
| From year 14 | 1 TRZN per block, forever |
| Supply after 13 years | 31,360,860 TRZN, then 175,200 per year, no hard cap |
| Premine | None. The genesis block pays zero |
| Developer share | 0.1% of every block reward, enforced by consensus, permanent |

Each year has 4 phases, 10% or 20% above or below the average. Their order was drawn once and is
fixed in the code. Run `python3 contrib/trezena/draw.py` to reproduce it. All reward rules are in
`src/consensus/trezena.h`.

## Value and risks

TRZN has no market price today. It may gain value if people choose to use it, or it may never be
worth anything. Nothing is being sold and no return is promised. If it finds users,
the plan is to keep developing it.

- A small Scrypt network can be 51% attacked.
- Launch difficulty is low, so large miners may take many of the early blocks.
- The code has not been independently audited.

## Build (Ubuntu or Debian)

    sh contrib/trezena/install.sh

## Mining pools

The `devshare` field of `getblocktemplate` is a mandatory extra coinbase output. Blocks without it
are rejected. The built-in miner already includes it.

## Credits

Built on the work of the Bitcoin Core and Litecoin Core developers, with no affiliation to them.
MIT license, see `COPYING`. The QR code generator in `contrib/trezena/segno` is BSD licensed.
Documentation under `doc/` is Litecoin's original and may not apply to Trezena.
