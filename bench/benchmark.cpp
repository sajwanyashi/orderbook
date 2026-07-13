

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>
#include <unordered_map>
#include <vector>
#include "OrderBook.hpp"
#include "FlatOrderBook.hpp"

using namespace ob;
using Clock = std::chrono::steady_clock;


class RandomPickSet {
public:
    void insert(OrderId id) {
        idToIndex_[id] = ids_.size();
        ids_.push_back(id);
    }
    void erase(OrderId id) {
        auto it = idToIndex_.find(id);
        const size_t idx = it->second;
        const OrderId lastId = ids_.back();
        ids_[idx] = lastId;
        idToIndex_[lastId] = idx;
        ids_.pop_back();
        idToIndex_.erase(it);
    }
    [[nodiscard]] OrderId pickRandom(std::mt19937& rng) const {
        return ids_[rng() % ids_.size()];
    }
    [[nodiscard]] bool empty() const noexcept { return ids_.empty(); }
    [[nodiscard]] size_t size() const noexcept { return ids_.size(); }

private:
    std::vector<OrderId> ids_;
    std::unordered_map<OrderId, size_t> idToIndex_;
};

struct Op {
    bool isCancel;
    OrderId id;
    Side side;
    Price price;
    Qty qty;
    OrderId cancelId;
};

struct LatencyStats {
    double opsPerSec;
    long long p50Ns, p99Ns, p999Ns;
};

LatencyStats computeStats(std::vector<long long>& durationsNs, double totalSeconds) {
    std::sort(durationsNs.begin(), durationsNs.end());
    const size_t n = durationsNs.size();
    auto pct = [&](double p) { return durationsNs[static_cast<size_t>(n * p)]; };
    return LatencyStats{
        static_cast<double>(n) / totalSeconds,
        pct(0.50), pct(0.99), pct(0.999)
    };
}

int main(int argc, char** argv) {
    const int numOps = (argc > 1) ? std::atoi(argv[1]) : 500000;
    const uint32_t seed = (argc > 2) ? std::atoi(argv[2]) : 42;

    const Price kMinPrice = (argc > 3) ? std::atoll(argv[3]) : 9800;
    const Price kMaxPrice = (argc > 4) ? std::atoll(argv[4]) : 10200;

    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> priceDist(kMinPrice, kMaxPrice);
    std::uniform_int_distribution<int> qtyDist(1, 50);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> actionDist(0, 99);

    std::vector<Op> ops;
    ops.reserve(numOps);
    {
        OrderBook scratch;
        RandomPickSet resting;
        OrderId nextId = 1;

        for (int i = 0; i < numOps; ++i) {
            const int action = actionDist(rng);
            if (action < 80 || resting.empty()) {
                Op op{false, nextId, sideDist(rng) == 0 ? Side::Buy : Side::Sell,
                      static_cast<Price>(priceDist(rng)), static_cast<Qty>(qtyDist(rng)), 0};
                auto fills = scratch.addLimitOrder(Order(op.id, op.side, OrderType::Limit, op.price, op.qty));
                Qty filled = 0;
                for (auto& f : fills) if (f.incomingId == op.id) filled += f.qty;
                if (filled < op.qty) resting.insert(op.id);
                nextId++;
                ops.push_back(op);
            } else {
                const OrderId idToCancel = resting.pickRandom(rng);
                Op op{true, 0, Side::Buy, 0, 0, idToCancel};
                scratch.cancelOrder(idToCancel);
                resting.erase(idToCancel);
                ops.push_back(op);
            }
        }
    }

    auto runAndTime = [&](auto& book) {
        std::vector<long long> durations;
        durations.reserve(ops.size());

        const auto start = Clock::now();
        for (const auto& op : ops) {
            const auto t0 = Clock::now();
            if (op.isCancel) {
                book.cancelOrder(op.cancelId);
            } else {
                book.addLimitOrder(Order(op.id, op.side, OrderType::Limit, op.price, op.qty));
            }
            const auto t1 = Clock::now();
            durations.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
        }
        const auto end = Clock::now();
        const double totalSeconds = std::chrono::duration<double>(end - start).count();

        return computeStats(durations, totalSeconds);
    };

    OrderBook mapBook;
    FlatOrderBook flatBook(kMinPrice, kMaxPrice);

    auto mapStats = runAndTime(mapBook);
    auto flatStats = runAndTime(flatBook);

    // Equivalence check: same workload, same rules -> must land in the
    // exact same final state, or the perf numbers above are meaningless.
    bool equivalent = true;
    if (mapBook.bestBid() != flatBook.bestBid()) {
        std::cerr << "MISMATCH: bestBid map=" << mapBook.bestBid().value_or(-1)
                  << " flat=" << flatBook.bestBid().value_or(-1) << "\n";
        equivalent = false;
    }
    if (mapBook.bestAsk() != flatBook.bestAsk()) {
        std::cerr << "MISMATCH: bestAsk map=" << mapBook.bestAsk().value_or(-1)
                  << " flat=" << flatBook.bestAsk().value_or(-1) << "\n";
        equivalent = false;
    }
    if (mapBook.totalRestingQty() != flatBook.totalRestingQty()) {
        std::cerr << "MISMATCH: totalRestingQty map=" << mapBook.totalRestingQty()
                  << " flat=" << flatBook.totalRestingQty() << "\n";
        equivalent = false;
    }
    if (!equivalent) {
        std::cerr << "\nEQUIVALENCE CHECK FAILED -- benchmark numbers below are not trustworthy.\n";
        return 1;
    }
    std::cout << "Equivalence check passed: both books reached an identical final state.\n\n";

    std::cout << std::fixed << std::setprecision(0);
    std::cout << "Ops replayed: " << ops.size() << "  (price band [" << kMinPrice << "," << kMaxPrice << "])\n\n";
    std::cout << std::left << std::setw(20) << ""
              << std::right << std::setw(15) << "orders/sec"
              << std::setw(12) << "p50 (ns)" << std::setw(12) << "p99 (ns)" << std::setw(12) << "p999 (ns)" << "\n";
    std::cout << std::left << std::setw(20) << "std::map (baseline)"
              << std::right << std::setw(15) << mapStats.opsPerSec
              << std::setw(12) << mapStats.p50Ns << std::setw(12) << mapStats.p99Ns << std::setw(12) << mapStats.p999Ns << "\n";
    std::cout << std::left << std::setw(20) << "flat array"
              << std::right << std::setw(15) << flatStats.opsPerSec
              << std::setw(12) << flatStats.p50Ns << std::setw(12) << flatStats.p99Ns << std::setw(12) << flatStats.p999Ns << "\n\n";
    std::cout << std::setprecision(2);   
    std::cout << "Throughput: " << (flatStats.opsPerSec / mapStats.opsPerSec) << "x\n";
    std::cout << "p99 latency: " << (static_cast<double>(mapStats.p99Ns) / flatStats.p99Ns) << "x lower\n";

    return 0;
}