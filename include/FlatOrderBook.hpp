#pragma once
#include <vector>
#include <optional>
#include <unordered_map>
#include "Order.hpp"
#include "PriceLevel.hpp"
#include "Fill.hpp"

namespace ob {

class FlatOrderBook {
public:
   
    FlatOrderBook(Price minPrice, Price maxPrice);

    std::vector<Fill> addLimitOrder(Order order);
    std::vector<Fill> addMarketOrder(OrderId id, Side side, Qty qty);
    bool cancelOrder(OrderId id);
    ModifyResult modifyOrder(OrderId id, Qty newQty);

    [[nodiscard]] std::optional<Price> bestBid() const noexcept;
    [[nodiscard]] std::optional<Price> bestAsk() const noexcept;

    
    [[nodiscard]] Qty totalRestingQty() const noexcept;

    void printBook() const;

private:
    std::vector<Fill> match(Order& incoming);

    [[nodiscard]] size_t indexOf(Price p) const;
    [[nodiscard]] Price priceOf(size_t idx) const noexcept {
        return minPrice_ + static_cast<Price>(idx);
    }

    void advanceBestBidDown() noexcept;
    void advanceBestAskUp() noexcept;

    struct OrderLocation {
        Side side;
        size_t idx;
        PriceLevel::OrderIt it;
    };

    Price  minPrice_;
    Price  maxPrice_;
    size_t range_;

    std::vector<PriceLevel> bidLevels_;
    std::vector<PriceLevel> askLevels_;

    int64_t bestBidIdx_ = -1;   
    size_t bestAskIdx_;         

    std::unordered_map<OrderId, OrderLocation> lookup_;
};

}