#include "ATAGE.hpp"
#include "CoreUtils.hpp"

namespace olympia
{

constexpr char ATAGE::name[];

ATAGE::ATAGE(sparta::TreeNode* node, const ATAGEParameterSet* p)
    : sparta::Unit(node),
      initialized_(false),

      // gen_ and dis_ are used for selecting the table at random
      // within allocating the entry in the g_table_ on a mis-predict
    //   gen_(std::random_device{}()),
    //   dis_(std::numeric_limits<int>::min(),
    //       std::numeric_limits<int>::max()),

      // Yaml parameters
      pred_enable_               (p->pred_enable),
      sc_enable_                 (p->sc_enable),
      nTagTables_                (p->nTagTables),
      nSCTables_                 (p->nSCTables),
      bimodalTableCounterBits_   (p->bimodalTableCounterBits),
      tagTableCounterBits_       (p->tagTableCounterBits),
      scTableCounterBits_        (p->scTableCounterBits),
      tageCtrUpperThreshold_     (p->tageCtrUpperThreshold),
      tageCtrLowerThreshold_     (p->tageCtrLowerThreshold),
      scThresholdMin_            (p->scThresholdMin),
      scThresholdMax_            (p->scThresholdMax),
      scThreshold_               (p->scThreshold),
    //   scaleFactor_               (nSCTables_*(uint32_t)(1<<(scTableCounterBits_-tagTableCounterBits_))),
      scaleFactor_               ((uint32_t)(1<<(scTableCounterBits_-tagTableCounterBits_))),
      tagTableUBits_             (p->tagTableUBits),
      maxHist_                 (p->maxHist),
      enable_global_hist_        (p->enable_global_hist),
      minHist_                   (p->minHist),
      enable_path_hist_          (p->enable_path_hist),
      pathHistBits_              (p->pathHistBits),
      tagTableTagWidths_         (p->tagTableTagWidths),
      logTagTableSizes_          (p->logTagTableSizes),
      logSCTableSizes_           (p->logSCTableSizes),
      tagTableHistLengths_       (determineHistLengths_(nTagTables_, maxHist_, minHist_, p->tagTableHistLengths)),
      scTableHistLengths_        (determineHistLengths_(nSCTables_, maxHist_, minHist_, p->scTableHistLengths)),
      tagTableAssociativity_     (p->tagTableAssociativity),
      tagTableIndexingGranularity_(p->tagTableIndexingGranularity),
      tagTableReplPolicy_        (p->tagTableReplPolicy),
      initialUResetTimerValue_   (p->initialUResetTimerValue),
      numUseAltOnNa_             (p->numUseAltOnNa),
      useAltOnNaBits_            (p->useAltOnNaBits),
      maxNumAlloc_               (p->maxNumAlloc),
      scThresholdUpdateCtr_      (p->scThresholdUpdateCtr),
      scThresholdUpdateStep_     (p->scThresholdUpdateStep),
      alwaysConsultSCGate_       (p->alwaysConsultSCGate),
      scCandidateSCGate_         (p->scCandidateSCGate),
      lowConfidenceSCGate_       (p->lowConfidenceSCGate),
      longestAndAltAgreeSCGate_  (p->longestAndAltAgreeSCGate),
      lastTableSCGate_           (p->lastTableSCGate),
      scOracle_                  (p->scOracle),
      scConfidentOracle_         (p->scConfidentOracle),
      use_ght_                   (p->use_ght),
      use_correct_pred_          (p->use_correct_pred),
      updateHist_scPred_         (p->updateHist_scPred),
      alloc_on_tage_mp_          (p->alloc_on_tage_mp),
      instShiftAmt_              (p->instShiftAmt),

      // Stats
      baseAltMatchProviderCorrect_(&unit_stat_set_,
         "baseAltMatchProviderCorrect",
         "Number of times ATAGE Alt Match is the base and it is the "
         "provider and the prediction is correct",
         sparta::Counter::COUNT_NORMAL),

      baseProviderCorrect_(&unit_stat_set_,
         "baseProviderCorrect",
         "Number of times there are no hits on the ATAGE tables and the "
         "base prediction is correct",
         sparta::Counter::COUNT_NORMAL),
      
      scConsultTageWrong_(&unit_stat_set_,
         "scConsultTageWrong",
         "Number of times SC was consulted for wrong TAGE pred ",
         sparta::Counter::COUNT_NORMAL),

      scConsultTageRight_(&unit_stat_set_,
         "scConsultTageRight",
         "Number of times SC was consulted for true TAGE pred ",
         sparta::Counter::COUNT_NORMAL),

      scMissedConsult_(&unit_stat_set_,
         "scMissedConsult",
         "Number of times SC was not consulted but TAGE prediction was wrong",
         sparta::Counter::COUNT_NORMAL),

      scMissedSaturatedConsult_(&unit_stat_set_,
         "scMissedSaturatedConsult",
         "Number of times SC was not consulted due to ctr saturation but TAGE prediction was wrong",
         sparta::Counter::COUNT_NORMAL),

      scMissedGatedConsult_(&unit_stat_set_,
         "scMissedGatedConsult",
         "Number of times SC was not consulted due to gates but TAGE prediction was wrong",
         sparta::Counter::COUNT_NORMAL),

      scTrueUse_(&unit_stat_set_,
         "scTrueUse",
         "Number of times SC was used when TAGE prediction was wrong",
         sparta::Counter::COUNT_NORMAL),

      scFalseUse_(&unit_stat_set_,
         "scFalseUse",
         "Number of times SC was used when TAGE prediction was correct",
         sparta::Counter::COUNT_NORMAL),

      scHelp_(&unit_stat_set_,
         "scHelp",
         "Number of times SC was helpful",
         sparta::Counter::COUNT_NORMAL),

      scHurt_(&unit_stat_set_,
         "scHurt",
         "Number of times SC was hurt",
         sparta::Counter::COUNT_NORMAL),

      scCandidates_(&unit_stat_set_,
         "scCandidates",
         "Number of times SC was a candidate",
         sparta::Counter::COUNT_NORMAL),

      scConsulted_(&unit_stat_set_,
         "scConsulted",
         "Number of times SC was consulted",
         sparta::Counter::COUNT_NORMAL),
      
      scNotConfident_(&unit_stat_set_,
         "scNotConfident",
         "Number of times SC was not confident",
         sparta::Counter::COUNT_NORMAL),

      scDisagree_(&unit_stat_set_,
         "scDisagree",
         "Number of times SC and fused prediction did not disagree",
         sparta::Counter::COUNT_NORMAL),

      scDisagreeCorrect_(&unit_stat_set_,
         "scDisagreeCorrect",
         "Number of times fused prediction disagreed with TAGE and was correct",
         sparta::Counter::COUNT_NORMAL),

      scDisagreeWrong_(&unit_stat_set_,
         "scDisagreeWrong",
         "Number of times fused prediction disagreed with TAGE and was wrong",
         sparta::Counter::COUNT_NORMAL),
      
      scThresholdIncrements_(&unit_stat_set_,
         "scThresholdIncrements",
         "Number of times SC threshold was incremented",
         sparta::Counter::COUNT_NORMAL),

      scThresholdDecrements_(&unit_stat_set_,
         "scThresholdDecrements",
         "Number of times SC threshold was decremented",
         sparta::Counter::COUNT_NORMAL),
      
      scUpdates_(&unit_stat_set_,
         "scUpdates",
         "Number of times SC was updated",
         sparta::Counter::COUNT_NORMAL),

      scProvider_(&unit_stat_set_,
         "scProvider",
         "Number of times SC was provider",
         sparta::Counter::COUNT_NORMAL),

      baseProvider_(&unit_stat_set_,
         "baseProvider",
         "Number of times base was provider",
         sparta::Counter::COUNT_NORMAL),
      
      baseAltMatchProvider_(&unit_stat_set_,
         "baseAltMatchProvider",
         "Number of times base as Alt was provider",
         sparta::Counter::COUNT_NORMAL),
      
      tageLongestMatchProvider_(&unit_stat_set_,
         "tageLongestMatchProvider",
         "Number of times ATAGE longest match was provider",
         sparta::Counter::COUNT_NORMAL),

      tageLongestMatchProviderCorrect_(&unit_stat_set_,
         "tageLongestMatchProviderCorrect",
         "Number of times ATAGE has longest match provider correct",
         sparta::Counter::COUNT_NORMAL),
      
      tageLongestMatchProviderWrong_(&unit_stat_set_,
         "tageLongestMatchProviderWrong",
         "Number of times ATAGE has longest match provider wrong",
         sparta::Counter::COUNT_NORMAL),
      
      tageAltMatchProvider_(&unit_stat_set_,
         "tageAltMatchProvider",
         "Number of times ATAGE as Alt Match was provider",
         sparta::Counter::COUNT_NORMAL),
      
      tageAltMatchProviderCorrect_(&unit_stat_set_,
         "tageAltMatchProviderCorrect",
         "Number of times ATAGE as Alt Match was provider",
         sparta::Counter::COUNT_NORMAL),
      
      tageAltMatchProviderWrong_(&unit_stat_set_,
         "tageAltMatchProviderWrong",
         "Number of times ATAGE as Alt Match was provider",
         sparta::Counter::COUNT_NORMAL),

      baseAltMatchProviderWrong_(&unit_stat_set_,
         "baseAltMatchProviderWrong",
         "Number of times ATAGE Alt Match is the base and it is the "
         "provider and the prediction is wrong",
         sparta::Counter::COUNT_NORMAL),

      baseProviderWrong_(&unit_stat_set_,
         "baseProviderWrong",
         "Number of times there are no hits on the ATAGE tables and the "
         "base prediction is wrong",
         sparta::Counter::COUNT_NORMAL),
      
      scPredCorrectWithAlt_(&unit_stat_set_,
         "scPredCorrectWithAlt",
         "Number of times there SC is wrong when alt is correct",
         sparta::Counter::COUNT_NORMAL),

      altMatchProviderWouldHaveHit_(&unit_stat_set_,
         "altMatchProviderWouldHaveHit",
         "Number of times ATAGE Longest Match is the provider, the "
         "prediction is wrong and Alt Match prediction was correct",
         sparta::Counter::COUNT_NORMAL),

      longestMatchProviderWouldHaveHit_(&unit_stat_set_,
         "longestMatchProviderWouldHaveHit",
         "Number of times ATAGE Alt Match is the provider, the "
         "prediction is wrong and Longest Match prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      tageWouldHaveHit_(&unit_stat_set_,
         "tageWouldHaveHit",
         "Number of times SC is the provider, the "
         "prediction is wrong and ATAGE prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForAltBase_(&unit_stat_set_,
         "scWouldHaveHitForAltBase",
         "Number of times ATAGE Alt Base is the provider, the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForAlt_(&unit_stat_set_,
         "scWouldHaveHitForAlt",
         "Number of times ATAGE Alt is the provider, the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForLongest_(&unit_stat_set_,
         "scWouldHaveHitForLongest",
         "Number of times ATAGE Longest is the provider, the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForLastTable_(&unit_stat_set_,
         "scWouldHaveHitForLastTable",
         "Number of times ATAGE Last Table is the provider, the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForBase_(&unit_stat_set_,
         "scWouldHaveHitForBase",
         "Number of times ATAGE Base is the provider, the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),
      
      scWouldHaveHitForSaturated_(&unit_stat_set_,
         "scWouldHaveHitForSaturated",
         "Number of times ATAGE Ctr is saturated, but the "
         "prediction is wrong and SC prediction was correct",
         sparta::Counter::COUNT_NORMAL),

      allocateOnFlush_(&unit_stat_set_,
         "allocateOnFlush",
         "Number of times ATAGE Tables got allcoated",
         sparta::Counter::COUNT_NORMAL),

      uResetCounter_(&unit_stat_set_,
         "uResetCounter",
         "Number of times ATAGE Tables ubit got reset",
         sparta::Counter::COUNT_NORMAL),
      
      sizeInBits_(&unit_stat_set_,
         "sizeInBits",
         "Total bits of ATAGE predictor",
         sparta::Counter::COUNT_LATEST),

      // Histories for Tage
      tageHistory_(maxHist_, coreutils::getMaxInflightPreds(node) + coreutils::getMaxInflightBranches(node),
                   nTagTables_, nSCTables_,
                   logTagTableSizes_, logSCTableSizes_,
                   tagTableHistLengths_, scTableHistLengths_) {
 
    if(pred_enable_) {
        
        // Get the LoopPred
        lpred_ = getContainer()->getParent()->getChild("lpred")->getResourceAs<olympia::LoopPred>();

        // Initialize the ATAGE module
        init_();

        // Counters for each table
        conflicted_evictions_.resize(nTagTables_ + 1);
        flushAlloc_.resize(nTagTables_ + 1);
        longestMatchProvider_.resize(nTagTables_ + 1);
        altMatchProvider_.resize(nTagTables_ + 1);

        altMatchProviderCorrect_.resize(nTagTables_ + 1);
        altMatchProviderWrong_.resize(nTagTables_ + 1);

        longestMatchProviderCorrect_.resize(nTagTables_ + 1);
        longestMatchProviderWrong_.resize(nTagTables_ + 1);

        for (uint32_t i = 0; i <= nTagTables_; ++i) {

            auto counter = new sparta::Counter(&unit_stat_set_,
                                                "flushAlloc_" + std::to_string(i),
                                                "Number of times ATAGE Tables got allcoated",
                                                sparta::Counter::COUNT_NORMAL);
            flushAlloc_[i] = counter;

            auto counter1 = new sparta::Counter(&unit_stat_set_,
                                                "longestMatchProvider_" + std::to_string(i),
                                                "Number of times ATAGE Bank matched the longest",
                                                sparta::Counter::COUNT_NORMAL);
            longestMatchProvider_[i] = counter1;

            auto counter2 = new sparta::Counter(&unit_stat_set_,
                                                "altMatchProvider_" + std::to_string(i),
                                                "Number of times ATAGE Tables matched the atlernate",
                                                sparta::Counter::COUNT_NORMAL);
            altMatchProvider_[i] = counter2;

            auto counter3 = new sparta::Counter(&unit_stat_set_,
                                                "altMatchProviderCorrect_" + std::to_string(i),
                                                "Number of times ATAGE Alt Match is the provider and the "
                                                "prediction is correct",
                                                sparta::Counter::COUNT_NORMAL);

            altMatchProviderCorrect_[i] = counter3;

            auto counter4 = new sparta::Counter(&unit_stat_set_,
                                                "altMatchProviderWrong_" + std::to_string(i),
                                                "Number of times ATAGE Alt Match is the provider and the "
                                                "prediction is wrong",
                                                sparta::Counter::COUNT_NORMAL);

            altMatchProviderWrong_[i] = counter4;

            auto counter5 = new sparta::Counter(&unit_stat_set_,
                                                "longestMatchProviderCorrect_" + std::to_string(i),
                                                "Number of times ATAGE Longest Match is the provider and the "
                                                "prediction is correct",
                                                sparta::Counter::COUNT_NORMAL);

            longestMatchProviderCorrect_[i] = counter5;

            auto counter6 = new sparta::Counter(&unit_stat_set_,
                                                "longestMatchProviderWrong_" + std::to_string(i),
                                                "Number of times ATAGE Longest Match is the provider and the "
                                                "prediction is wrong",
                                                sparta::Counter::COUNT_NORMAL);

            longestMatchProviderWrong_[i] = counter6;

            auto counter7 = new sparta::Counter(&unit_stat_set_,
                                                "conflicted_evictions_" + std::to_string(i),
                                                "Number of times ATAGE Tables got conflict while allocating a new entry",
                                                sparta::Counter::COUNT_NORMAL);
            conflicted_evictions_[i] = counter7;
        }
    }

    sizeInBits_ = getSizeInBits_();
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------

std::vector<uint16_t> ATAGE::determineHistLengths_(uint32_t nTables, uint32_t gHistBits, uint32_t minHist,
                                                  std::vector<uint16_t> histLengths) const {
   // Check if histLenths is correctly sized
   sparta_assert((histLengths.size() == nTables+1) || (histLengths.empty()), "Invalid history lengths vector");

   // Determine history lengths for each ATAGE table if not sepcified
   if (histLengths.empty() && nTables != 0) {

       histLengths.resize(nTables+1, 0x0);
       histLengths[1] = minHist;
       histLengths[nTables] = gHistBits;
       for (uint32_t i = 2; i <= nTables; i++) {
           histLengths[i] = (int) (((double) minHist_ *
                                       pow ((double) (gHistBits) / (double) minHist,
                                       (double) (i - 1) / (double) ((nTables- 1)))) + 0.5);
       }
   }

   return histLengths;
}

void ATAGE::init_()
{
    if (initialized_) {
       return;
    }

    sc_inc_ctr_ = scThresholdUpdateCtr_;
    sc_dec_ctr_ = scThresholdUpdateCtr_;

    // Current method for periodically resetting the u counter bits only
    // works for 1 or 2 bits
    // Also make sure that it is not 0
    sparta_assert(tagTableUBits_ <= 2 && (tagTableUBits_ > 0),
                  "U counter bits must be > 0  and <= 2");

    uResetTimer_ = initialUResetTimerValue_;
    uResetTimerEnable_ = (uResetTimer_ == 0) ? false : true;

    sparta_assert(maxHist_ >= minHist_,
                  "History buffer size must be greater than 2x max history");

    useAltPredForNewlyAllocated_.resize(numUseAltOnNa_, 0);

    sparta_assert(tagTableTagWidths_.size() == (nTagTables_+1),
                  "Tag table Tag widths must be equal to nTagTables_+1");
    sparta_assert(logTagTableSizes_.size() == (nTagTables_+1),
                  "Log Tag table sizes must be equal to nTagTables_+1");
    sparta_assert(logSCTableSizes_.size() == (nSCTables_+1),
                  "Log SC table sizes must be equal to nSCTables_+1");

    // First entry is for the Bimodal table and it is untagged in this
    // implementation
    sparta_assert(tagTableTagWidths_[0] == 0,
                  "First entry in tagTableTagWidths_ must be 0, untagged");

    const uint64_t bimodalTableSize = 1ULL << logTagTableSizes_[0];
    btable_.assign(bimodalTableSize, TageEntry(tagTableIndexingGranularity_));
    
    // 0th table is bimodal
    g_table_.resize(nTagTables_+1);
    g_table_[0] = nullptr;
    for (uint32_t i = 1; i <= nTagTables_; ++i) {
        auto repl_policy = setReplPolicy_(tagTableReplPolicy_, i);
        g_table_[i] = std::make_unique<TageCacheFuncModel<TageEntry>>(
                        getContainer(),
                        (tagTableIndexingGranularity_ * tagTableAssociativity_[i] * (1 << logTagTableSizes_[i])) >> 10,
                        tagTableIndexingGranularity_,
                        *repl_policy,
                        "tage_table_" + std::to_string(i));
    }

    tagTableIndices_.resize(nTagTables_+1, 0x0);
    tableTags_.resize(nTagTables_+1, 0x0);

    sc_table_.resize(nSCTables_+1);
    for (uint32_t i = 1; i <= nSCTables_; ++i) {
        sc_table_[i].assign((1 << logSCTableSizes_[i]), TageEntry(tagTableIndexingGranularity_));
    }

    scTableIndices_.resize(nSCTables_ + 1, 0x0);

    initialized_ = true;
}

// ===================================================================
// Main interfaces
// ===================================================================
std::tuple<bool, TageBranchInfoPtr>
ATAGE::predict_dir(Addr pc, bool cond_branch, bool is_backward,
                   const bool actual_taken, const bool ght_pred) {
    if (!pred_enable_) {
        return {false, nullptr};
    }
    ILOG("Lookup branch: " << HEX16(pc) << " is_conditional: " << cond_branch);

    bool pred_taken = true;
    bool pred_update = true;
    bool tage_sc_prediction = true;

    // Members are initialized to 0, which is valid value.
    // Use it carefully
    const TageBranchInfoPtr& bp_info = sparta::allocate_sparta_shared_pointer<TageBranchInfo>(branch_info_allocator);

    bp_info->branchPC = pc;
    bp_info->actualTaken = actual_taken;
    bp_info->condBranch = cond_branch;
    bp_info->indirectBranch = false;

    // Checkpointing histories
    bp_info->pathHist = tageHistory_.pathHist;

    // Compute indices and tags for all TAGE tables using PC, GHR, and path history
    calculateIndicesAndTags_(bp_info, pc);
    
    // Get Loop Pred
    auto [lpred_prediction, loopPred_bi] = lpred_->predict(pc, cond_branch, is_backward);

    // Update bp_info
    bp_info->lpred_bi = loopPred_bi;

    if (cond_branch) {
        // This is a conditional branch — begin prediction process
        bp_info->predValid = true; // Mark the prediction as valid

        // Compute bimodal index for fallback prediction if bimodal is base predictor
        if (!use_ght_) {
            bp_info->bimodalIndex = bindex_(pc);
        }

        // Search for matching entries in TAGE tables
        findMatchingBanks_(bp_info);

        // Compute the actual TAGE prediction based on matching entries
        computeTagePrediction_(bp_info, ght_pred);

        // If statistical correction is enabled, apply it to refine the prediction
        if (sc_enable_) {
            applyStatisticalCorrection_(pc, bp_info, actual_taken);
        }

        // Record TAGE+SC prediction
        tage_sc_prediction = bp_info->scUsed ? bp_info->tageSCPred : bp_info->tagePred;

        if (loopPred_bi->pred_valid) {
            // If the loop predictor has a valid prediction, use it
            pred_taken = lpred_prediction;        // Use loop predictor's prediction
            pred_update = pred_taken;
            bp_info->provider = LOOP_PREDICTOR;   // Set provider to loop predictor
        } else {
            // Loop predictor is not valid — fall back to TAGE prediction
            // Final prediction: use statistical correction if enabled, otherwise use TAGE prediction
            pred_taken = tage_sc_prediction;
            pred_update = updateHist_scPred_ ? tage_sc_prediction : bp_info->tagePred;
        }

        // Override the prediction with correct TAGE prediction if loop predictor is wrong 
        // and use_correct_pred_ is enabled
        if (use_correct_pred_ &&
            bp_info->provider == LOOP_PREDICTOR &&
            lpred_prediction != actual_taken &&
            tage_sc_prediction == actual_taken) {
            
            ILOG("Overriding loop predictor prediction with correct TAGE prediction for PC: " << HEX16(pc));
            pred_taken = tage_sc_prediction;
            pred_update = updateHist_scPred_ ? tage_sc_prediction : bp_info->tagePred;
        }
    }

    // Speculative update of the histories at the time of making prediction
    updateHistories_(pc, pred_update);

    // Checkpointing GlobalHistory Iterator
    bp_info->gHistIter = tageHistory_.gHist.getLastIter();

    DLOG("Tage BI : " << *bp_info);
    ILOG("Lookup bb_start_pc: " << HEX16(pc) << " -> Prediction: " << pred_taken);

    return {pred_taken, bp_info};
}

std::tuple<Addr, TageBranchInfoPtr> ATAGE::predict_addr(Addr pc, bool indirect_branch, Addr btb_target_addr, bool ltage_prediction) {
    sparta_assert(false, "Indirect ATAGE target address prediction not yet implemented!");
    return {0x0, nullptr};
}

void ATAGE::update_loopPred(const InstPtr& branch_inst) {
    // in-order loop pred update 
    lpred_->update(branch_inst);
}

void ATAGE::condBranchSCUpdate_(Addr branch_pc, bool taken, const SCBranchInfoPtr& bi) {
    if (bi == nullptr) {
        DLOG("No update to SC");
        return;
    }

    scUpdates_++;
    for (uint32_t i = 1; i <= nSCTables_; ++i) {
        ctrUpdate_(sc_table_[i][bi->scIndices[i]].ctr, taken, scTableCounterBits_);
    } 
}

SCBranchInfoPtr ATAGE::predict_sc_dir_(Addr pc) {

    ILOG("Lookup branch: " << HEX16(pc));

    // Members are initialized to 0, which is valid value.
    // Use it carefully
    const SCBranchInfoPtr& bp_info = sparta::allocate_sparta_shared_pointer<SCBranchInfo>(sc_branch_info_allocator);

    // Set prediction as valid
    bp_info->scPredValid = true;

    // Calculates the indices for this BB start PC,
    // Based on GHR and path history for all the tables
    calculateSCIndices_(pc);
    
    // look up all the tables and collect a scSum
    // TODO: scTableIndices_[i] should be local
    for (int i = 1; i <= nSCTables_; ++i) {
        const int32_t scCtr = sc_table_[i][scTableIndices_[i]].ctr;
        // scCtr = (scCtr >= 0) ? (scCtr+1) : scCtr;
        
        bp_info->scSum += scCtr;
    }

    // Copy all the indices, to be used at update time
    bp_info->scIndices = scTableIndices_;
    
    // predict taken if scSum is positive or 0
    bp_info->scPred = (bp_info->scSum >= 0);

    ILOG("SC Lookup bb_start_pc: " << HEX16(pc) << "SUM: " << bp_info->scSum << " -> Prediction: " << bp_info->scPred);
    return bp_info;
}

void ATAGE::update_tage(const InstPtr& branch_inst, bool flushed) {

    if (!pred_enable_) {
        return;
    }

    sparta_assert(branch_inst,"Can not update null inst");
    sparta_assert(branch_inst->getTageBranchInfo(),"Can not update null BranchInfo");

    const Addr& bb_start_pc = branch_inst->getBasicBlockStartPC();
    const bool& taken       = branch_inst->isTakenBranch();

    const bool& condBranch = branch_inst->isCondBranch();

    TageBranchInfoPtr tage_info  = branch_inst->getTageBranchInfo();
    LPBranchInfoPtr   lpred_info = branch_inst->getLPBranchInfo();
    SCBranchInfoPtr   sc_info    = branch_inst->getSCBranchInfo();

    if (flushed) {
        // This restores the global history and path history
        DLOG("[FLUSHED] Tage BI : " << *tage_info);
        restoreHistories_(tage_info);
        
        // restore the checkpoint in livepred queue for loop predictor
        lpred_->flush(lpred_info);
    }
    else {
        DLOG("[UPDATE] Tage BI : " << *tage_info);
    }

    if (condBranch) {
        DLOG("Updating tables for bb_start_pc: " << HEX16(bb_start_pc) << "; taken = " << taken);

        updateTAGEStats_(taken, tage_info);
        condBranchTAGEUpdate_(bb_start_pc, taken, tage_info);
        
        // Gate the updates to SC
        if (updateSC_(tage_info, taken)) { 
            condBranchSCUpdate_(bb_start_pc, taken, sc_info);
        }
    }

    // This needs to be done after the update to the tables is done.
    // Update to the tables need the history that was seen by the instruction
    // that is causing  the flush.
    if (flushed) {
        // Updates the histories based on this outcome the global history and path history
        updateHistories_(bb_start_pc, taken);
    }
}

// -----------------------HELPER FUNCTIONS----------------------------
// -------------------------------------------------------------------

void ATAGE::dec_SCThreshold_() {
    if (sc_dec_ctr_ == 0) {
        scThreshold_ = std::max((int32_t)scThresholdMin_, (int32_t)(scThreshold_ - scThresholdUpdateStep_));
        ++scThresholdDecrements_;

        sc_dec_ctr_ = scThresholdUpdateCtr_;
    }
    else {
        --sc_dec_ctr_;
    }
}

void ATAGE::inc_SCThreshold_() {
    if (sc_inc_ctr_ == 0) {
        scThreshold_ = std::min((int32_t)scThresholdMax_, (int32_t)(scThreshold_ + scThresholdUpdateStep_));
        ++scThresholdIncrements_;

        sc_inc_ctr_ = scThresholdUpdateCtr_;
    }
    else {
        --sc_inc_ctr_;
    }
}

// This function returns true if SC tables aresupposed to be updated, false otherwise
// It also updates the SC threshold based on whether SC was used or consulted 
// and whether it was correct or not.
bool ATAGE::updateSC_(const TageBranchInfoPtr& tage_bi, bool taken) {
    
    const auto& sc_info = tage_bi->sc_bi;
    if (!sc_info || !sc_enable_) { return false; }

    const bool sc_pred_correct = (tage_bi->tageSCPred == taken);
    const bool tage_pred_correct = (tage_bi->tagePred == taken);

    // If SC is used and it is correct, then update threshold to help SC to be used more often
    // if not correct, update threshold to help SC to be used less often
    if (tage_bi->scUsed) {
        updateSCThresholdWhenUsed_(sc_pred_correct);
        return true;
    }

    // SC must have been consulted (SC sum computed), not necessarily used.
    if (tage_bi->scConsulted) {
        updateSCThresholdWhenConsulted_(sc_pred_correct, tage_pred_correct);
        return true;
    }
    
    // If SC is not consulted, but it is a candidate, then update it as well to 
    // help it become useful in the future. 
    if (tage_bi->scCandidate) { return true; }
    
    return false;
}

void ATAGE::updateSCThresholdWhenUsed_(bool sc_pred_correct) {
    // Update threshold based on SC prediction correctness when SC is actually used
    if (!sc_pred_correct) {
        inc_SCThreshold_(); 
    } else {
        dec_SCThreshold_();
    }
}

void ATAGE::updateSCThresholdWhenConsulted_(bool sc_pred_correct, bool tage_pred_correct) {
    // If SC is wrong and TAGE is also wrong, then update SC
    // Don't update Threshold.
    if (!sc_pred_correct && !tage_pred_correct) { return; }

    // If SC is correct and TAGE is wrong, then update threshold to 
    // help SC to be used more often
    if (sc_pred_correct && !tage_pred_correct) { 
        dec_SCThreshold_(); 
    }
}

void ATAGE::GHR::rebuildAllCompressedHistories_() {

    if (HASH_IMPL == 1) {
        // Rebuild all of the compressed histories for tag tables
        for (int idx = 1; idx <= 2 * nTagTables_; ++idx) {
            tag_compressed_hist_[idx] = computeCompressedGlobalHistory_(tag_in_size_[idx], tag_out_size_[idx]);
        }

        // Rebuild all of the compressed histories for SC tables
        for (int idx = 1; idx <= 2 * nSCTables_; ++idx) {
            sc_compressed_hist_[idx] = computeCompressedGlobalHistory_(sc_in_size_[idx], sc_out_size_[idx]);
        }
    }
}

void ATAGE::restoreHistories_(const TageBranchInfoPtr& bp_info) {

    sparta_assert(bp_info, "Why is the bp_info null??");

    DLOG("Restoring branch info: "   << HEX16(bp_info->branchPC)
                << "- PathHistory: " << HEX16(bp_info->pathHist));

    // RESTORE PATH HISTORIES
    tageHistory_.pathHist = bp_info->pathHist;

    // RESTORE GLOBAL HISTORIES
    DLOG("SPEC_GHR size = " << tageHistory_.gHist.getSpecHistSize());
    tageHistory_.gHist.flushAndRestore(bp_info->gHistIter);
    DLOG("SPEC_GHR size = " << tageHistory_.gHist.getSpecHistSize());
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
void ATAGE::updateHistories_(Addr branch_pc, bool taken) {

    DLOG("Updating histories with branch: " << HEX16(branch_pc)
                                   << "; taken?: " << taken
                                << ", path Hist: " << HEX16(tageHistory_.pathHist));

    // UPDATE PATH HISTORIES
    // [TODO] : make the path history recording parametrizable
    //          with n bits per branch_pc
    uint8_t pathbit = ((branch_pc >> instShiftAmt_) & 0x1);
    tageHistory_.pathHist = (tageHistory_.pathHist << 1) | pathbit;
    //tageHistory_.pathHist.push(std::static_cast<bool>(pathbit));

    // UPDATE BRANCH HISTORIES
    tageHistory_.gHist.push(taken);
    DLOG("SPEC_GHR size = " << tageHistory_.gHist.getSpecHistSize());

    if (HASH_CHECK) {
        DLOG("After push. ghr:" << HEX16(tageHistory_.gHist.getGhr64()));
        for (int idx = 1; idx <= 2 * nTagTables_; ++idx) {
            const int bank = idx <= nTagTables_ ? idx : idx - nTagTables_;
            const int in_size = tagTableHistLengths_[bank];
            const int out_size = logTagTableSizes_[bank] - (idx <= nTagTables_ ? 0 : 1);
            const uint64_t impl0 = get_compressed_global_history_(in_size, out_size);
            const uint64_t impl1 = tageHistory_.gHist.getTagCompressedGlobalHistory(idx);
            DLOG("After push. idx:" << idx << " impl0:" << HEX16(impl0) << " impl1:" << HEX16(impl1));
            sparta_assert(impl1 == impl0, "After push. idx:" << idx << " impl0:" << HEX16(impl0) << " impl1:" << HEX16(impl1));
        }
    }

    // DLOG("Updated gHist:");
    // for (uint32_t i = 0; i < maxHist_; ++i) {
    //     DLOG("gHist[" << i << "] = " << tageHistory_.gHist[i]);
    // }
}

// -------------------------------------------------------------------
// Get the Bi-Modal table index for a given branch PC
// -------------------------------------------------------------------
int ATAGE::bindex_(Addr pc_in) const {
    return ((pc_in >> instShiftAmt_) & ((1ULL << (logTagTableSizes_[0])) - 1));
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
uint64_t ATAGE::get_compressed_global_history_(uint32_t inSize, uint32_t outSize) const {
    /*
    Compress global history of last 'inSize' branches into 'outSize' by wrapping the history
    */
    uint64_t compressed_history = 0; // Stores final compressed history
    uint64_t temporary_history = 0; // Temorarily stores some bits of history
    uint64_t compressed_history_length = outSize;

    // uint32_t ghr_size = tageHistory_.gHist.size();
    // uint32_t start    = ghr_size - 1;

    uint32_t compressed_bit_num = 0;
    for (uint32_t i = 0; (i < inSize); ++i) {

        if (SPARTA_EXPECT_FALSE(compressed_bit_num == compressed_history_length))
        {
            compressed_history ^= temporary_history; // XOR current segment into the compressed history
            temporary_history = 0;
            compressed_bit_num = 0;
        }

        if (HASH == 0) {
            temporary_history = (temporary_history << 1) | tageHistory_.gHist.at(i); // Build history bit vector
        } else if (HASH == 1) {
            temporary_history |= tageHistory_.gHist.at(i) << compressed_bit_num; // Build history bit vector
        } else if (HASH == 2) {
            temporary_history |= tageHistory_.gHist.at(i) << (outSize - 1 - compressed_bit_num); // Build history bit vector
        }
        ++compressed_bit_num;
    }
    compressed_history ^= temporary_history;
    return compressed_history;
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
uint64_t ATAGE::get_path_history_hash_(uint32_t bank) const {

    uint64_t A = tageHistory_.pathHist;
    uint32_t history_length = ((uint32_t)tagTableHistLengths_[bank] > pathHistBits_) ? pathHistBits_ : tagTableHistLengths_[bank];

    int A1, A2;

    A = A & ((1ULL << history_length) - 1);
    A1 = (A & ((1ULL << logTagTableSizes_[bank]) - 1));
    A2 = (A >> logTagTableSizes_[bank]);
    A2 = ((A2 << bank) & ((1ULL << logTagTableSizes_[bank]) - 1))
       + (A2 >> (logTagTableSizes_[bank] - bank));
    A = A1 ^ A2;
    A = ((A << bank) & ((1ULL << logTagTableSizes_[bank]) - 1))
      + (A >> (logTagTableSizes_[bank] - bank));
    return (A);
}

// -------------------------------------------------------------------
// gindex computes a full hash of pc, ghist and pathHist
// ------------------------------------------------------------------
uint32_t ATAGE::gindex_(Addr pc, int bank) const {

    const uint64_t shiftedPc = pc >> instShiftAmt_;
    uint64_t index;

    if (enable_global_hist_ && enable_path_hist_) {
        index = shiftedPc ^
                (shiftedPc >> ((int) abs(logTagTableSizes_[bank] - bank) + 1)) ^
                (HASH_IMPL == 1 ? tageHistory_.gHist.getTagCompressedGlobalHistory(bank) : get_compressed_global_history_(tagTableHistLengths_[bank], logTagTableSizes_[bank])) ^
                get_path_history_hash_(bank);
    }
    else if (enable_path_hist_) {
        index = shiftedPc ^
                (shiftedPc >> ((int) abs(logTagTableSizes_[bank] - bank) + 1)) ^
                get_path_history_hash_(bank);
    }
    else if (enable_global_hist_) {
        index = shiftedPc ^
                (shiftedPc >> ((int) abs(logTagTableSizes_[bank] - bank) + 1)) ^
                (HASH_IMPL == 1 ? tageHistory_.gHist.getTagCompressedGlobalHistory(bank) : get_compressed_global_history_(tagTableHistLengths_[bank], logTagTableSizes_[bank]));
    }
    else {
        index = shiftedPc ^
                (shiftedPc >> ((int) abs(logTagTableSizes_[bank] - bank) + 1));
    }

    return (index & ((1ULL << (logTagTableSizes_[bank])) - 1));
}

// -------------------------------------------------------------------
// SC Index computes a full hash of pc and ghist
// ------------------------------------------------------------------
uint32_t ATAGE::sc_index_(Addr pc, int bank) const {

    const uint64_t shiftedPc = pc >> instShiftAmt_;

    uint64_t index = shiftedPc ^
            (shiftedPc >> ((int) abs(logSCTableSizes_[bank] - bank) + 1)) ^
            (HASH_IMPL == 1 ? tageHistory_.gHist.getSCCompressedGlobalHistory(bank) : get_compressed_global_history_(scTableHistLengths_[bank], logSCTableSizes_[bank]));
            get_path_history_hash_(bank);

    return (index & ((1ULL << (logSCTableSizes_[bank])) - 1));
}

// -------------------------------------------------------------------
// Tag computation
// -------------------------------------------------------------------
uint32_t ATAGE::gtag_(Addr pc, int bank) const {

    uint64_t tag;

    if (enable_global_hist_) {
        tag = (pc >> instShiftAmt_) ^
                (HASH_IMPL == 1 ? tageHistory_.gHist.getTagCompressedGlobalHistory(bank) : get_compressed_global_history_(tagTableHistLengths_[bank], logTagTableSizes_[bank])) ^
                (HASH_IMPL == 1 ? tageHistory_.gHist.getTagCompressedGlobalHistory(bank + nTagTables_) : get_compressed_global_history_(tagTableHistLengths_[bank], logTagTableSizes_[bank]-1));
    }
    else {
        tag = (pc >> instShiftAmt_);
    }

    return (tag & ((1ULL << tagTableTagWidths_[bank]) - 1));
}

// -------------------------------------------------------------------
// Up-down saturating counter
// -------------------------------------------------------------------
// [TODO] : update the method for precomputed nbits argument?
template<typename T>
void ATAGE::ctrUpdate_(T& ctr, bool taken, uint32_t nbits) {

    sparta_assert((uint32_t)nbits <= sizeof(T) << 8,
                        "CTRUPdate: nbits exceeds number of bits in the template type, ctr");
    
    if (taken) {
        if (ctr < ((1 << (nbits - 1)) - 1)) {
            ctr++;
        }
    } else {
        if (ctr > -(1 << (nbits - 1))) {
            ctr--;
        }
    }
}

// -------------------------------------------------------------------
// Up-down unsigned saturating counter
// -------------------------------------------------------------------
void ATAGE::unsignedCtrUpdate_(uint8_t & ctr, bool up, unsigned nbits) {
    sparta_assert(nbits <= sizeof(uint8_t) << 3,
       "unsigned CTRUpdate: nbits exceeds number of bits in uint8_t");

    if (up) {
        if (ctr < ((1 << nbits) - 1)) {
            ctr++;
        }
    } else {
        if (ctr) {
            ctr--;
        }
    }
}

// -------------------------------------------------------------------
// Bimodal prediction
// -------------------------------------------------------------------
bool ATAGE::getBimodalPred_(uint32_t index) const {

    return (btable_[index].ctr >= 0) ? true : false;
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
void ATAGE::calculateIndicesAndTags_(const TageBranchInfoPtr& bi, Addr branch_pc) {

    // computes the table addresses and the partial tags
    for (uint32_t i = 1; i <= nTagTables_; i++) {
        tagTableIndices_[i] = gindex_(branch_pc, i);
        tableTags_[i] = gtag_(branch_pc, i);
    }

    // Store indices and tags in the branch info for later use during allocation
    bi->tableIndices.resize(nTagTables_+1, 0);
    bi->tableIndices = tagTableIndices_;

    bi->tableTags.resize(nTagTables_+1, 0);
    bi->tableTags = tableTags_;
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------

bool ATAGE::isTagePredLowConfidence_(const TageBranchInfoPtr& bi, const bool actual_taken) {

    // CHECK 1: If the provider is not from a tagged table, then it is not low confidence
    if (!isTaggedTableProvider_(bi)) {
        return false; // GShare prediction is not considered low confidence
    }

    // CHECK 2: For saturated counter condition (high confidence signal)
    if (isCtrSaturated_(bi->ctr, tagTableCounterBits_)) {
        bi->saturated = true;
        if (bi->tagePred != actual_taken) { 
            ++scMissedSaturatedConsult_;
            ++scMissedConsult_;
        }
        return false; // NOT low confidence when saturated
    }

    // CHECK 3: Conditions that indicate low confidence
    const bool sc_candidate = scCandidateSCGate_ && bi->scCandidate;

    const bool tage_low_confidence = lowConfidenceSCGate_
                                     && isCtrLowConfidence_(bi->ctr);

    const bool longest_alt_disagree = longestAndAltAgreeSCGate_
                                      && (bi->longestMatchPred != bi->altPred);

    const bool last_table = lastTableSCGate_ 
                            && bi->hitBank == nTagTables_ 
                            && bi->provider == TAGE_LONGEST_MATCH;

    const bool consult_sc = (sc_candidate 
                            || tage_low_confidence 
                            || longest_alt_disagree 
                            || last_table 
                            || alwaysConsultSCGate_);

    if (!consult_sc) {
        if (bi->tagePred != actual_taken) {
            ++scMissedGatedConsult_; 
            ++scMissedConsult_;
        }
    }

    // Return true if any low confidence condition is met
    return consult_sc;
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
void ATAGE::calculateSCIndices_(Addr branch_pc) {

    // computes the table addresses and the partial tags
    for (uint32_t i = 1; i <= nSCTables_; ++i) {
        scTableIndices_[i] = sc_index_(branch_pc, i);
    }
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
unsigned ATAGE::getUseAltIdx_(const TageBranchInfoPtr& bp_info) {

    // There are numHistoryTables number of counter on the ATAGE implementation
    if (numUseAltOnNa_ == nTagTables_) {
        return bp_info->hitBank;
    }
    else if (numUseAltOnNa_ == 1) {
        return 0;
    }
    else {
        sparta_assert(false, "What index do I return for the useAltOnNA??");
    }
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
void ATAGE::resetUCtr_(uint8_t & u) {
    u >>= 1;
}

void ATAGE::handleUsefulBitReset_() {
    // [STEP 4] : decrement the counter for reset
    --uResetTimer_;

    // [STEP 5] : reset the useful bits and counter if counter has reached 0
    if (uResetTimer_ == 0) {
        for (uint32_t i = 1; i <= nTagTables_; ++i) {
            
            uint32_t num_sets = (1ULL << logTagTableSizes_[i]);
            for (uint32_t j = 0; j < num_sets; ++j) {
            
                auto& set = g_table_[i]->getCacheSetAtIndex(j);
                for (auto &way : set) {
                    resetUCtr_(way.u);
                    resetSCbit_(way.is_sc_entry);
                }
            }
        }
        
        ++uResetCounter_;
        uResetTimer_ = initialUResetTimerValue_;
    }
}

void ATAGE::allocateEntries_(Addr branch_pc, bool taken, const TageBranchInfoPtr& bi) {
    
    ++allocateOnFlush_;

    // [STEP 3.1] : is there some "unuseful" or less "useful" entry to allocate?
    uint32_t min = (1 << tagTableUBits_) - 1;
    uint32_t min_table = (bi->hitBank == nTagTables_) ? nTagTables_ : (bi->hitBank + 1);
    uint32_t min_table_index = 0;
    uint32_t min_way_id = 0;

    // Find the minimum u bit
    for (uint32_t i = nTagTables_; i >= bi->hitBank + 1; --i) {
    
        const uint32_t table_index = bi->tableIndices[i];
        auto set = g_table_[i]->getCacheSetAtIndex(table_index);

        for (const auto& way : set) {
            if (way.u <= min) {
                min = way.u;
                min_table = i;
                min_table_index = table_index;
                min_way_id = way.getWay();
            }
        }
    }

    // Grab the minimum ubit entry
    auto tage_entry = g_table_[min_table]->getItemAtIndexWay(min_table_index, min_way_id);
    
    // [STEP 3.2] : No entry available, forces one to be available
    if (min > 0 && min_table <= nTagTables_) {
        ++(*conflicted_evictions_[min_table]);
        tage_entry.u = 0;
        DLOG("Forced g_table_[" << min_table << "][" << min_table_index << "].u=0 for bb_start_pc: " << HEX16(branch_pc));
    }
    g_table_[min_table]->touchLRU(tage_entry);
    DLOG ("Found min_table:" << min_table << " index:" << min_table_index << " way:" << min_way_id);
    
    // [STEP 3.3] : Allocate entries
    unsigned numAllocated = 0;
    for (uint32_t i = min_table; i <= nTagTables_; ++i) {
        
        // We generate the index again for the case of more than one allocations
        const uint32_t table_index = bi->tableIndices[i];
        auto& tage_entry = g_table_[i]->getLineForReplacementWithInvalidCheck(table_index);
        
        if (tage_entry.u == 0) {
            DLOG("Allocating entry in g_table_[" << i << "][" << table_index << "] for bb_start_pc: " << HEX16(branch_pc));

            tage_entry.tage_tag = bi->tableTags[i];
            tage_entry.ctr = taken ? 0 : -1;
            
            // Allocate a new tage entry
            if (!tage_entry.isValid()) {
                g_table_[i]->allocateWithMRUUpdate(tage_entry);
            }
            // Update the existing tage entry
            else {
                g_table_[i]->touchMRU(tage_entry);
            }
        }

        ++numAllocated;
        ++(*flushAlloc_[i]);
        if (numAllocated == maxNumAlloc_) break;
    }
}

void ATAGE::updateBimodalPrediction_(Addr branch_pc, bool taken, const TageBranchInfoPtr& bi, bool& alloc) {

    // Update the bimodal table counter
    DLOG("Updating btable_[" << bi->bimodalIndex << "] for basic block PC = " << HEX16(branch_pc));
    ctrUpdate_(btable_[bi->bimodalIndex].ctr, taken, bimodalTableCounterBits_);
}

void ATAGE::updateTaggedTablePrediction_(Addr branch_pc, bool taken, const TageBranchInfoPtr& bi, bool& alloc) {
    
    if (!hasMatchingEntry_(bi->hitBank, bi->hitBankIndex, bi->hitBankTag)) {
        DLOG("No Matching longestMatchEntry");
    }
    else {
        // Retrieve the entry from the hit bank with the longest matching history
        const auto& longestMatchEntry = getMatchingEntry_(bi->hitBank, bi->hitBankIndex, bi->hitBankTag);

        // [STEP 1.0] : Update the longest match tage table is_sc_entry
        // Only set is_sc_entry when the provider is (a tagged table AND the prediction is not low confidence)
        // Or (provider is the last table and it's a misprediction)
        longestMatchEntry->is_sc_entry = isTaggedTableProvider_(bi) 
                                         && (alloc)
                                         && (((bi->hitBank > (nTagTables_ >> 1)) && !isCtrLowConfidence_(bi->ctr))
                                             || (bi->hitBank == nTagTables_)); 
        DLOG("Updating is_sc_entry at g_table_[" << bi->hitBank << "][" << bi->hitBankIndex 
            << "] for basic block PC = " << HEX16(branch_pc) << " to " << longestMatchEntry->is_sc_entry);

        // [STEP 1.1] : Change the alloc based on current counter value
        alloc = ((longestMatchEntry->ctr >= 0) == taken) ? false : (alloc && true);

        // [STEP 1.2] : Update the longest match tage table counter
        ctrUpdate_(longestMatchEntry->ctr, taken, tagTableCounterBits_);
        DLOG("Updating ctr at g_table_[" << bi->hitBank << "][" << bi->hitBankIndex 
            << "] for basic block PC = " << HEX16(branch_pc) << " to " << longestMatchEntry->ctr);

        // [STEP 1.3] : This means that the bi->tagePred came from the bi->altPred
        //              update use_alt_on_new_allocation counter
        if (bi->pseudoNewAlloc) {
            if (bi->longestMatchPred == taken) { alloc = false; }

            if (bi->longestMatchPred != bi->altPred) {
                ctrUpdate_(useAltPredForNewlyAllocated_[getUseAltIdx_(bi)], (bi->altPred == taken), useAltOnNaBits_);
            }
        }

        // [STEP 1.4] : if the provider entry is not certified to be useful also update the alternate prediction
        // [TODO] : Should we update alt when alt pred is used and predicted correctly?
        if (longestMatchEntry->u == 0) {
            if (bi->altBank > 0 && hasMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag)) {
                
                const auto& altMatchEntry = getMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag);
                
                ctrUpdate_(altMatchEntry->ctr, taken, tagTableCounterBits_);
                DLOG("Updating ALT g_table_[" << bi->altBank << "][" << bi->altBankIndex 
                    << "] for basic block PC = " << HEX16(branch_pc) << " to " << altMatchEntry->ctr);
            } 

            if (bi->altBank == 0 && !use_ght_) {
                ctrUpdate_(btable_[bi->bimodalIndex].ctr, taken, bimodalTableCounterBits_);
                DLOG("Updating ALT btable_[" << bi->bimodalIndex 
                    << "] for basic block PC = " << HEX16(branch_pc) << " to " << btable_[bi->bimodalIndex].ctr);
            }
        }

        // [STEP 1.5] : update the useful bit/counter
        if (bi->longestMatchPred != bi->altPred) {

            bool increment = (bi->longestMatchPred == taken);
            unsignedCtrUpdate_(longestMatchEntry->u, increment, tagTableUBits_);
            DLOG("Updating u_bit for g_table_[" << bi->hitBank << "][" << bi->hitBankIndex 
                << "] for basic block PC = " << HEX16(branch_pc) << " to " << static_cast<uint32_t>(longestMatchEntry->u));

            if (increment) { g_table_[bi->hitBank]->touchMRU(*longestMatchEntry); }
            else { g_table_[bi->hitBank]->touchLRU(*longestMatchEntry); }
        }
    }
}

bool ATAGE::isTaggedTableProvider_(const TageBranchInfoPtr& bi) {
    return ((bi->hitBank > 0) && (bi->hitBank <= nTagTables_));
}

bool ATAGE::shouldAllocateEntry_(const TageBranchInfoPtr& bi, bool taken) {
    
    // Capture TAGE pred and TAGESC pred
    const bool tage_sc_pred = bi->scUsed ? bi->tageSCPred : bi->tagePred; 
    const bool tage_pred = bi->tagePred; 

    // Select which prediction is to be chosen to check for 
    // misprediction allocation in TAGE tables
    const bool alloc_pred = alloc_on_tage_mp_ ? tage_pred : tage_sc_pred;
    
    // If the preferred pred is a mispred, return true
    return (alloc_pred != taken);
}

void ATAGE::condBranchTAGEUpdate_(Addr branch_pc, bool taken, const TageBranchInfoPtr& bi) {
    // Determine whether a new entry should be allocated.
    // Allocation happens only if the prediction was incorrect 
    // and the hit bank is within range.
    bool alloc = shouldAllocateEntry_(bi, taken);
    DLOG("Should allocate new entry?" << alloc);

    // Check if the prediction came from a tagged table (not the base table).
    if (isTaggedTableProvider_(bi)) {
        // Update counters and usefulness bits for tagged table entries.
        updateTaggedTablePrediction_(branch_pc, taken, bi, alloc);
    } else {
        // Update bimodal table counter and validate allocation conditions.
        if (!use_ght_) {
            updateBimodalPrediction_(branch_pc, taken, bi, alloc);
        }
    }

    // If allocation is needed, find and allocate entries in the tagged tables.
    if (alloc) {
        allocateEntries_(branch_pc, taken, bi);
    }

    // Periodically reset the usefulness counters across all tagged tables.
    if (uResetTimerEnable_) {
        handleUsefulBitReset_();
    }
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
void ATAGE::indirectBranchUpdate_(Addr branch_pc, Addr target_addr, const TageBranchInfoPtr& bi) {
    sparta_assert(false, "Indirect ATAGE target address prediction not yet implemented!");
}

void ATAGE::updateTAGEStats_(bool actual_taken, const TageBranchInfoPtr& bp_info)
{
    // -------------------------------------------------------------------------
    // Compute correctness of the different prediction signals.
    //   - tagePred:     TAGE's own prediction (without SC override).
    //   - tageSCPred:   The final prediction when SC is enabled/used (if applicable).
    // -------------------------------------------------------------------------
    const bool tage_pred_correct = (bp_info->tagePred   == actual_taken);

    // Convenience: SC prediction correctness (only meaningful if consulted).
    const bool sc_consulted = bp_info->scConsulted;
    const bool sc_used = bp_info->scUsed;
    const bool sc_pred = bp_info->tageSCPred;
    const bool sc_pred_correct = (sc_pred == actual_taken);

    // -------------------------------------------------------------------------
    // Global SC usage/consultation stats
    // -------------------------------------------------------------------------
    if (bp_info->scCandidate) ++scCandidates_;

    if (sc_consulted) {
        ++scConsulted_;

        if (sc_used) {
            ++scProvider_;

            // SC helped when the final prediction is correct.
            if (sc_pred_correct) { ++scHelp_; }
            else { ++scHurt_; }
        }
    }

    // -------------------------------------------------------------------------
    // Provider selection stats (who provided the prediction)
    // -------------------------------------------------------------------------
    switch (bp_info->provider) {
        case BASE_ONLY:             ++baseProvider_;              break;
        case TAGE_LONGEST_MATCH:    ++tageLongestMatchProvider_;  break;
        case BASE_ALT_MATCH:        ++baseAltMatchProvider_;           break;
        case TAGE_ALT_MATCH:        ++tageAltMatchProvider_;           break;
    }

    // -------------------------------------------------------------------------
    // Correct vs wrong prediction paths (based on TAGE prediction)
    // -------------------------------------------------------------------------
    // =====================
    // TAGE Correct prediction
    // =====================
    if (tage_pred_correct) {

        // Attribute correctness to the provider source.
        switch (bp_info->provider) {
            case BASE_ONLY:
                ++baseProviderCorrect_;
                break;

            case TAGE_LONGEST_MATCH:
                ++tageLongestMatchProviderCorrect_;
                ++(*longestMatchProviderCorrect_[bp_info->hitBank]);
                break;

            case BASE_ALT_MATCH:
                ++baseAltMatchProviderCorrect_;
                break;

            case TAGE_ALT_MATCH:
                ++tageAltMatchProviderCorrect_;
                ++(*altMatchProviderCorrect_[bp_info->altBank]);
                break;
        }
    } else {
        // =====================
        // TAGE Wrong prediction
        // =====================

        // Attribute the miss to the responsible provider.
        switch (bp_info->provider) {
            case BASE_ONLY:
                ++baseProviderWrong_;

                // If SC was consulted and SC would have been correct, record it.
                if (sc_consulted && sc_pred_correct) {
                    ++scWouldHaveHitForBase_;
                }
                break;

            case TAGE_LONGEST_MATCH:
                ++tageLongestMatchProviderWrong_;
                ++(*longestMatchProviderWrong_[bp_info->hitBank]);

                // If the alternate prediction would have been correct, record it.
                if (bp_info->altPred == actual_taken) {
                    ++altMatchProviderWouldHaveHit_;
                }

                // If SC was consulted and SC would have been correct, record it.
                if (sc_consulted && sc_pred_correct) {
                    // Special case: longest match from the last table.
                    if (bp_info->hitBank == nTagTables_) {
                        ++scWouldHaveHitForLastTable_;
                    }
                    ++scWouldHaveHitForLongest_;
                }
                break;

            case BASE_ALT_MATCH:
                ++baseAltMatchProviderWrong_;

                // If longest-match prediction would have been correct, record it.
                if (bp_info->longestMatchPred == actual_taken) {
                    ++longestMatchProviderWouldHaveHit_;
                }

                // If SC was consulted and SC would have been correct, record it.
                if (sc_consulted && sc_pred_correct) {
                    ++scWouldHaveHitForAltBase_;
                }
                break;

            case TAGE_ALT_MATCH:
                ++tageAltMatchProviderWrong_;
                ++(*altMatchProviderWrong_[bp_info->altBank]);

                // If longest-match prediction would have been correct, record it.
                if (bp_info->longestMatchPred == actual_taken) {
                    ++longestMatchProviderWouldHaveHit_;
                }

                // If SC was consulted and SC would have been correct, record it.
                if (sc_consulted && sc_pred_correct) {
                    ++scWouldHaveHitForAlt_;
                }
                break;
        }

        // ---------------------------------------------------------------------
        // Special stats: saturated counter incorrect prediction
        // ---------------------------------------------------------------------
        if (bp_info->saturated && sc_consulted && sc_pred_correct) {
            ++scWouldHaveHitForSaturated_;
        }
    }

    // -------------------------------------------------------------------------
    // Provider distribution per bank (counts regardless of correctness)
    // -------------------------------------------------------------------------
    switch (bp_info->provider) {
        case TAGE_LONGEST_MATCH:
            ++(*longestMatchProvider_[bp_info->hitBank]);
            break;

        case TAGE_ALT_MATCH:
            ++(*altMatchProvider_[bp_info->altBank]);
            break;

        default:
            // BASE_ONLY and BASE_ALT_MATCH have no per-bank provider histogram here.
            break;
    }
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
uint64_t ATAGE::getPathHist_() const {
    return tageHistory_.pathHist;
}

// STEP A-1
// Push the speculative history onto the list<bool>
void ATAGE::GHR::pushSpecHist_(bool taken) {

    if (speculativeHistory.size() == speculative_hist_length) {
        speculativeHistory.pop_front();
    }
    speculativeHistory.push_back(taken);
}

// STEP A
// Push at the back the CB, automatically removes the
// object from the front on overflow
void ATAGE::GHR::push(bool taken) {

    // STEP A-1
    // Push the speculative history onto the list<bool>
    pushSpecHist_(taken);

    if (HASH_IMPL == 1) {
        // Update compressed histories BEFORE we shift the ghr
        bool in_bit = taken;
        for (int idx = 1; idx <= 2 * nTagTables_; ++idx) {
            // If the in size is 0 then the compressed hist is always 0
            if (SPARTA_EXPECT_FALSE(tag_in_size_[idx] == 0)) {
                continue;
            }

            // Read the initial compressed history
            auto temp_hist = tag_compressed_hist_[idx];

            // Read the out bit that we need to remove from the compressed history
            const bool out_bit = ghr[tag_in_size_[idx] - 1];

            const int lsb_pos = 0;
            const int msb_pos = tag_out_size_[idx] - 1;

            if (HASH == 0 || HASH == 2) {
                // Rotate compressed history right
                const bool lsb_bit = temp_hist[lsb_pos];
                temp_hist >>= 1;
                temp_hist[msb_pos] = lsb_bit;
            } else if (HASH == 1) {
                // Rotate compressed history left
                const bool msb_bit = temp_hist[msb_pos];
                temp_hist[msb_pos] = false;
                temp_hist <<= 1;
                temp_hist[0] = msb_bit;
            }

            // XOR out the out bit
            temp_hist[tag_out_pos_[idx]] = temp_hist[tag_out_pos_[idx]] ^ out_bit;

            // XOR in the in bit
            temp_hist[tag_in_pos_[idx]] = temp_hist[tag_in_pos_[idx]] ^ in_bit;

            // Write the updated compressed history
            tag_compressed_hist_[idx] = temp_hist;
        }

        for (int idx = 1; idx <= 2 * nSCTables_; ++idx) {
            // If the in size is 0 then the compressed hist is always 0
            if (SPARTA_EXPECT_FALSE(sc_in_size_[idx] == 0)) {
                continue;
            }

            // Read the initial compressed history
            auto temp_hist = sc_compressed_hist_[idx];

            // Read the out bit that we need to remove from the compressed history
            const bool out_bit = ghr[sc_in_size_[idx] - 1];

            const int lsb_pos = 0;
            const int msb_pos = sc_out_size_[idx] - 1;

            if (HASH == 0 || HASH == 2) {
                // Rotate compressed history right
                const bool lsb_bit = temp_hist[lsb_pos];
                temp_hist >>= 1;
                temp_hist[msb_pos] = lsb_bit;
            } else if (HASH == 1) {
                // Rotate compressed history left
                const bool msb_bit = temp_hist[msb_pos];
                temp_hist[msb_pos] = false;
                temp_hist <<= 1;
                temp_hist[0] = msb_bit;
            }

            // XOR out the out bit
            temp_hist[sc_out_pos_[idx]] = temp_hist[sc_out_pos_[idx]] ^ out_bit;

            // XOR in the in bit
            temp_hist[sc_in_pos_[idx]] = temp_hist[sc_in_pos_[idx]] ^ in_bit;

            // Write the updated compressed history
            sc_compressed_hist_[idx] = temp_hist;
        }
    }

    // STEP A-2
    // shift the ghr and add the taken bit
    ghr <<= 1;
    ghr.set(0, taken);
}

// STEP B
// Snapshot the iter at which the oldest object in the list is pointing to
std::list<bool>::iterator ATAGE::GHR::getLastIter() {

    return std::prev(speculativeHistory.end());
}

// STEP C - FLUSH ROUTINE
// Removes all the younger content, pushes the result onto dequeue
void ATAGE::GHR::flushAndRestore(std::list<bool>::iterator iter) {

    // STEP C-1:
    // Calculate the number of speculations younger than this iter
    // and shift the ghr right by that amount
    ghr >>= std::distance(iter, speculativeHistory.end());

    // STEP C-2:
    // Erase the number of speculations younger than this iter
    speculativeHistory.erase(iter, speculativeHistory.end());

    // Rebuild all of the compressed histories
    rebuildAllCompressedHistories_();
}

bool ATAGE::GHR::at(uint32_t index) const {
    return ghr[index];
}

uint64_t ATAGE::GHR::computeCompressedGlobalHistory_(uint32_t inSize, uint32_t outSize) const {
    /*
    Compress global history of last 'inSize' branches into 'outSize' by wrapping the history
    */
    uint64_t compressed_history = 0; // Stores final compressed history
    uint64_t temporary_history = 0; // Temorarily stores some bits of history
    uint64_t compressed_history_length = outSize;

    // uint32_t ghr_size = tageHistory_.gHist.size();
    // uint32_t start    = ghr_size - 1;

    uint32_t compressed_bit_num = 0;
    for (uint32_t i = 0; (i < inSize); ++i) {

        if (SPARTA_EXPECT_FALSE(compressed_bit_num == compressed_history_length))
        {
            compressed_history ^= temporary_history; // XOR current segment into the compressed history
            temporary_history = 0;
            compressed_bit_num = 0;
        }
        // uint8_t histBit = ((int)(i) >= 0) ? tageHistory_.gHist.at(i) : false;
        // uint8_t histBit = ((int)(start-i) >= 0) ? tageHistory_.gHist.at(start-i) : false;

        if (HASH == 0) {
            temporary_history = (temporary_history << 1) | ghr[i]; // Build history bit vector
        } else if (HASH == 1) {
            temporary_history |= ghr[i] << compressed_bit_num; // Build history bit vector
        } else if (HASH == 2) {
            temporary_history |= ghr[i] << (outSize - 1 - compressed_bit_num); // Build history bit vector
        }
        ++compressed_bit_num;
    }
    compressed_history ^= temporary_history;
    return compressed_history;
}

bool ATAGE::hasMatchingEntry_(uint32_t bank, uint32_t index, uint32_t tag) const {
    const auto set = g_table_[bank]->getCacheSetAtIndex(index);
    for (const auto& way : set) {
        if (way.isValid() && way.tage_tag == tag) {
            return true;
        }
    }
    return false;
}

ATAGE::TageEntry* ATAGE::getMatchingEntry_(uint32_t bank, uint32_t index, uint32_t tag) const {
    
    TageEntry* match = nullptr;
    
    auto& set = g_table_[bank]->getCacheSetAtIndex(index);
    for (auto &way : set) {
        if (way.isValid() && way.tage_tag == tag) {
            return &set.getItemAtWay(way.getWay());
        }
    }
    sparta_assert(match, "We should have found the match!");
    return match;
}

void ATAGE::findMatchingBanks_(const TageBranchInfoPtr& bi) {

    // [STEP 1] : Look for the bank with longest matching history
    for (int i = nTagTables_; i > 0; --i) {
        if (hasMatchingEntry_(i, tagTableIndices_[i], tableTags_[i])) {
            bi->hitBank = i;
            bi->hitBankIndex = tagTableIndices_[i];
            bi->hitBankTag = tableTags_[i];
            break;
        }
    }

    // [STEP 2] : Look for the alternate bank
    for (int i = bi->hitBank - 1; i > 0; --i) {
        if (hasMatchingEntry_(i, tagTableIndices_[i], tableTags_[i])) {
            bi->altBank = i;
            bi->altBankIndex = tagTableIndices_[i];
            bi->altBankTag = tableTags_[i];
            break;
        }
    }
}

void ATAGE::computeTagePrediction_(const TageBranchInfoPtr& bi, const bool& ght_pred) {
    
    // Case 1: No hit bank — fall back to base prediction
    if (bi->hitBank <= 0) {
        // Otherwise, fall back to base prediction
        if (use_ght_) { bi->altPred = ght_pred; }
        else          { bi->altPred = getBimodalPred_(bi->bimodalIndex); }
        
        bi->tagePred = bi->altPred;                      // Use base prediction as final prediction
        bi->provider = BASE_ONLY;                        // Indicate source of prediction
        return;
    }

    // Case 2: Hit bank exists — use TAGE prediction logic
    // Retrieve the entry from the hit bank with the longest matching history
    const auto& longestMatchEntry = getMatchingEntry_(bi->hitBank, bi->hitBankIndex, bi->hitBankTag);

    // Determine alternate prediction
    if (bi->altBank > 0 && hasMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag)) {
        // If an alternate bank exists, get its prediction
        const auto& altMatchEntry = getMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag);
        bi->altPred = (altMatchEntry->ctr >= 0); // Positive counter means taken
        bi->altBankCtr = altMatchEntry->ctr;
    } else {
        // Otherwise, fall back to base prediction
        if (use_ght_) { bi->altPred = ght_pred; }
        else          { bi->altPred = getBimodalPred_(bi->bimodalIndex); }
    }

    // Compute prediction from the longest matching entry
    bi->longestMatchPred = (longestMatchEntry->ctr >= 0); // Positive counter means taken
    bi->hitBankCtr = longestMatchEntry->ctr;

    // Determine if the entry is newly allocated (low confidence)
    bi->pseudoNewAlloc = std::abs(2 * longestMatchEntry->ctr + 1) <= 1;

    // Decide whether to use the longest match or alternate prediction
    bool useLongestMatch = (useAltPredForNewlyAllocated_[getUseAltIdx_(bi)] < 0) || !bi->pseudoNewAlloc;

    if (useLongestMatch) {
        // Use longest match prediction
        bi->tagePred = bi->longestMatchPred;
        bi->provider = TAGE_LONGEST_MATCH;
        bi->ctr = longestMatchEntry->ctr;
        bi->scCandidate = longestMatchEntry->is_sc_entry;
    } else if (bi->altBank > 0 && hasMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag)) {
        // Use alternate match prediction from alt bank
        const auto& altMatchEntry = getMatchingEntry_(bi->altBank, bi->altBankIndex, bi->altBankTag);
        bi->tagePred = bi->altPred;
        bi->provider = TAGE_ALT_MATCH;
        bi->ctr = altMatchEntry->ctr;
    } else {
        // Use alternate prediction from base table
        bi->tagePred = bi->altPred;
        bi->provider = BASE_ALT_MATCH;
    }
}

bool ATAGE::calculateFusedPrediction_(const TageBranchInfoPtr& bi, const SCBranchInfoPtr& sc_info) const {
    // Compute fused prediction: TAGE counter + SC sum
    // Convert TAGE counter to symmetric score (range: [-ctrMax, ctrMax+1] excluding 0)
    int32_t tageScore = (bi->ctr >= 0) ? (bi->ctr + 1) : (bi->ctr);
    tageScore *= scaleFactor_;

    bi->totalSum = sc_info->scSum + tageScore;

    bool fusedPred = (bi->totalSum > 0);
    if (bi->totalSum == 0) { fusedPred = sc_info->scPred; }
    // TODO: Add a param to default to SC or TAGE
    
    return fusedPred; 
}

void ATAGE::applyStatisticalCorrection_(Addr pc, const TageBranchInfoPtr& bi, const bool& actual_taken) {
    
    // Predict using statistical correction tables
    const auto& sc_info = predict_sc_dir_(pc);
    bi->sc_bi = sc_info;
    bi->tageSCPred = bi->tagePred;  // Default: no SC override

    // Only consult SC if TAGE prediction is low confidence
    if (!isTagePredLowConfidence_(bi, actual_taken)) { return; } 

    // Mark SC as consulted and set the threshold for confidence
    bi->scConsulted = true;
    bi->scThreshold = scThreshold_;

    // Compute SC confidence and disagreement with TAGE
    const bool sc_confident = (std::abs(sc_info->scSum) >= scThreshold_);
    const bool sc_disagree = (sc_info->scPred != bi->tagePred);

    // Override TAGE only if SC is confident and disagrees
    if (sc_confident && sc_disagree) {
        bi->tageSCPred = sc_info->scPred;
        bi->scUsed = true;
    }

    // [TODO] : Add a param to switch between fused prediction override vs SC-only override
    /* 
    // Calculate the fused prediction from TAGE and SC
    const bool fusedPred = calculateFusedPrediction_(bi, sc_info);
    
    const bool fused_confident = (std::abs(bi->totalSum) >= scThreshold_);
    const bool fused_disagree = (fusedPred != bi->tagePred);

    SC Prediction: Override TAGE when the fused prediction is confident and disagrees with TAGE
    if (fused_confident && fused_disagree) {
        bi->tageSCPred = fusedPred;
        bi->scUsed = true;
    }
    */

    // Apply SC oracular overrides
    applySCOracularOverride_(bi, sc_confident, actual_taken);

    // Collect all SC statistics
    collectSCStatistics_(bi, sc_confident, sc_disagree, actual_taken);
}

void ATAGE::applySCOracularOverride_(const TageBranchInfoPtr& bi, bool sc_confident, const bool& actual_taken) {
    
    // All SC Consults are oracular predictions
    if (scOracle_) {
        bi->tageSCPred = actual_taken;
        bi->scUsed = true;
        return;
    }

    // Only SC Confident consultations are oracular predictions
    if (scConfidentOracle_ && sc_confident) {
        bi->tageSCPred = actual_taken;
        bi->scUsed = true;
    }
}

void ATAGE::collectSCStatistics_(const TageBranchInfoPtr& bi, bool sc_confident, bool sc_disagree, const bool& actual_taken) {
    
    const auto& sc_info = bi->sc_bi;

    // Stat collection for confidence and disagreement 
    if (!sc_confident) { ++scNotConfident_; } 
    if (sc_disagree) { 
        ++scDisagree_; 
        if (sc_info->scPred == actual_taken) { ++scDisagreeCorrect_; }
        else { ++scDisagreeWrong_; }
    }

    // Collect stats for SC attempt
    if (bi->tagePred != actual_taken) { ++scConsultTageWrong_; }
    else { ++scConsultTageRight_; }

    if (bi->scUsed) {
        if (bi->tageSCPred == actual_taken) { ++scTrueUse_; }
        else { ++scFalseUse_; }
    }
}

void ATAGE::logBranch_(const bool pred_taken, const TageBranchInfoPtr &bp_info)
{
    static const std::vector<std::string> PROVIDER_ABBREV =
        { "BI", "THIT", "BALT", "TALT", "LP" };

    std::stringstream msg;
    msg << "TAGELOG " << HEX8(br_log_pc_)
        << " pt=" << (pred_taken ? 'T' : '-')
        //<< " pr=" << bp_info->provider
        << " pr=" << (bp_info->provider < PROVIDER_ABBREV.size()
                      ? PROVIDER_ABBREV[bp_info->provider]
                      : "UNK")
        << " hit_tbl=" << bp_info->hitBank
        << " alt_tbl=" << bp_info->altBank;

    const TageEntry &te = g_table_[bp_info->hitBank]->getItemAtIndexWay(bp_info->hitBankIndex, bp_info->hitBankWay);
    if (te.tage_tag == tableTags_[bp_info->hitBank]) {
        msg << " tbl[" << bp_info->hitBank << "]=(" << (te.ctr >= 0 ? 'T' : '-')
            << ",ctr=" << te.ctr
            << ",idx=" << bp_info->hitBankIndex
            << ",way=" << bp_info->hitBankWay
            << ")";
    }

    const TageEntry &alt_te = g_table_[bp_info->altBank]->getItemAtIndexWay(bp_info->altBankIndex, bp_info->altBankWay);
    if (alt_te.tage_tag == tableTags_[bp_info->altBank]) {
        msg << " tbl[" << bp_info->altBank << "]=(" << (alt_te.ctr >= 0 ? 'T' : '-')
            << ",ctr=" << alt_te.ctr
            << ",idx=" << bp_info->altBankIndex
            << ",way=" << bp_info->altBankWay
            << ")";
    }

    const SCBranchInfoPtr &sc = bp_info->sc_bi;
    if (sc_enable_ && sc) {
        msg << " sc=(" << (sc->scPred ? 'T' : '-')
            << ",sum=" << sc->scSum
            << ",scConsult=" << bp_info->scConsulted
            << ",scUsed=" << bp_info->scUsed
            << ")";
    }

    TAGELOG(msg.str());
    // std::cout << (msg.str());
}

// -------------------------------------------------------------------
// -------------------------------------------------------------------
uint64_t ATAGE::getSizeInBits_() {
    uint64_t bits = 0;
    for (uint32_t i = 1; i <= nTagTables_; i++) {
        bits += (1 << logTagTableSizes_[i]) * (tagTableAssociativity_[i]) *
            (tagTableCounterBits_ + tagTableUBits_ + tagTableTagWidths_[i]);
    }

    // bits += numUseAltOnNa_ * useAltOnNaBits_;
    if (!use_ght_) {
        bits += (1 << logTagTableSizes_[0])*bimodalTableCounterBits_;
    }
    // [TODO] : Change this to the hashed bits that are stored per table
    // bits += tagTableHistLengths_[nTagTables_];
    
    // bits += 64; // pathHistBits_;
    
    // [TODO] bits += logUResetPeriod_;
    return bits;
}

}
