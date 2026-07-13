#include <iostream>
#include <random>
#include <unordered_map>
#include <vector>
#include <cstdlib>
#include "OrderBook.hpp"

using namespace ob;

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
    [[nodiscard]] Qty sumQty(const std::unordered_map<OrderId, Qty>& qtyById) const {
        Qty total = 0;
        for (auto id : ids_) total += qtyById.at(id);
        return total;
    }

private:
    std::vector<OrderId> ids_;
    std::unordered_map<OrderId, size_t> idToIndex_;
};

int main(int argc, char** argv) {
    const int iterations = (argc > 1) ? std::atoi(argv[1]) : 100000;
    const uint32_t seed = (argc > 2) ? std::atoi(argv[2]) : 42;

    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> priceDist(95, 105);
    std::uniform_int_distribution<int> qtyDist(1, 50);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> actionDist(0, 99); 

    OrderBook book;
    OrderId nextId = 1;

    std::unordered_map<OrderId, Qty> restingGroundTruth;
    RandomPickSet liveIds;

    auto sumGroundTruth = [&]() {
        Qty total = 0;
        for (auto& [id, qty] : restingGroundTruth) total += qty;
        return total;
    };

    auto applyFillsToGroundTruth = [&](const std::vector<Fill>& fills, OrderId incomingId, Qty incomingSubmittedQty) {
        Qty incomingFilled = 0;
        for (const auto& f : fills) {
            auto it = restingGroundTruth.find(f.restingId);
            if (it != restingGroundTruth.end()) {
                it->second -= f.qty;
                if (it->second == 0) {
                    restingGroundTruth.erase(it);
                    liveIds.erase(f.restingId);
                }
            }
            if (f.incomingId == incomingId) incomingFilled += f.qty;
        }
        const Qty leftover = incomingSubmittedQty - incomingFilled;
        if (leftover > 0) {
            restingGroundTruth[incomingId] = leftover;
            liveIds.insert(incomingId);
        }
    };

    auto checkInvariants = [&](int i) {
        auto bid = book.bestBid();
        auto ask = book.bestAsk();
        if (bid && ask && *bid >= *ask) {
            std::cerr << "INVARIANT VIOLATED at iter " << i
                      << ": crossed book, bid=" << *bid << " ask=" << *ask << "\n";
            std::exit(1);
        }

        const Qty expected = sumGroundTruth();
        const Qty actual = book.totalRestingQty();
        if (expected != actual) {
            std::cerr << "INVARIANT VIOLATED at iter " << i
                      << ": expected resting qty=" << expected
                      << " but book reports=" << actual << "\n";
            std::exit(1);
        }
    };

    for (int i = 0; i < iterations; ++i) {
        const int action = actionDist(rng);

        if (action < 80 || liveIds.empty()) {
            // Add a random limit order.
            const Side side = sideDist(rng) == 0 ? Side::Buy : Side::Sell;
            const Price price = priceDist(rng);
            const Qty qty = qtyDist(rng);
            const OrderId id = nextId++;

            Order order(id, side, OrderType::Limit, price, qty);
            auto fills = book.addLimitOrder(order);
            applyFillsToGroundTruth(fills, id, qty);
        } else {
            const OrderId idToCancel = liveIds.pickRandom(rng);

            const bool cancelled = book.cancelOrder(idToCancel);
            if (!cancelled) {
                std::cerr << "INVARIANT VIOLATED at iter " << i
                          << ": ground truth says order " << idToCancel
                          << " is resting, but cancelOrder() returned false\n";
                std::exit(1);
            }
            restingGroundTruth.erase(idToCancel);
            liveIds.erase(idToCancel);
        }

        checkInvariants(i);
    }

    std::cout << iterations << " random operations, no invariant violations.\n";
    std::cout << "Final book: " << book.totalRestingQty() << " units resting.\n";
    return 0;
}