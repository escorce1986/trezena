#!/usr/bin/env python3
# Copyright (c) 2026 The Trezena developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Trezena rules end to end: rewards, developer share, rejection, sync and spending."""
from decimal import Decimal
import re

from test_framework.blocktools import add_witness_commitment, create_block, create_coinbase
from test_framework.messages import COIN, CTxOut
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal

YEAR = 8  # blocks per year, two per quarter
DEV = "0014" + "11" * 20
REWARD = [50, 35, 25, 15, 10, 9, 8, 7, 6, 5, 4, 3, 2]


class TrezenaTest(BitcoinTestFramework):
    def set_test_params(self):
        self.setup_clean_chain = True
        self.num_nodes = 2
        self.extra_args = [[f"-trezenayear={YEAR}", f"-trezenadevscript={DEV}"]] * 2

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def expected(self, h):
        if h == 1:
            return 100 * COIN
        y = (h - 1) // YEAR
        if y >= 13:
            return COIN
        return REWARD[y] * self.table[y][((h - 1) % YEAR) // (YEAR // 4)] * COIN // 100

    def make_block(self, dev_value, miner_value, script=DEV):
        n = self.nodes[0]
        tip = n.getblockheader(n.getbestblockhash())
        cb = create_coinbase(tip["height"] + 1)
        cb.vout[0].nValue = miner_value
        if dev_value is not None:
            cb.vout.append(CTxOut(dev_value, bytes.fromhex(script)))
        cb.rehash()
        b = create_block(int(n.getbestblockhash(), 16), cb, tip["mediantime"] + 1, version=0x20000000)
        add_witness_commitment(b)
        b.solve()
        return b

    def run_test(self):
        src = self.config["environment"]["SRCDIR"] + "/src/consensus/trezena.h"
        with open(src, encoding="utf8") as f:
            self.table = [[int(x) for x in m] for m in re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\}, //", f.read())]
        assert_equal(len(self.table), 13)
        n = self.nodes[0]
        addr = n.getnewaddress()

        self.log.info("Rewards and developer share for 13 years, then the permanent reward of 1")
        last = YEAR * 13 + 20
        hashes = self.generatetoaddress(n, last, addr)
        for h, bh in enumerate(hashes, 1):
            vout = n.getblock(bh, 2)["tx"][0]["vout"]
            total = sum(int(o["value"] * COIN) for o in vout)
            dev = sum(int(o["value"] * COIN) for o in vout if o["scriptPubKey"]["hex"] == DEV)
            assert_equal(total, self.expected(h))
            assert_equal(dev * 1000, total)
        assert_equal(self.nodes[1].getbestblockhash(), hashes[-1])
        scan = n.scantxoutset("start", [f"raw({DEV})"])["total_amount"]
        assert_equal(scan * COIN, sum(self.expected(h) // 1000 for h in range(1, last + 1)))

        self.log.info("Invalid coinbases are rejected")
        dev = COIN // 1000
        for args, why in [((None, COIN), "bad-cb-dev-share"),
                          ((dev - 1, COIN - dev), "bad-cb-dev-share"),
                          ((dev, COIN - dev, "0014" + "22" * 20), "bad-cb-dev-share"),
                          ((dev, COIN), "bad-cb-amount")]:
            assert_equal(n.submitblock(self.make_block(*args).serialize().hex()), why)
        assert_equal(n.submitblock(self.make_block(dev, COIN - dev).serialize().hex()), None)

        self.log.info("Mining template announces the share separately")
        t = n.getblocktemplate({"rules": ["segwit", "mweb"]})
        assert_equal(t["devshare"], {"script": DEV, "value": dev})
        assert_equal(t["coinbasevalue"], COIN - dev)

        self.log.info("Payment between wallets; fees go entirely to the miner")
        self.sync_all()
        txid = n.sendtoaddress(self.nodes[1].getnewaddress(), Decimal("12.5"))
        self.sync_mempools()
        fee = int(self.nodes[1].getmempoolentry(txid)["fees"]["base"] * COIN)
        bh = self.generatetoaddress(n, 5, addr)[0]
        vout = n.getblock(bh, 2)["tx"][0]["vout"]
        assert_equal(int(vout[0]["value"] * COIN), COIN - dev + fee)
        assert_equal(int(vout[1]["value"] * COIN), dev)
        assert_equal(self.nodes[1].getbalance(minconf=5), Decimal("12.5"))


if __name__ == '__main__':
    TrezenaTest().main()
