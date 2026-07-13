#include "SyntheticFeed.hpp"
#include "OrderBook.hpp"
#include <algorithm>
#include <random>
#include <unordered_map>

namespace ob {

namespace {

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

private:
    std::vector<OrderId> ids_;
    std::unordered_map<OrderId, size_t> idToIndex_;
};

} // namespace

std::vector<SyntheticEvent> generateSyntheticFeed(const SyntheticFeedConfig& cfg) {
    std::vector<SyntheticEvent> events;
    events.reserve(cfg.targetMessages);

    std::mt19937 rng(cfg.seed);
    std::uniform_int_distribution<int> midStepDist(-cfg.maxMidStep, cfg.maxMidStep);
    std::poisson_distribution<int> arrivalsDist(cfg.avgArrivalsPerTick);
    std::uniform_int_distribution<int> offsetDist(1, cfg.maxPassiveOffset);
    std::uniform_int_distribution<int> qtyDist(1, 50);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_real_distribution<double> unitDist(0.0, 1.0);

    OrderBook scratch;
    RandomPickSet resting;
    OrderId nextId = 1;

    Price mid = cfg.startMid;
    const Price loBound = cfg.minPrice + cfg.maxPassiveOffset;
    const Price hiBound = cfg.maxPrice - cfg.maxPassiveOffset;

    const double cancelCut = cfg.cancelProb;
    const double modifyCut = cancelCut + cfg.modifyProb;
    const double marketCut = modifyCut + cfg.marketProb;

    while (static_cast<int>(events.size()) < cfg.targetMessages) {
        mid = std::clamp(mid + midStepDist(rng), loBound, hiBound);

        const int arrivals = arrivalsDist(rng);
        for (int a = 0; a < arrivals && static_cast<int>(events.size()) < cfg.targetMessages; ++a) {
            const double r = unitDist(rng);

            if (r < cancelCut && !resting.empty()) {
                const OrderId id = resting.pickRandom(rng);
                events.push_back({EventKind::Cancel, 0, Side::Buy, 0, 0, id});
                scratch.cancelOrder(id);
                resting.erase(id);
                continue;
            }

            if (r < modifyCut && !resting.empty()) {
                const OrderId id = resting.pickRandom(rng);
                const Qty newQty = qtyDist(rng);
                events.push_back({EventKind::Modify, 0, Side::Buy, 0, newQty, id});
                scratch.modifyOrder(id, newQty);
                continue;
            }

            const Side side = sideDist(rng) == 0 ? Side::Buy : Side::Sell;
            const Qty qty = qtyDist(rng);
            const OrderId id = nextId++;

            if (r < marketCut) {
                events.push_back({EventKind::AddMarket, id, side, 0, qty, 0});
                scratch.addMarketOrder(id, side, qty);
                continue;
            }

            const bool aggressive = unitDist(rng) < cfg.aggressiveProb;
            const int offset = offsetDist(rng);
            Price price = aggressive
                ? (side == Side::Buy ? mid + offset : mid - offset)
                : (side == Side::Buy ? mid - offset : mid + offset);
            price = std::clamp(price, cfg.minPrice, cfg.maxPrice);

            events.push_back({EventKind::AddLimit, id, side, price, qty, 0});

            auto fills = scratch.addLimitOrder(Order(id, side, OrderType::Limit, price, qty));
            Qty filled = 0;
            for (auto& f : fills) if (f.incomingId == id) filled += f.qty;
            if (filled < qty) resting.insert(id);
        }
    }

    return events;
}

} 