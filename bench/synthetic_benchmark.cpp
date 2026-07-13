#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "OrderBook.hpp"
#include "FlatOrderBook.hpp"
#include "SyntheticFeed.hpp"

using namespace ob;
using Clock = std::chrono::steady_clock;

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

std::string withCommas(long long n) {
    std::string s = std::to_string(n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
}

int main(int argc, char** argv) {
    const int numMessages = (argc > 1) ? std::atoi(argv[1]) : 1'000'000;
    const uint32_t seed = (argc > 2) ? std::atoi(argv[2]) : 42;

    SyntheticFeedConfig cfg;
    cfg.minPrice = 9800;
    cfg.maxPrice = 10200;
    cfg.startMid = 10000;
    cfg.targetMessages = numMessages;
    cfg.seed = seed;

    const auto events = generateSyntheticFeed(cfg);

    std::array<long long, 4> counts{0, 0, 0, 0}; // Add, Cancel, Market, Modify
    for (const auto& ev : events) {
        switch (ev.kind) {
            case EventKind::AddLimit:  counts[0]++; break;
            case EventKind::Cancel:    counts[1]++; break;
            case EventKind::AddMarket: counts[2]++; break;
            case EventKind::Modify:    counts[3]++; break;
        }
    }
    const double total = static_cast<double>(events.size());

    auto runAndTime = [&](auto& book) {
        std::vector<long long> durations;
        durations.reserve(events.size());

        const auto start = Clock::now();
        for (const auto& ev : events) {
            const auto t0 = Clock::now();
            switch (ev.kind) {
                case EventKind::AddLimit:
                    book.addLimitOrder(Order(ev.id, ev.side, OrderType::Limit, ev.price, ev.qty));
                    break;
                case EventKind::AddMarket:
                    book.addMarketOrder(ev.id, ev.side, ev.qty);
                    break;
                case EventKind::Cancel:
                    book.cancelOrder(ev.targetId);
                    break;
                case EventKind::Modify:
                    book.modifyOrder(ev.targetId, ev.qty);
                    break;
            }
            const auto t1 = Clock::now();
            durations.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
        }
        const auto end = Clock::now();
        const double totalSeconds = std::chrono::duration<double>(end - start).count();

        return computeStats(durations, totalSeconds);
    };

    OrderBook mapBook;
    FlatOrderBook flatBook(cfg.minPrice, cfg.maxPrice);

    auto mapStats = runAndTime(mapBook);
    auto flatStats = runAndTime(flatBook);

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
        std::cerr << "\nEQUIVALENCE CHECK FAILED -- numbers below are not trustworthy.\n";
        return 1;
    }
    std::cout << "Equivalence check passed.\n\n";

    std::cout << "Synthetic feed\n";
    std::cout << "  " << withCommas(events.size()) << " events\n";
    std::cout << std::fixed << std::setprecision(1);
    std::cout << "    Add:     " << std::setw(9) << withCommas(counts[0])
              << "  (" << (counts[0] / total * 100) << "%)\n";
    std::cout << "    Cancel:  " << std::setw(9) << withCommas(counts[1])
              << "  (" << (counts[1] / total * 100) << "%)\n";
    std::cout << "    Execute: " << std::setw(9) << withCommas(counts[2])
              << "  (" << (counts[2] / total * 100) << "%)\n";
    std::cout << "    Modify:  " << std::setw(9) << withCommas(counts[3])
              << "  (" << (counts[3] / total * 100) << "%)\n";
    std::cout << "  Price band [" << cfg.minPrice << "," << cfg.maxPrice << "]\n";
    std::cout << "  Average " << cfg.avgArrivalsPerTick << " arrivals/tick\n";
    std::cout << "  Seed " << seed << "\n\n";

    std::cout << std::setprecision(0);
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
    std::cout << "p50 latency: " << (static_cast<double>(mapStats.p50Ns) / flatStats.p50Ns) << "x lower\n";
    std::cout << "p99 latency: " << (static_cast<double>(mapStats.p99Ns) / flatStats.p99Ns) << "x lower\n";
    std::cout << "p999 latency: " << (static_cast<double>(mapStats.p999Ns) / flatStats.p999Ns) << "x lower\n";

    return 0;
}