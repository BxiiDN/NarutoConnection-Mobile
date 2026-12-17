// SPDX-License-Identifier: MIT
// Worker pool for asset streaming and an LRU byte-budgeted cache of decoded asset blobs.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace nsc {

class JobPool {
public:
    explicit JobPool(unsigned workers);
    ~JobPool();
    void submit(std::function<void()> job);
    void waitIdle();
    unsigned workers() const { return unsigned(threads_.size()); }
private:
    std::vector<std::thread> threads_;
    std::deque<std::function<void()>> q_;
    std::mutex m_;
    std::condition_variable cv_, idle_;
    unsigned busy_ = 0;
    bool stop_ = false;
};

using Blob = std::shared_ptr<const std::vector<uint8_t>>;

class AssetCache {
public:
    explicit AssetCache(uint64_t budgetBytes) : budget_(budgetBytes) {}
    Blob get(const std::string &key);                 // nullptr on miss; marks as most recently used
    void put(const std::string &key, Blob b);         // evicts least recently used entries beyond the budget
    void setBudget(uint64_t bytes);
    uint64_t bytes() const { std::lock_guard<std::mutex> l(m_); return bytes_; }
    size_t entries() const { std::lock_guard<std::mutex> l(m_); return map_.size(); }
    uint64_t hits() const { return hits_; }
    uint64_t misses() const { return misses_; }
    uint64_t evictions() const { return evictions_; }
private:
    void evictLocked();
    using Lru = std::list<std::pair<std::string, Blob>>;
    mutable std::mutex m_;
    Lru lru_;
    std::unordered_map<std::string, Lru::iterator> map_;
    uint64_t budget_, bytes_ = 0, hits_ = 0, misses_ = 0, evictions_ = 0;
};

// Budget for streamed assets from the total RAM: 20% of total, clamped to [256 MiB, 1.5 GiB]
// (8 GB Pad 6 -> 1.5 GiB; the rest stays for the GPU, the driver and the system).
uint64_t assetBudgetForRam(uint64_t memTotalBytes);

}  // namespace nsc
