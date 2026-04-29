#pragma once

#include "sparta/memory/AddressTypes.hpp"
#include "sparta/utils/SpartaSharedPointer.hpp"
#include <list>

namespace olympia {

struct SCBranchInfo {
    bool     scPredValid = false;
    int32_t  scSum       = 0;
    bool     scPred      = false;

    std::vector<uint32_t> scIndices;
};
using SCBranchInfoPtr = sparta::SpartaSharedPointer<SCBranchInfo>;

struct LPBranchInfo {
    bool     pred_valid          = false;      // Is the gived entry valid
    uint32_t update_current_iter = 1;          // Stores the count for the number of iterations seen currently
    uint16_t entry_age           = 31;         // Counter signifying age of entry
    uint8_t  confidence          = 0;          // Counter signifying confidence in prediction
    bool     pred_taken          = true;       // direction of prediction

    struct SpecStorage{
        uint32_t pred_current_iter         = 0;      // Stores the count for the number of iterations seen currently
        uint32_t num_iter                  = 0;      // Stores the count for the number of iterations seen in past
        sparta::memory::addr_t bb_start_pc = 0x0;    // Record the PC as well

        SpecStorage(uint32_t iter, uint32_t loop_iter, sparta::memory::addr_t pc): 
                   pred_current_iter(iter),
                   num_iter(loop_iter),
                   bb_start_pc(pc) {}

        SpecStorage() {}
    };

    // This will be restored on list pop and also pushed to thelist on prediction
    SpecStorage spec_storage {};

    std::list<SpecStorage>::iterator last_iterator;

    // For stat collection only
    uint64_t loop_count = 0;
};
using LPBranchInfoPtr = sparta::SpartaSharedPointer<LPBranchInfo>;

struct TageBranchInfo {
    bool     predValid = false;
    bool     actualTaken = false;
    
    uint32_t hitBank      = 0;
    uint32_t hitBankIndex = 0;
    uint32_t hitBankWay   = 0;
    uint64_t hitBankTag   = 0x0;
    int32_t  hitBankCtr   = 0;
    
    uint32_t altBank      = 0;
    uint32_t altBankIndex = 0;
    uint32_t altBankWay   = 0;
    uint64_t altBankTag   = 0x0;
    int32_t  altBankCtr   = 0;

    std::vector<uint32_t> tableIndices;
    std::vector<uint32_t> tableTags;
    
    uint32_t bimodalIndex = 0;

    bool scCandidate = false;
    bool scConsulted = false;
    uint32_t scThreshold = 0;
    int32_t  totalSum = 0;
    bool scUsed = false;

    bool tageSCPred = false;
    bool tagePred = false;
    sparta::memory::addr_t tagePredAddr = 0x0;

    bool altPred = false;
    sparta::memory::addr_t altPredAddr = 0x0;
    
    bool condBranch = false;
    bool indirectBranch = false;
    
    bool longestMatchPred = false;
    sparta::memory::addr_t longestMatchPredAddr = 0x0;
    
    bool pseudoNewAlloc = false;

    unsigned provider = -1;
    
    int32_t ctr = 0;
    bool    saturated = false;

    std::list<bool>::iterator gHistIter;
    uint64_t pathHist = 0x0;

    LPBranchInfoPtr lpred_bi = nullptr;
    SCBranchInfoPtr sc_bi = nullptr;

    sparta::memory::addr_t branchPC = 0x0;
};

inline std::ostream & operator<<(std::ostream & os, const TageBranchInfo & tage_bi) {
    return os << "Basic Block Start PC:"   << HEX16(tage_bi.branchPC)
                << " Pred Valid:"          << tage_bi.predValid
                << " Actual Taken:"        << tage_bi.actualTaken
                // << " Path Hist:"           << HEX16(tage_bi.pathHist)
                // << " Global Hist Dist:"    << tage_bi.gHistIter
                << " Hit Bank:"            << tage_bi.hitBank
                << " Hit Bank Index:"      << tage_bi.hitBankIndex
                << " Hit Bank Tag:"        << HEX8(tage_bi.hitBankTag)
                << " Alt Bank:"            << tage_bi.altBank
                << " Alt Bank Index:"      << tage_bi.altBankIndex
                << " Alt Bank Tag:"        << HEX8(tage_bi.altBankTag)
                << " Longest Match Pred:"  << tage_bi.longestMatchPred
                << " Longest Match Addr:"  << HEX16(tage_bi.longestMatchPredAddr)
                << " Alt Pred:"            << tage_bi.altPred
                << " Alt Pred Addr:"       << HEX16(tage_bi.altPredAddr)
                << " Bimodal Index:"       << tage_bi.bimodalIndex
                << " Predicted Taken:"     << tage_bi.tagePred
                << " Predicted Address:"   << HEX16(tage_bi.tagePredAddr)
                << " Provider:"            << tage_bi.provider
                << " Hit Bank Ctr:"        << tage_bi.hitBankCtr
                << " Alt Bank Ctr:"        << tage_bi.altBankCtr
                << " Pred Ctr:"            << tage_bi.ctr
                << " SC_Candidate:"        << tage_bi.scCandidate
                << " SC_Consulted:"        << tage_bi.scConsulted
                << " SC_Threshold:"        << tage_bi.scThreshold
                << " Total_Sum:"           << tage_bi.totalSum
                << " SC_Used:"             << tage_bi.scUsed
                << " SC_Pred:"             << ((tage_bi.sc_bi != nullptr) ? (tage_bi.sc_bi->scPred) : 0)
                << " SC_Sum:"              << ((tage_bi.sc_bi != nullptr) ? (tage_bi.sc_bi->scSum) : 0);
}
using TageBranchInfoPtr   = sparta::SpartaSharedPointer<TageBranchInfo>;

inline sparta::SpartaSharedPointerAllocator<TageBranchInfo> branch_info_allocator (1600, 1200);
inline sparta::SpartaSharedPointerAllocator<SCBranchInfo> sc_branch_info_allocator (1600, 1200);
inline sparta::SpartaSharedPointerAllocator<LPBranchInfo> lp_branch_info_allocator (3200, 1600);

}
