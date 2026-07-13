#pragma once
#include <map>
#include <optional>
#include <vector>
#include <functional>
#include <unordered_map>
#include "Order.hpp"
#include "PriceLevel.hpp"
#include "Fill.hpp"

namespace ob {

class OrderBook {
public:
    std::vector<Fill> addLimitOrder(Order order);
    std::vector<Fill> addMarketOrder(OrderId id, Side side, Qty qty);

    // O(1) average: hash lookup to find the order's price+iterator, then
    // a direct list::erase. No scanning the book to find what to remove.
    bool cancelOrder(OrderId id);

    ModifyResult modifyOrder(OrderId id, Qty newQty);

    [[nodiscard]] std::optional<Price> bestBid() const noexcept;
    [[nodiscard]] std::optional<Price> bestAsk() const noexcept;

    [[nodiscard]] Qty totalRestingQty() const noexcept;

    void printBook() const;

private:
    std::vector<Fill> match(Order& incoming);

    struct OrderLocation {
        Side side;
        Price price;
        PriceLevel::OrderIt it;
    };

    std::map<Price, PriceLevel, std::greater<Price>> bids_;
    std::map<Price, PriceLevel, std::less<Price>>    asks_;

    std::unordered_map<OrderId, OrderLocation> lookup_;
};

} 
