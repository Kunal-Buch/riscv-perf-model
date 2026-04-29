// <L23.h> -*- C++ -*-



#pragma once

#include <algorithm>
#include <math.h>

#include "sparta/ports/PortSet.hpp"
#include "sparta/ports/SignalPort.hpp"
#include "sparta/ports/DataPort.hpp"
#include "sparta/events/EventSet.hpp"
#include "sparta/events/UniqueEvent.hpp"
#include "sparta/events/SingleCycleUniqueEvent.hpp"
#include "sparta/simulation/Unit.hpp"
#include "sparta/simulation/ParameterSet.hpp"
#include "sparta/simulation/TreeNode.hpp"
#include "sparta/collection/Collectable.hpp"
#include "sparta/events/StartupEvent.hpp"
#include "sparta/ports/SyncPort.hpp"
#include "sparta/resources/Pipe.hpp"
#include "sparta/resources/Pipeline.hpp"
#include "sparta/resources/Buffer.hpp"
#include "sparta/resources/Queue.hpp"

#include "common/Util.hpp"
#include "Inst.hpp"
#include "CoreTypes.hpp"
#include "MemoryAccessInfo.hpp"
#include "L23InstInfo.hpp"
#include "L23Cache.hpp"
#include "L23Bank.hpp"
#include <vector>
#include <list>

namespace olympia_mss
{
    class L23 : public sparta::Unit
    {
    public:
        //! Parameters for L23 model
        class L23ParameterSet : public sparta::ParameterSet {
        public:
            // Constructor for L23ParameterSet
            L23ParameterSet(sparta::TreeNode* n):
                sparta::ParameterSet(n)
            { }

            PARAMETER(std::string, cache_level, "l2cache", "Configure the level and pick the size accordingly")

            PARAMETER(uint32_t, lsu_read_req_queue_size, 8, "DCache request queue size")
            PARAMETER(uint32_t, lsu_read_resp_queue_size, 4, "DCache resp queue size")

            PARAMETER(uint32_t, lsu_write_req_queue_size, 8, "DCache request queue size")

            PARAMETER(uint32_t, icache_req_queue_size, 8, "ICache request queue size")
            PARAMETER(uint32_t, icache_resp_queue_size, 4, "ICache resp queue size")

            PARAMETER(uint32_t, rw_req_queue_size, 8, "RW request queue size")
            PARAMETER(uint32_t, rw_resp_queue_size, 4, "RW resp queue size")
            
            PARAMETER(uint32_t, pfack_resp_queue_size, 32, "PF Ack resp queue size")

            PARAMETER(uint32_t, biu_req_queue_size, 8, "BIU request queue size")
            PARAMETER(uint32_t, biu_resp_queue_size, 8, "BIU resp queue size")

            PARAMETER(uint32_t, max_bank_scheduling_delay, 1, "Delay between requests to the same bank")

            PARAMETER(uint32_t, l1_pipe_read_req_queue_size, 16, "l1_read_req_queue buffer size")
            PARAMETER(uint32_t, l1_pipe_write_req_queue_size, 16, "l1_write_req_queue buffer size")
            PARAMETER(uint32_t, biu_pipe_req_queue_size, 16, "biu_req_queue buffer size")
            PARAMETER(uint32_t, miss_pending_buffer_size, 32, "Pipeline request buffer size")

            PARAMETER(bool, prefetch_cache_enable, false, "PF Cache enabled or not")
            PARAMETER(bool, pfc_install_on_hit, true, "PF Cache install on PF req hitting on Cache")
            PARAMETER(uint32_t, prefetch_cache_size, 32, "Number of PF Cache entries")
            PARAMETER(uint32_t, prefetch_cache_delay, 1, "PF Cache Delay")
            PARAMETER(uint32_t, pfc_page_size_in_kb, 4, "PFC page size in kilo bytes")
            PARAMETER(std::string, pfc_struct_type, "direct_mapped", "PFC Struct direct_mapped or fully_associative")
            PARAMETER(bool, pfc_hashed_indexing, false, "Indexing for direct_mapped PFC")
            PARAMETER(bool, combined_pfc_enable, true, "PF Cache enabled or not")
            PARAMETER(bool, nlpfc_enable, false, "NLP PF Cache enabled or not")
            PARAMETER(uint32_t, nlpfc_size, 32, "NLP PF Cache size")
            PARAMETER(bool, iospfc_enable, false, "IOSP PF Cache enabled or not")
            PARAMETER(uint32_t, iospfc_size, 32, "IOSP PF Cache size")
            PARAMETER(bool, pfc_victim_cache_enable, false, "PFC Victim Cache enabled or not")
            PARAMETER(uint32_t, pfc_victim_cache_size, 4, "PFC Victim Cache size")
            PARAMETER(bool, page_calc_enable, false, "Calculate the average and the max num_pages resident in PFC at the same time")

            PARAMETER(uint32_t, num_banks, 2, "Number of L23 Banks")
            PARAMETER(uint32_t, num_rows_per_bank, 2, "Number of L23 Rows per Bank")
            PARAMETER(uint32_t, pipe_latency, 10, "Cache Lookup HIT latency")

            PARAMETER(std::string, hash_algo, "lsb-hash", "Hashing algo for the rows and banks in L23 Cache")

            PARAMETER(uint32_t, stat_prefetch_seed, 0x9, "Random hitrate seed")
            PARAMETER(bool, stat_prefetch_enable, false, "L23 Statistical Prefetcher Enable/Disable")
            PARAMETER(double, stat_prefetch_rate, 0.5, "L23 Prefetch Rate")
            
            PARAMETER(bool, evict_clean_cl, false, "Does this level of cache evict clean cache-lines")

            PARAMETER(bool, is_rw_connected, false, "Does this unit have RW Port connected to it")
            PARAMETER(bool, is_icache_connected, false, "Does this unit have ICache connected to it")
            PARAMETER(bool, is_lsu_read_connected, false, "Does this unit have LSU Read Port connected to it")
            PARAMETER(bool, is_lsu_write_connected, false, "Does this unit have LSU Write Port connected to it")
        };

        // Constructor for L23
        // node parameter is the node that represent the L23 and p is the L23 parameter set
        L23(sparta::TreeNode* node, const L23ParameterSet* p);
        ~L23();

        // name of this resource.
        static const char name[];

        ////////////////////////////////////////////////////////////////////////////////
        // Type Name/Alias Declaration
        ////////////////////////////////////////////////////////////////////////////////

        using MemAccess = olympia::MemoryAccessInfo;
        using MemAccessPtr = olympia::MemoryAccessInfoPtr;
        using L23UnitName = olympia::MemoryAccessInfo::UnitName;
        using PipeState = L23InstInfo::L23PipeState;
        using MrqState = L23InstInfo::L23MrqState;

        // Allocator declaration
        L23InstInfoAllocator l23_inst_info_allocator;

        // Channels enum
        enum class Channel : uint32_t {
            NO_ACCESS = 0,
            __FIRST = NO_ACCESS,
            BIU,
            READWRITE,
            ICACHE,
            LSU_READ,
            LSU_WRITE,
            NUM_CHANNELS,
            __LAST = NUM_CHANNELS
        };

        enum class SlotEntry : uint32_t {
            FREE = 0,
            __FIRST = FREE,
            READ_OP,
            WRITE_OP,
            NUM_SLOT_ENTRIES,
            __LAST = NUM_SLOT_ENTRIES
        };

        enum class Hash : uint32_t {
            NA = 0,
            __FIRST = NA,
            LSB,
            RAU,
            NUM_HASH_ALGOS,
            __LAST = NUM_HASH_ALGOS
        };

        enum class PFCAccessType : uint32_t {
            NA = 0,
            __FIRST = NA,
            READ,
            WRITE,
            NUM_ACCESS_TYPES,
            __LAST = NUM_ACCESS_TYPES
        };

        using PFC_TAGS = std::tuple<MemAccess::LsuSubunitName, sparta::memory::addr_t>;

        class PF_CacheBase {
        public:
            virtual ~PF_CacheBase() = default;
            virtual void write(const MemAccessPtr& ma_ptr) = 0;
            virtual bool read(const MemAccessPtr& ma_ptr) = 0;
        };

        class PF_VectorCache: public PF_CacheBase {
            private:
            L23* l23_;
            const bool enable_;
            const uint32_t pfcSize_;
            const uint64_t index_mask_;

            // Combined PFC for NLP and IOSP
            std::vector<PFC_TAGS> pfc_tags_;
            const bool combined_pfc_enable_;
            bool check_PFC_Hit_(const sparta::memory::addr_t& ma_cl_addr, const uint32_t index);
            void write_PFC_(const PFC_TAGS& entry, const uint32_t index);

            // Fully associative Victim Cache for PFC
            std::list<PFC_TAGS> pfc_victim_tags_;
            const bool vc_enable_;
            const uint32_t vcSize_;
            bool check_VC_Hit_(const sparta::memory::addr_t& ma_cl_addr);
            void write_VC_(const PFC_TAGS& entry);

            // PFC that stores only NLP requests
            std::vector<sparta::memory::addr_t> nlp_tags_;
            const bool nlpfc_enable_;
            bool check_NLP_Hit_(const sparta::memory::addr_t& ma_cl_addr, const uint32_t index);
            void write_NLP_(const sparta::memory::addr_t& ma_cl_addr, const uint32_t index);

            // PFC that stores only IOSP requests
            std::vector<sparta::memory::addr_t> iosp_tags_;
            const bool iospfc_enable_;
            bool check_IOSP_Hit_(const sparta::memory::addr_t& ma_cl_addr, const uint32_t index);
            void write_IOSP_(const sparta::memory::addr_t& ma_cl_addr, const uint32_t index);

            // For Stat collection only 
            std::set<sparta::memory::addr_t> page_set_;

            public:
            PF_VectorCache(L23* cache, bool enabled, uint32_t sizeLimit);

            // Write at the index based on pc
            void write(const MemAccessPtr& ma_ptr) override;

            // Finds and removes the matching item
            bool read(const MemAccessPtr& ma_ptr) override;

            // Calculate Index for the direct_mapped PFC
            uint32_t computeIndex_(const MemAccessPtr& ma_ptr);
        };

        class PF_ListCache: public PF_CacheBase {
            private:
            L23* l23_;
            const bool enable_;
            const uint32_t pfcSize_;

            // Combined PFC for NLP and IOSP
            std::list<PFC_TAGS> pfc_tags_;
            const bool combined_pfc_enable_;
            bool check_PFC_Hit_(const sparta::memory::addr_t& ma_cl_addr);
            void write_PFC_(const PFC_TAGS& entry);

            // PFC that stores only NLP requests
            std::list<sparta::memory::addr_t> nlp_tags_;
            const bool nlpfc_enable_;
            const uint32_t nlpfc_size_;
            bool check_NLP_Hit_(const sparta::memory::addr_t& ma_cl_addr);
            void write_NLP_(const sparta::memory::addr_t& ma_cl_addr);

            // PFC that stores only IOSP requests
            std::list<sparta::memory::addr_t> iosp_tags_;
            const bool iospfc_enable_;
            const uint32_t iospfc_size_;
            bool check_IOSP_Hit_(const sparta::memory::addr_t& ma_cl_addr);
            void write_IOSP_(const sparta::memory::addr_t& ma_cl_addr);

            public:
            PF_ListCache(L23* cache, bool enabled, uint32_t sizeLimit);

            // Write at the index based on pc
            void write(const MemAccessPtr& ma_ptr) override;

            // Finds and removes the matching item
            bool read(const MemAccessPtr& ma_ptr) override;
        };

    private:

        // Friend class used in rename testing
        friend class L2Tester;
        friend class L23Bank;
        friend class L23Cache;

        std::vector<std::unique_ptr<L23Bank>> l23_bank_;
        std::unique_ptr<PF_CacheBase> pf_cache_;

        ////////////////////////////////////////////////////////////////////////////////
        // Statistics and Counters
        ////////////////////////////////////////////////////////////////////////////////

        sparta::Counter num_reqs_from_lsu_read_;        // Counter of number instructions received from LSU
        sparta::Counter num_pf_reads_;                  // Counter of number PF reqs received from LSU
        sparta::Counter num_req_reads_;                 // Counter of number demand read reqs received from LSU

        sparta::Counter num_reqs_from_lsu_write_;       // Counter of number instructions received from LSU
        sparta::Counter num_reqs_from_icache_;          // Counter of number instructions received from ICache
        sparta::Counter num_reqs_from_rw_;              // Counter of number instructions received from RW Agent

        sparta::Counter num_reqs_to_biu_;               // Counter of number instructions forwarded to BIU -- Totals misses

        sparta::Counter num_credits_from_biu_;          // Counter of number credits received from BIU

        sparta::Counter num_resps_from_biu_;            // Counter of number responses received from BIU
        sparta::Counter num_resps_from_biu_pfack_;      // Counter of number responses received from BIU PF Ack

        sparta::Counter num_resps_to_pfack_;            // Counter of number responses provided to PF Ack Port
        sparta::Counter num_resps_to_rw_;               // Counter of number responses provided to RW Agent
        sparta::Counter num_resps_to_icache_;           // Counter of number responses provided to ICache
        sparta::Counter num_resps_to_lsu_read_;         // Counter of number responses provided to LSU

        sparta::Counter cache_hits_;               // Counter of number L23 Cache Hits
        sparta::Counter cache_pf_hits_;            // Counter of number L23 Cache Prefetch Hits
        sparta::Counter cache_misses_;             // Counter of number L23 Cache Misses
        sparta::Counter cache_reloads_;            // Counter of number L23 Cache Reloads
        sparta::Counter dirty_evictions_;          // Counter of number L23 Cache Dirty Evictions
        sparta::Counter clean_evictions_;          // Counter of number L23 Cache Clean Evictions
        sparta::Counter dropped_evictions_;        // Counter of number L23 Cache Dropped Evictions

        sparta::Counter stat_pf_hits_;                  // Counter of number L23 Statistical Prefetcher Hits
        sparta::Counter stat_pf_misses_;                // Counter of number L23 Statistical Prefetcher Misses
        sparta::Counter stat_pf_reloads_;               // Counter of number L23 Statistical Prefetcher Reloads

        sparta::Counter pfc_writes_;                     // Counter of number Prefetch Cache Writes
        sparta::Counter pfc_iosp_writes_;                // Counter of number IOSPrefetch Cache Writes
        sparta::Counter pfc_nlp_writes_;                 // Counter of number NLPrefetch Cache Writes
        sparta::Counter pfc_hits_;                       // Counter of number Prefetch Cache Hits
        sparta::Counter pfc_iosp_hits_;                  // Counter of number IOSPrefetch Cache Hits
        sparta::Counter pfc_nlp_hits_;                   // Counter of number NLPrefetch Cache Hits
        sparta::Counter pfc_misses_;                     // Counter of number Prefetch Cache Misses
        sparta::Counter pfc_evictions_;                  // Counter of number Prefetch Cache Evictions
        sparta::Counter pfc_miss_hit_in_evictions_;      // Counter of number Prefetch Cache Misses that hit in evictions
        sparta::Counter total_alive_pfc_pages_;          // The total number of pages resident in Prefetch Cache over time
        sparta::Counter max_num_pfc_pages_;              // The max number of pages resident in Prefetch Cache at the same time
        sparta::Counter num_pfc_index_conflicts_;        // The number of same cycle index conflicts in Prefetch Cache between read and write 

        sparta::StatisticDef avg_pfc_resident_pages_ { 
            getStatisticSet(), 
            "avg_pfc_resident_pages",
            "Average PFC page occupancy",
            getStatisticSet(), "total_alive_pfc_pages / pfc_writes"
        };
        sparta::StatisticDef pfc_hit_rate_ { 
            getStatisticSet(), 
            "pfc_hit_rate",
            "Overall PFC hit rate",
            getStatisticSet(), "pfc_hits / (num_req_reads+1)"
        };
        sparta::StatisticDef pfc_iosp_hit_rate_ { 
            getStatisticSet(), 
            "pfc_iosp_hit_rate",
            "IOSP hit rate",
            getStatisticSet(), "pfc_iosp_hits / (num_req_reads+1)"
        };
        sparta::StatisticDef pfc_nlp_hit_rate_ { 
            getStatisticSet(), 
            "pfc_nlp_hit_rate",
            "NLP hit rate",
            getStatisticSet(), "pfc_nlp_hits / (num_req_reads+1)"
        };

        ////////////////////////////////////////////////////////////////////////////////
        // Input Ports
        ////////////////////////////////////////////////////////////////////////////////

        sparta::DataInPort<MemAccessPtr> in_rw_req_
            {&unit_port_set_, "in_rw_req", 1};

        sparta::DataInPort<MemAccessPtr> in_lsu_read_req_
            {&unit_port_set_, "in_lsu_read_req", 1};

        sparta::DataInPort<MemAccessPtr> in_lsu_write_req_
            {&unit_port_set_, "in_lsu_write_req", 1};

        sparta::DataInPort<MemAccessPtr> in_icache_req_
            {&unit_port_set_, "in_icache_req", 1};

        sparta::DataInPort<MemAccessPtr> in_biu_resp_
            {&unit_port_set_, "in_biu_resp", 1};
        
        sparta::DataInPort<MemAccessPtr> in_biu_pfack_
            {&unit_port_set_, "in_biu_pfack", 1};

        sparta::DataInPort<uint32_t> in_lsu_read_resp_credits_
            {&unit_port_set_, "in_lsu_read_resp_credits", 1};

        sparta::DataInPort<uint32_t> in_icache_resp_credits_
            {&unit_port_set_, "in_icache_resp_credits", 1};
        
        sparta::DataInPort<uint32_t> in_biu_credits_
            {&unit_port_set_, "in_biu_credits", 1};

        ////////////////////////////////////////////////////////////////////////////////
        // Output Ports
        ////////////////////////////////////////////////////////////////////////////////

        sparta::DataOutPort<MemAccessPtr> out_biu_req_
            {&unit_port_set_, "out_biu_req"};

        sparta::DataOutPort<MemAccessPtr> out_pfack_resp_
            {&unit_port_set_, "out_pfack_resp"};
        
        sparta::DataOutPort<MemAccessPtr> out_rw_resp_
            {&unit_port_set_, "out_rw_resp"};

        sparta::DataOutPort<MemAccessPtr> out_icache_resp_
            {&unit_port_set_, "out_icache_resp"};

        sparta::DataOutPort<MemAccessPtr> out_lsu_read_resp_
            {&unit_port_set_, "out_lsu_read_resp"};
        
        sparta::DataOutPort<uint32_t> out_rw_req_credits_
            {&unit_port_set_, "out_rw_req_credits"};
        
        sparta::DataOutPort<uint32_t> out_icache_req_credits_
            {&unit_port_set_, "out_icache_req_credits"};

        sparta::DataOutPort<uint32_t> out_lsu_read_credits_
            {&unit_port_set_, "out_lsu_read_credits"};

        sparta::DataOutPort<uint32_t> out_lsu_write_credits_
            {&unit_port_set_, "out_lsu_write_credits"};


        ////////////////////////////////////////////////////////////////////////////////
        // Internal States
        ////////////////////////////////////////////////////////////////////////////////

        // Heirarchy Leve
        const std::string cache_level_;

        using CacheRequestQueue = std::vector<MemAccessPtr>;
        using CacheRequestQueueIterableCollector = sparta::collection::IterableCollector<CacheRequestQueue>;

        // Buffers for the incoming requests from LSU and ICache
        CacheRequestQueue lsu_read_req_queue_;
        CacheRequestQueue lsu_write_req_queue_;
        CacheRequestQueue icache_req_queue_;
        CacheRequestQueue rw_req_queue_;

        const uint32_t lsu_read_req_queue_size_;
        const uint32_t lsu_write_req_queue_size_;
        const uint32_t icache_req_queue_size_;
        const uint32_t rw_req_queue_size_;

        CacheRequestQueueIterableCollector lsu_read_req_queue_col_;
        CacheRequestQueueIterableCollector lsu_write_req_queue_col_;
        CacheRequestQueueIterableCollector icache_req_queue_col_;
        CacheRequestQueueIterableCollector rw_req_queue_col_;

        // Buffers for the outgoing requests from L23
        CacheRequestQueue biu_req_queue_;

        const uint32_t biu_req_queue_size_;

        CacheRequestQueueIterableCollector biu_req_queue_col_;

        // Buffers for the incoming resps from BIU
        CacheRequestQueue biu_resp_queue_;

        const uint32_t biu_resp_queue_size_;
        CacheRequestQueueIterableCollector biu_resp_queue_col_;

        // Buffers for the outgoing resps to LSU and ICache
        CacheRequestQueue lsu_read_resp_queue_;
        CacheRequestQueue icache_resp_queue_;
        CacheRequestQueue rw_resp_queue_;
        CacheRequestQueue pfack_resp_queue_;

        const uint32_t lsu_read_resp_queue_size_;
        const uint32_t icache_resp_queue_size_;
        const uint32_t rw_resp_queue_size_;
        const uint32_t pfack_resp_queue_size_;

        CacheRequestQueueIterableCollector lsu_read_resp_queue_col_;
        CacheRequestQueueIterableCollector icache_resp_queue_col_;
        CacheRequestQueueIterableCollector rw_resp_queue_col_;
        CacheRequestQueueIterableCollector pfack_resp_queue_col_;

        uint32_t lsu_read_resp_credits_ = 0;
        uint32_t icache_resp_credits_ = 0;
        // uint32_t rw_resp_credits_ = 0;

        // L23Cache
        L23Cache* cache_{nullptr};
        uint32_t line_size_ = 0;
        uint32_t line_size_shift_;

        // Local state variables
        uint32_t biu_credits_ = 0;
        Channel channel_select_ = Channel::ICACHE;

        // Delay requests to each bank
        const uint32_t max_bank_scheduling_delay_;

        // Buffer sizing
        const uint32_t l1_pipe_read_req_queue_size_;
        const uint32_t l1_pipe_write_req_queue_size_;
        const uint32_t biu_pipe_req_queue_size_;
        const uint32_t miss_pending_buffer_size_;

        const bool     prefetch_cache_enable_;
        const bool     pfc_install_on_hit_;
        const uint32_t prefetch_cache_size_;
        const uint32_t prefetch_cache_delay_;
        const uint32_t pfc_page_size_in_kb_;
        const bool     pfc_hashed_indexing_;
        const bool     combined_pfc_enable_;
        const bool     nlpfc_enable_;
        const uint32_t nlpfc_size_;
        const bool     iospfc_enable_;
        const uint32_t iospfc_size_;
        const bool     pfc_victim_cache_enable_;
        const uint32_t pfc_victim_cache_size_;
        const bool     page_calc_enable_;
        uint32_t       pfc_page_size_shift_;

        const uint32_t num_banks_;
        const uint32_t num_rows_per_bank_;
        const uint32_t pipe_latency_;
        const Hash hash_algo_;

        // Statistical Prefetcher Members
        const bool stat_prefetch_enable_;
        std::mt19937 gen_;
        std::uniform_real_distribution<> stat_prefetch_random_dist_;
        const double stat_prefetch_rate_;
        
        // Configure Cache to evict clean lines too
        const bool evict_clean_cl_ = false;

        // Connection bools
        const bool is_rw_connected_ = false;
        const bool is_icache_connected_ = false;
        const bool is_lsu_read_connected_ = false;
        const bool is_lsu_write_connected_ = false;

        // Busyness tracking for the system
        uint32_t inFlight_reqs_ = 0;

        // Track PFC index read/write conflict
        std::tuple<sparta::Clock::Cycle, uint32_t, PFCAccessType> pfc_index_conflict_tuple_ {1,0,PFCAccessType::READ}; 

        ////////////////////////////////////////////////////////////////////////////////
        // Event Handlers
        ////////////////////////////////////////////////////////////////////////////////

        // Event to handle L23 read request from LSU
        sparta::UniqueEvent<> ev_handle_lsu_read_req_
            {&unit_event_set_, "ev_handle_lsu_read_req", CREATE_SPARTA_HANDLER(L23, handle_LSU_Read_Req_)};

        // Event to handle L23 write request from LSU
        sparta::UniqueEvent<> ev_handle_lsu_write_req_
            {&unit_event_set_, "ev_handle_lsu_write_req", CREATE_SPARTA_HANDLER(L23, handle_LSU_Write_Req_)};

        // Event to handle L23 request from ICache
        sparta::UniqueEvent<> ev_handle_icache_req_
            {&unit_event_set_, "ev_handle_icache_req", CREATE_SPARTA_HANDLER(L23, handle_ICache_Req_)};
        
        // Event to handle L23 request from RW
        sparta::UniqueEvent<> ev_handle_rw_req_
            {&unit_event_set_, "ev_handle_rw_req", CREATE_SPARTA_HANDLER(L23, handle_RW_Req_)};

        // Event to handle L23 resp for RW
        sparta::UniqueEvent<> ev_handle_rw_resp_
            {&unit_event_set_, "ev_handle_rw_resp", CREATE_SPARTA_HANDLER(L23, handle_RW_Resp_)};
        
        // Event to handle L23 resp for ICache
        sparta::UniqueEvent<> ev_handle_icache_resp_
            {&unit_event_set_, "ev_handle_icache_resp", CREATE_SPARTA_HANDLER(L23, handle_ICache_Resp_)};

        // Event to handle L23 read resp for LSU
        sparta::UniqueEvent<> ev_handle_lsu_read_resp_
            {&unit_event_set_, "ev_handle_lsu_read_resp", CREATE_SPARTA_HANDLER(L23, handle_LSU_Read_Resp_)};
        
        // Event to handle L23 prefetch ack resp for LSU/L2
        sparta::UniqueEvent<> ev_handle_pfack_resp_
            {&unit_event_set_, "ev_handle_pfack_resp", CREATE_SPARTA_HANDLER(L23, handle_PFAck_Resp_)};

        // Event to handle L23 request to BIU
        sparta::UniqueEvent<> ev_handle_biu_req_
            {&unit_event_set_, "ev_handle_biu_req", CREATE_SPARTA_HANDLER(L23, handle_BIU_Req_)};

        // Event to handle L23 response from BIU
        sparta::UniqueEvent<> ev_handle_biu_resp_
            {&unit_event_set_, "ev_handle_biu_resp", CREATE_SPARTA_HANDLER(L23, handle_BIU_Resp_)};
        
        // Event to create request for pipeline and feed it to the l1/biu_pipe_req_queue
        sparta::UniqueEvent<> ev_create_req_
            {&unit_event_set_, "create_req", CREATE_SPARTA_HANDLER(L23, create_Req_)};

        // Event for response from PFC to LSU
        sparta::PayloadEvent<olympia::MemoryAccessInfoPtr> pev_handle_pfc_lsu_resp_append_
            {&unit_event_set_, "handle_pfc_lsu_resp_append", CREATE_SPARTA_HANDLER_WITH_DATA(L23, handle_PFC_LSU_Resp_Append_, olympia::MemoryAccessInfoPtr)};

        ////////////////////////////////////////////////////////////////////////////////
        // Callbacks
        ////////////////////////////////////////////////////////////////////////////////

        // Receive new L23 read request from LSU
        void getReadReqFromLSU_(const MemAccessPtr &);

        // Receive new L23 write request from LSU
        void getWriteReqFromLSU_(const MemAccessPtr &);

        // Receive new L23 request from ICache
        void getReqFromICache_(const MemAccessPtr &);
        
        // Receive new L23 request from RW
        void getReqFromRW_(const MemAccessPtr &);

        // Receive BIU memaccess Response
        void getRespFromBIU_(const MemAccessPtr &);
        
        // Receive BIU PF Ack Response
        void getPFAckFromBIU_(const MemAccessPtr &);

        // Receive LSU credit Response
        void getCreditsFromLSU_(const uint32_t &);

        // Receive ICache credit Response
        void getCreditsFromICache_(const uint32_t &);
        
        // // Receive RW credit Response
        // void getCreditsFromRW_(const uint32_t &);

        // Receive BIU credit Response
        void getCreditsFromBIU_(const uint32_t &);

        // Handle L23 request from LSU
        void handle_LSU_Read_Req_();

        // Handle L23 request from LSU
        void handle_LSU_Write_Req_();

        // Handle L23 request from ICache
        void handle_ICache_Req_();
        
        // Handle L23 request from RW
        void handle_RW_Req_();

        // Handle L23 request to BIU
        void handle_BIU_Req_();

        // Handle L23 resp for ICache
        void handle_ICache_Resp_();
        
        // Handle L23 resp for RW
        void handle_RW_Resp_();

        // Handle L23 resp for LSU
        void handle_LSU_Read_Resp_();
        
        // Handle L23 pf ack resp
        void handle_PFAck_Resp_();

        // Handle BIU resp to L23
        void handle_BIU_Resp_();
        
        // Handle PFC resp to LSU
        void handle_PFC_LSU_Resp_Append_(const olympia::MemoryAccessInfoPtr &);
        
        // Pipeline request create callback
        void create_Req_();

        // Sending Initial credits to I/D-Cache
        void sendInitialCredits_();

        ////////////////////////////////////////////////////////////////////////////////
        // Regular Function/Subroutine Call
        ////////////////////////////////////////////////////////////////////////////////

        // Append L23 request queue for read reqs from LSU
        void appendLSUReadReqQueue_(const MemAccessPtr &);

        // Append L23 request queue for write reqs from LSU
        void appendLSUWriteReqQueue_(const MemAccessPtr &);

        // Append L23 request queue for reqs from ICache
        void appendICacheReqQueue_(const MemAccessPtr &);
        
        // Append L23 request queue for reqs from RW
        void appendRWReqQueue_(const MemAccessPtr &);

        // Append L23 request queue for reqs to BIU
        void appendBIUReqQueue_(const MemAccessPtr &);

        // Append L23 resp queue for resps from BIU
        void appendBIURespQueue_(const MemAccessPtr &);

        // Append L23 resp queue for resps to LSU
        void appendLSUReadRespQueue_(const MemAccessPtr &);

        // Append L23 resp queue for resps to ICache
        void appendICacheRespQueue_(const MemAccessPtr &);
        
        // Append L23 resp queue for resps to RW
        void appendRWRespQueue_(const MemAccessPtr &);
        
        // Append L23 resp queue for resps to PF Ack
        void appendPFAckQueue_(const MemAccessPtr &);

        // Check if any input request is available to be scheduled on the L23 Banks
        bool isReqAvailableforBanks();

    	// Select the channel to pick the request from
        // Current options :
        //       BIU       - P0
        //       ICache    - P1 - RoundRobin Candidate
        //       LSU_Read  - P1 - RoundRobin Candidate
        //       LSU_Write - P1 - RoundRobin Candidate
        Channel arbitrateL23AccessReqs_(const uint32_t& , const uint32_t&);

	    // Allocating the cacheline in the L23 bbased on return from BIU/L3 or stat prefetcher
        void reloadL23Cache_(const MemAccessPtr&);

        // Return the resp to the master units
        void sendOutResp_(const MemAccessPtr&);

        // Send the request to the slave units
        void sendOutReq_(const MemAccessPtr&);

        // Check if the PFC has a read and write conflict to the same index in same cycle
        void checkAndSetPFCAccessConflict_(uint32_t curr_access_index, PFCAccessType curr_pfc_op) {
            
            uint64_t last_access_cycle = std::get<0>(pfc_index_conflict_tuple_);
            uint64_t curr_access_cycle = getClock()->currentCycle();

            uint32_t last_access_index = std::get<1>(pfc_index_conflict_tuple_);

            if (last_access_cycle == curr_access_cycle
             && last_access_index == curr_access_index) {
                ++num_pfc_index_conflicts_;
            }
            
            auto pfc_access_tuple = std::make_tuple(curr_access_cycle, curr_access_index, curr_pfc_op);
            pfc_index_conflict_tuple_ = pfc_access_tuple;
        }

        // Setting Hash Algorithm
        Hash set_HashAlgo_(std::string name) {
            Hash hash_algo = Hash::NA;

            if (name == "lsb-hash") {
                hash_algo = Hash::LSB;
            }
            else if (name == "rau-hash") {
                hash_algo = Hash::RAU;
            }
            else {
                sparta_assert(false, "Invalid hash algorithm!");
            }

            return hash_algo;
        }

        // Get a cacheline for Physical Address
        sparta::memory::addr_t get_PFC_Page_Addr_(const sparta::memory::addr_t& addr) {
            auto page_addr_in_kb = addr >> 10;
            return page_addr_in_kb >> pfc_page_size_shift_;
        }

        // Get a cacheline for Physical Address
        template<class T>
        sparta::memory::addr_t get_CL_Addr_(const T& ptr) {
            return ptr->getPAddr() >> line_size_shift_;
        }

        // LSB Hash
        template<class T>
        uint32_t get_LsbHash_(const T& ptr) {
            sparta::memory::addr_t cl_addr  = get_CL_Addr_(ptr);
            uint32_t               lsb_hash = cl_addr & ((num_banks_*num_rows_per_bank_) - 1);

            DLOG("Lsb-Hash for addr = " << HEX16(cl_addr) << " is HASH = " << HEX8(lsb_hash));

            return lsb_hash;
        }

        // Rau Hash
        template<class T>
        uint32_t get_RauHash_(const T& ptr) {

            olympia::RauHash*      rauHashInst  = olympia::RauHash::getInstance();
            sparta::memory::addr_t cl_addr      = get_CL_Addr_(ptr);
            uint32_t               rau_hash     = rauHashInst->get_Hash_(cl_addr);
            uint32_t               rau_hash_lsb = rau_hash & ((num_banks_*num_rows_per_bank_) - 1);

            DLOG("Rau-Hash for addr = " << HEX16(cl_addr) << " is HASH = " << HEX8(rau_hash));

            return rau_hash_lsb;
        }
        
        template<class T>
        uint32_t get_PFC_RauHash_(const T& ptr) {

            olympia::RauHash*      rauHashInst  = olympia::RauHash::getInstance();
            sparta::memory::addr_t cl_addr      = get_CL_Addr_(ptr);
            uint32_t               rau_hash     = rauHashInst->get_Hash_(cl_addr);

            DLOG("Rau-Hash for addr = " << HEX16(cl_addr) << " is HASH = " << HEX8(rau_hash));

            return rau_hash;
        }

        // Get a hash for Physical Address
        template<class T>
        uint32_t get_Hash_(const T& ptr) {

            if (hash_algo_ == Hash::LSB) {
                return get_LsbHash_(ptr);
            }
            else if (hash_algo_ == Hash::RAU) {
                return get_RauHash_(ptr);
            }
            else {
                sparta_assert(false, "Invalid hash algorithm!");
            }
        }

        // Select the row
        template<class T>
        uint32_t get_RowID_(const T& ptr) {
            uint32_t row_id = get_Hash_(ptr) & (num_rows_per_bank_-1);
            sparta_assert(row_id < num_rows_per_bank_, "l1_inst_row_id cannot be greater than num_rows_per_bank_");

            return row_id;
        }

        // Select the bank
        template<class T>
        uint32_t get_BankID_(const T& ptr) {
            uint32_t bank_id = get_Hash_(ptr) >> static_cast<uint32_t>(log2(num_rows_per_bank_));
            sparta_assert(bank_id < num_banks_, "l1_inst_bank_id cannot be greater than num_banks_");

            return bank_id;
        }

        // Does this miss_pending_buffer have ready entry?
        bool is_MRQ_Ready_(const uint32_t& bank_id, const uint32_t& row_id);
        
        // Do any miss_pending_buffer have ready entry?
        bool is_MRQ_Ready_();
    };

    class L2Tester;

    inline std::ostream & operator<<(std::ostream & os,
                                 const L23::Channel & channel)
    {
        switch (channel) {
            case L23::Channel::NO_ACCESS:    os << "NO_ACCESS";   break;
            case L23::Channel::BIU:          os << "BIU";   break;
            case L23::Channel::READWRITE:    os << "READWRITE";   break;
            case L23::Channel::ICACHE:       os << "ICACHE";   break;
            case L23::Channel::LSU_READ:     os << "LSU_READ";   break;
            case L23::Channel::LSU_WRITE:    os << "LSU_WRITE";   break;
            case L23::Channel::NUM_CHANNELS:
                    throw sparta::SpartaException("NUM_STATES cannot be a valid enum state.");
        }
        return os;
    }
}
