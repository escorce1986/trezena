// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2018 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <pow.h>

#include <arith_uint256.h>
#include <chain.h>
#include <primitives/block.h>
#include <uint256.h>

/**
 * Trezena: absolutely scheduled exponential difficulty (ASERT, aserti3-2d), as
 * deployed on Bitcoin Cash. The anchor is block 1, so an old genesis timestamp
 * does not leave the chain at minimum difficulty.
 */
static unsigned int GetNextAsertWorkRequired(const CBlockIndex* pindexLast, const Consensus::Params& params)
{
    const arith_uint256 pow_limit = UintToArith256(params.powLimit);
    if (pindexLast->nHeight < 1) return pow_limit.GetCompact();

    const CBlockIndex* anchor = pindexLast->GetAncestor(1);
    assert(anchor);
    const int64_t time_diff = pindexLast->GetBlockTime() - anchor->GetBlockTime();
    const int64_t height_diff = pindexLast->nHeight - anchor->nHeight;

    // Fixed point exponent with 16 fractional bits. Arithmetic shift rounds down.
    const int64_t exponent = ((time_diff - params.nPowTargetSpacing * height_diff) * 65536) / params.nAsertHalfLife;
    int64_t shifts = exponent >> 16;
    const uint64_t frac = uint16_t(exponent);
    // Cubic approximation of 2^x for 0 <= x < 1.
    const uint32_t factor = 65536 + ((195766423245049ULL * frac + 971821376ULL * frac * frac +
                                      5127ULL * frac * frac * frac + (1ULL << 47)) >> 48);

    arith_uint256 anchor_target;
    anchor_target.SetCompact(anchor->nBits);
    // powLimit has 20 leading zero bits, so the 17-bit factor cannot overflow.
    arith_uint256 next = anchor_target * factor;

    shifts -= 16;
    if (shifts <= -256) {
        next = 0;
    } else if (shifts <= 0) {
        next >>= -shifts;
    } else {
        if (shifts >= 256) return pow_limit.GetCompact();
        const arith_uint256 shifted = next << shifts;
        if ((shifted >> shifts) != next) return pow_limit.GetCompact();
        next = shifted;
    }
    if (next == 0) next = 1;
    if (next > pow_limit) next = pow_limit;
    return next.GetCompact();
}

unsigned int GetNextWorkRequired(const CBlockIndex* pindexLast, const CBlockHeader *pblock, const Consensus::Params& params)
{
    assert(pindexLast != nullptr);
    if (params.nAsertHalfLife > 0) return GetNextAsertWorkRequired(pindexLast, params);
    unsigned int nProofOfWorkLimit = UintToArith256(params.powLimit).GetCompact();

    // Only change once per difficulty adjustment interval
    if ((pindexLast->nHeight+1) % params.DifficultyAdjustmentInterval() != 0)
    {
        if (params.fPowAllowMinDifficultyBlocks)
        {
            // Special difficulty rule for testnet:
            // If the new block's timestamp is more than 2* 10 minutes
            // then allow mining of a min-difficulty block.
            if (pblock->GetBlockTime() > pindexLast->GetBlockTime() + params.nPowTargetSpacing*2)
                return nProofOfWorkLimit;
            else
            {
                // Return the last non-special-min-difficulty-rules-block
                const CBlockIndex* pindex = pindexLast;
                while (pindex->pprev && pindex->nHeight % params.DifficultyAdjustmentInterval() != 0 && pindex->nBits == nProofOfWorkLimit)
                    pindex = pindex->pprev;
                return pindex->nBits;
            }
        }
        return pindexLast->nBits;
    }

    // Go back by what we want to be 14 days worth of blocks

    // Litecoin: This fixes an issue where a 51% attack can change difficulty at will.
    // Go back the full period unless it's the first retarget after genesis. Code courtesy of Art Forz
    int blockstogoback = params.DifficultyAdjustmentInterval()-1;
    if ((pindexLast->nHeight+1) != params.DifficultyAdjustmentInterval())
        blockstogoback = params.DifficultyAdjustmentInterval();

    int nHeightFirst = pindexLast->nHeight - blockstogoback;
    assert(nHeightFirst >= 0);
    const CBlockIndex* pindexFirst = pindexLast->GetAncestor(nHeightFirst);
    assert(pindexFirst);

    return CalculateNextWorkRequired(pindexLast, pindexFirst->GetBlockTime(), params);
}

// Performs the difficulty retargeting calculation for the provided consensus params, previous nbits, and timespan since the last retarget.
// NOTE: The PoW difficulty for litecoin can result in a 1 bit overflow during the retargeting calculation.
// This function works around that issue by right shifting one bit before the calculation, then left shifting the result.
static uint32_t CalculateAdjustedTarget(const uint32_t last_nbits, const int64_t nTimespan, const Consensus::Params& params)
{
    // Retarget
    arith_uint256 bnNew;
    bnNew.SetCompact(last_nbits);

    // Litecoin: intermediate uint256 can overflow by 1 bit
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    const bool fShift = bnNew.bits() > bnPowLimit.bits() - 1;
    if (fShift)
        bnNew >>= 1;

    bnNew *= nTimespan;
    bnNew /= params.nPowTargetTimespan;
    if (fShift)
        bnNew <<= 1;

    if (bnNew > bnPowLimit)
        bnNew = bnPowLimit;

    return bnNew.GetCompact();
}

unsigned int CalculateNextWorkRequired(const CBlockIndex* pindexLast, int64_t nFirstBlockTime, const Consensus::Params& params)
{
    if (params.fPowNoRetargeting)
        return pindexLast->nBits;

    // Limit adjustment step
    int64_t nActualTimespan = pindexLast->GetBlockTime() - nFirstBlockTime;
    if (nActualTimespan < params.nPowTargetTimespan/4)
        nActualTimespan = params.nPowTargetTimespan/4;
    if (nActualTimespan > params.nPowTargetTimespan*4)
        nActualTimespan = params.nPowTargetTimespan*4;

    // Retarget
    return CalculateAdjustedTarget(pindexLast->nBits, nActualTimespan, params);
}

// Check that on difficulty adjustments, the new difficulty does not increase
// or decrease beyond the permitted limits.
bool PermittedDifficultyTransition(const Consensus::Params& params, int64_t height, uint32_t old_nbits, uint32_t new_nbits)
{
    if (params.fPowAllowMinDifficultyBlocks) return true;
    // ASERT changes every block; the exact value is checked in ContextualCheckBlockHeader.
    if (params.nAsertHalfLife > 0) return true;

    if (height % params.DifficultyAdjustmentInterval() == 0) {
        int64_t smallest_timespan = params.nPowTargetTimespan/4;
        int64_t largest_timespan = params.nPowTargetTimespan*4;

        arith_uint256 observed_new_target;
        observed_new_target.SetCompact(new_nbits);

        // Calculate the largest difficulty value possible.
        // Round and then compare this new calculated value to what is observed.
        arith_uint256 maximum_new_target;
        maximum_new_target.SetCompact(CalculateAdjustedTarget(old_nbits, largest_timespan, params));
        if (maximum_new_target < observed_new_target) {
            return false;
        }

        // Calculate the smallest difficulty value possible:
        // Round and then compare this new calculated value to what is observed.
        arith_uint256 minimum_new_target;
        minimum_new_target.SetCompact(CalculateAdjustedTarget(old_nbits, smallest_timespan, params));
        if (minimum_new_target > observed_new_target) {
            return false;
        }
    } else if (old_nbits != new_nbits) {
        return false;
    }
    return true;
}

bool CheckProofOfWork(const PoWHash& hash, unsigned int nBits, const Consensus::Params& params)
{
    bool fNegative;
    bool fOverflow;
    arith_uint256 bnTarget;

    bnTarget.SetCompact(nBits, &fNegative, &fOverflow);

    // Check range
    if (fNegative || bnTarget == 0 || fOverflow || bnTarget > UintToArith256(params.powLimit))
        return false;

    // Check proof of work matches claimed amount
    if (UintToArith256(hash) > bnTarget)
        return false;

    return true;
}
