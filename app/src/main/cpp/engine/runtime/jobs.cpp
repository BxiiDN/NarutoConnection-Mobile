// SPDX-License-Identifier: MIT
#include "jobs.h"

#include <algorithm>

namespace nsc {

JobPool::JobPool(unsigned n) {
    for (unsigned i = 0; i < std::max(1u, n); ++i)
        threads_.emplace_back([this] {
            for (;;) {
                std::function<void()> job;
                {
                    std::unique_lock<std::mutex> l(m_);
                    cv_.wait(l, [this] { return stop_ || !q_.empty(); });
                    if (stop_ && q_.empty()) return;
                    job = std::move(q_.front()); q_.pop_front(); ++busy_;
                }
                job();
                { std::lock_guard<std::mutex> l(m_); --busy_; if (q_.empty() && !busy_) idle_.notify_all(); }
            }
        });
}
JobPool::~JobPool() {
    { std::lock_guard<std::mutex> l(m_); stop_ = true; }
    cv_.notify_all();
    for (auto &t : threads_) t.join();
}
void JobPool::submit(std::function<void()> job) {
    { std::lock_guard<std::mutex> l(m_); q_.push_back(std::move(job)); }
    cv_.notify_one();
}
void JobPool::waitIdle() {
    std::unique_lock<std::mutex> l(m_);
    idle_.wait(l, [this] { return q_.empty() && !busy_; });
}

Blob AssetCache::get(const std::string &k) {
    std::lock_guard<std::mutex> l(m_);
    auto it = map_.find(k);
    if (it == map_.end()) { ++misses_; return nullptr; }
    lru_.splice(lru_.begin(), lru_, it->second);
    ++hits_;
    return it->second->second;
}
void AssetCache::put(const std::string &k, Blob b) {
    if (!b) return;
    std::lock_guard<std::mutex> l(m_);
    auto it = map_.find(k);
    if (it != map_.end()) { bytes_ -= it->second->second->size(); lru_.erase(it->second); map_.erase(it); }
    lru_.emplace_front(k, b);
    map_[k] = lru_.begin();
    bytes_ += b->size();
    evictLocked();
}
void AssetCache::setBudget(uint64_t n) { std::lock_guard<std::mutex> l(m_); budget_ = n; evictLocked(); }
void AssetCache::evictLocked() {
    // Keep at least the newest entry even if it alone exceeds the budget.
    while (bytes_ > budget_ && lru_.size() > 1) {
        auto &back = lru_.back();
        bytes_ -= back.second->size();
        map_.erase(back.first);
        lru_.pop_back();
        ++evictions_;
    }
}

uint64_t assetBudgetForRam(uint64_t total) {
    const uint64_t lo = 256ull << 20, hi = 1536ull << 20;
    return std::min(hi, std::max(lo, total / 5));
}

}  // namespace nsc
