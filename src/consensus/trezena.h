// Copyright (c) 2026 The Trezena developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_CONSENSUS_TREZENA_H
#define BITCOIN_CONSENSUS_TREZENA_H

#include <consensus/amount.h>

#include <cstdint>

/** Emission and developer-share rules of Trezena. */
namespace Trezena {

/** Blocks in one emission "year" on mainnet: 365 days of 3-minute blocks. */
static constexpr int YEAR_BLOCKS = 175200;
static constexpr int NUM_YEARS = 13;
static constexpr int PHASES = 4;

/** Average reward per block, in whole coins, for each of the 13 years. */
static constexpr int YEAR_REWARD[NUM_YEARS] = {50, 35, 25, 15, 10, 9, 8, 7, 6, 5, 4, 3, 2};

/** Reward of each quarter as a percentage of the yearly average. The order was
 *  drawn once; contrib/trezena/draw.py reproduces it. Each row sums to 400. */
static constexpr int PHASE_PERCENT[NUM_YEARS][PHASES] = {
    { 80,  90, 110, 120}, // year  1 (average 50): 40 -> 45 -> 55 -> 60
    { 80, 120,  90, 110}, // year  2 (average 35): 28 -> 42 -> 31.5 -> 38.5
    { 90, 120,  80, 110}, // year  3 (average 25): 22.5 -> 30 -> 20 -> 27.5
    {120,  90,  80, 110}, // year  4 (average 15): 18 -> 13.5 -> 12 -> 16.5
    {120, 110,  90,  80}, // year  5 (average 10): 12 -> 11 -> 9 -> 8
    { 90, 120, 110,  80}, // year  6 (average  9): 8.1 -> 10.8 -> 9.9 -> 7.2
    { 90, 110,  80, 120}, // year  7 (average  8): 7.2 -> 8.8 -> 6.4 -> 9.6
    {110, 120,  80,  90}, // year  8 (average  7): 7.7 -> 8.4 -> 5.6 -> 6.3
    { 80, 110,  90, 120}, // year  9 (average  6): 4.8 -> 6.6 -> 5.4 -> 7.2
    { 80, 110,  90, 120}, // year 10 (average  5): 4 -> 5.5 -> 4.5 -> 6
    { 90, 120,  80, 110}, // year 11 (average  4): 3.6 -> 4.8 -> 3.2 -> 4.4
    { 90, 120,  80, 110}, // year 12 (average  3): 2.7 -> 3.6 -> 2.4 -> 3.3
    {110,  90, 120,  80}, // year 13 (average  2): 2.2 -> 1.8 -> 2.4 -> 1.6
};

static constexpr CAmount FIRST_BLOCK_REWARD = 100 * COIN;
static constexpr CAmount TAIL_REWARD = 1 * COIN;

/** The developer receives 1/1000 (0.1%) of the subsidy. Fees belong to the miner. */
static constexpr CAmount DEV_SHARE_DIVISOR = 1000;

/** Subsidy of the block at this height. The genesis block pays nothing. */
inline CAmount Subsidy(int height, int year_blocks)
{
    if (height <= 0) return 0;
    if (height == 1) return FIRST_BLOCK_REWARD;
    const int year = (height - 1) / year_blocks;
    if (year >= NUM_YEARS) return TAIL_REWARD;
    const int phase = ((height - 1) % year_blocks) / (year_blocks / PHASES);
    return CAmount{YEAR_REWARD[year]} * PHASE_PERCENT[year][phase] * (COIN / 100);
}

inline CAmount DevShare(CAmount subsidy) { return subsidy / DEV_SHARE_DIVISOR; }

} // namespace Trezena

#endif // BITCOIN_CONSENSUS_TREZENA_H
