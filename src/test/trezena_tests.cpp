// Copyright (c) 2026 The Trezena developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <arith_uint256.h>
#include <chain.h>
#include <chainparams.h>
#include <consensus/trezena.h>
#include <pow.h>
#include <random.h>
#include <test/util/setup_common.h>
#include <validation.h>

#include <cmath>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(trezena_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(emission_every_block)
{
    const auto params = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);
    const auto& c = params->GetConsensus();
    BOOST_CHECK_EQUAL(params->GenesisBlock().vtx[0]->GetValueOut(), 0);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(0, c), 0);
    BOOST_CHECK_EQUAL(GetBlockSubsidy(1, c), 100 * COIN);

    CAmount total = 0, dev = 0;
    const int last = Trezena::YEAR_BLOCKS * Trezena::NUM_YEARS;
    int h = 1;
    for (int y = 0; y < Trezena::NUM_YEARS; ++y) {
        CAmount year = 0;
        const CAmount avg = Trezena::YEAR_REWARD[y] * COIN;
        for (int i = 0; i < Trezena::YEAR_BLOCKS; ++i, ++h) {
            const CAmount s = GetBlockSubsidy(h, c);
            if (h > 1) BOOST_REQUIRE(s >= avg * 8 / 10 && s <= avg * 12 / 10);
            BOOST_REQUIRE_EQUAL(Trezena::DevShare(s) * 1000, s); // exactly 0.1%, no rounding
            year += s;
            dev += Trezena::DevShare(s);
        }
        const CAmount first_extra = y == 0 ? 100 * COIN - avg * Trezena::PHASE_PERCENT[0][0] / 100 : 0;
        BOOST_CHECK_EQUAL(year, avg * Trezena::YEAR_BLOCKS + first_extra);
        total += year;
    }
    BOOST_CHECK_EQUAL(h, last + 1);
    BOOST_TEST_MESSAGE("total after 13 years: " << total / COIN << "  dev: " << double(dev) / COIN);
    BOOST_CHECK_EQUAL(total, (CAmount{179} * Trezena::YEAR_BLOCKS + 60) * COIN);
    for (int t : {last + 1, last + 2, last * 2, 2000000000}) BOOST_CHECK_EQUAL(GetBlockSubsidy(t, c), 1 * COIN);
}

// Simulates the chain with a given hash rate (hashes per second) per block.
static std::vector<CBlockIndex> Simulate(const Consensus::Params& p, int n, const std::function<double(int64_t)>& rate)
{
    FastRandomContext rng(/*fDeterministic=*/true);
    std::vector<CBlockIndex> v(n);
    double now = 1800000000;
    v[0].nHeight = 0; v[0].nTime = now - 30 * 86400; v[0].nBits = 0x1e0ffff0; // old genesis
    for (int i = 1; i < n; ++i) {
        v[i].pprev = &v[i - 1];
        v[i].nHeight = i;
        v[i].BuildSkip();
        v[i].nBits = GetNextWorkRequired(&v[i - 1], nullptr, p);
        arith_uint256 t; t.SetCompact(v[i].nBits);
        const double work = std::pow(2.0, 256) / t.getdouble();
        const double u = (rng.randbits(52) + 1) / std::pow(2.0, 52);
        now += -std::log(u) * work / rate(int64_t(now));
        v[i].nTime = std::max<int64_t>(int64_t(now), v[i - 1].GetMedianTimePast() + 1);
    }
    return v;
}

BOOST_AUTO_TEST_CASE(asert_difficulty)
{
    const auto params = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);
    const auto& c = params->GetConsensus();
    // Steady hash rate: blocks average three minutes.
    auto v = Simulate(c, 6000, [](int64_t) { return 1e8; });
    const double avg = double(v[5999].GetBlockTime() - v[2000].GetBlockTime()) / 3999;
    BOOST_TEST_MESSAGE("steady average seconds: " << avg);
    BOOST_CHECK_CLOSE(avg, 180.0, 5.0);
    // A miner 20 times bigger joins for one day and leaves; the chain must recover.
    const int64_t t0 = 1800000000 + 10 * 86400;
    v = Simulate(c, 9000, [&](int64_t t) { return t > t0 && t < t0 + 86400 ? 2e9 : 1e8; });
    int64_t worst = 0; int burst = 0;
    for (size_t i = 3000; i < v.size(); ++i) {
        worst = std::max(worst, v[i].GetBlockTime() - v[i - 1].GetBlockTime());
        if (v[i].GetBlockTime() > t0 && v[i].GetBlockTime() < t0 + 86400) ++burst;
    }
    BOOST_TEST_MESSAGE("blocks in burst day: " << burst << " (480 expected), longest gap (h): " << worst / 3600.0);
    BOOST_CHECK(burst < 1000);
    // Single large ASIC (16 GH/s) at launch: how many blocks before spacing normalises.
    v = Simulate(c, 4000, [](int64_t) { return 1.6e10; });
    int day1 = 0;
    while (v[day1 + 1].GetBlockTime() < v[1].GetBlockTime() + 86400) ++day1;
    BOOST_TEST_MESSAGE("blocks in first 24h with one 16 GH/s ASIC: " << day1);
}

BOOST_AUTO_TEST_SUITE_END()
