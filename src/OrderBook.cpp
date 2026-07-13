#include "OrderBook.hpp"
#include <algorithm>
#include <iostream>
#include <limits>

namespace ob {

std::vector<Fill> OrderBook::match(Order& incoming) {
    std::vector<Fill> fills;
    fills.reserve(4);

    if (incoming.side == Side::Buy) {
        auto it = asks_.begin();
        while (incoming.qty > 0 && it != asks_.end() && it->first <= incoming.price) {
            PriceLevel& level = it->second;

            while (incoming.qty > 0 && !level.empty()) {
                Order& resting = level.front();
                const Qty tradeQty = std::min(incoming.qty, resting.qty);

                fills.push_back({resting.id, incoming.id, it->first, tradeQty});

                incoming.qty -= tradeQty;
                resting.qty  -= tradeQty;
                level.reduceTotalQty(tradeQty);

                if (resting.qty == 0) {
                    lookup_.erase(resting.id);
                    level.popFront();
                }
            }

            if (level.empty()) {
                it = asks_.erase(it);
            } else {
                break;
            }
        }
    } else { // Side::Sell
        auto it = bids_.begin();
        while (incoming.qty > 0 && it != bids_.end() && it->first >= incoming.price) {
            PriceLevel& level = it->second;

            while (incoming.qty > 0 && !level.empty()) {
                Order& resting = level.front();
                const Qty tradeQty = std::min(incoming.qty, resting.qty);

                fills.push_back({resting.id, incoming.id, it->first, tradeQty});

                incoming.qty -= tradeQty;
                resting.qty  -= tradeQty;
                level.reduceTotalQty(tradeQty);

                if (resting.qty == 0) {
                    lookup_.erase(resting.id);
                    level.popFront();
                }
            }

            if (level.empty()) {
                it = bids_.erase(it);
            } else {
                break;
            }
        }
    }

    return fills;
}

std::vector<Fill> OrderBook::addLimitOrder(Order order) {
    auto fills = match(order);

    if (order.qty > 0) {
        PriceLevel::OrderIt it;
        if (order.side == Side::Buy) {
            it = bids_[order.price].addOrder(order);
        } else {
            it = asks_[order.price].addOrder(order);
        }
        lookup_[order.id] = OrderLocation{order.side, order.price, it};
    }

    return fills;
}

std::vector<Fill> OrderBook::addMarketOrder(OrderId id, Side side, Qty qty) {
    const Price sentinelPrice = (side == Side::Buy)
        ? std::numeric_limits<Price>::max()
        : std::numeric_limits<Price>::min();

    Order incoming(id, side, OrderType::Market, sentinelPrice, qty);
    auto fills = match(incoming);

    return fills;
}

bool OrderBook::cancelOrder(OrderId id) {
    auto found = lookup_.find(id);
    if (found == lookup_.end()) {
        return false; // already filled, already cancelled, or never existed
    }

    const Side  side  = found->second.side;
    const Price price = found->second.price;
    const auto  it     = found->second.it;

    if (side == Side::Buy) {
        auto levelIt = bids_.find(price);
        levelIt->second.erase(it);
        if (levelIt->second.empty()) {
            bids_.erase(levelIt); 
        }
    } else {
        auto levelIt = asks_.find(price);
        levelIt->second.erase(it);
        if (levelIt->second.empty()) {
            asks_.erase(levelIt);
        }
    }

    lookup_.erase(found);
    return true;
}

ModifyResult OrderBook::modifyOrder(OrderId id, Qty newQty) {
    auto found = lookup_.find(id);
    if (found == lookup_.end()) {
        return ModifyResult{false, {}};
    }

    const Side      side  = found->second.side;
    const Price     price = found->second.price;
    const OrderType type  = found->second.it->type;

    cancelOrder(id);

    Order refreshed(id, side, type, price, newQty);
    auto fills = addLimitOrder(refreshed);

    return ModifyResult{true, std::move(fills)};
}

std::optional<Price> OrderBook::bestBid() const noexcept {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const noexcept {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

Qty OrderBook::totalRestingQty() const noexcept {
    Qty total = 0;
    for (const auto& [price, level] : bids_) total += level.totalQty();
    for (const auto& [price, level] : asks_) total += level.totalQty();
    return total;
}

void OrderBook::printBook() const {
    std::cout << "----- ASKS (low->high) -----\n";
    for (auto it = asks_.rbegin(); it != asks_.rend(); ++it) {
        std::cout << "  " << it->first << "  x" << it->second.totalQty()
                  << "  (" << it->second.orderCount() << " orders)\n";
    }
    std::cout << "----- BIDS (high->low) -----\n";
    for (const auto& [price, level] : bids_) {
        std::cout << "  " << price << "  x" << level.totalQty()
                  << "  (" << level.orderCount() << " orders)\n";
    }
    std::cout << "-----------------------------\n";
}

} 
