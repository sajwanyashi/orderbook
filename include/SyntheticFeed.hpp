#pragma once
#include <cstdint>
#include <vector>
#include "Order.hpp"

namespace ob {

enum class EventKind : uint8_t { AddLimit, AddMarket, Cancel, Modify };

struct SyntheticEvent {
    EventKind kind;
    OrderId id;         // used for AddLimit / AddMarket
    Side side;
    Price price;         // used for AddLimit only
    Qty qty;             // used for AddLimit / AddMarket / Modify (new qty)
    OrderId targetId;    // used for Cancel / Modify -- the order being acted on
};

struct SyntheticFeedConfig {
    Price minPrice;
    Price maxPrice;
    Price startMid;
    int targetMessages       = 1'000'000;
    double avgArrivalsPerTick = 5.0;   // Poisson lambda: bursty, not uniform, arrival rate
    int maxMidStep            = 2;     // random-walk step bound per simulated tick
    int maxPassiveOffset      = 20;    // ticks away from mid for a resting order

    // All four of these are shares of TOTAL events, and must sum to <= 1.0.
    // Whatever's left over becomes AddLimit. Defaults roughly match a
    // 40/30/20/10 Add/Cancel/Market/Modify split.
    double cancelProb  = 0.30;
    double modifyProb  = 0.10;
    double marketProb  = 0.20;

    double aggressiveProb = 0.15;  
    uint32_t seed = 42;
};

std::vector<SyntheticEvent> generateSyntheticFeed(const SyntheticFeedConfig& cfg);

} // namespace ob