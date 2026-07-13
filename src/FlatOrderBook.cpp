#include "FlatOrderBook.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace ob {

FlatOrderBook::FlatOrderBook(Price minPrice, Price maxPrice)
    : minPrice_(minPrice),
      maxPrice_(maxPrice),
      range_(static_cast<size_t>(maxPrice - minPrice + 1)),
      bidLevels_(range_),
      askLevels_(range_),
      bestAskIdx_(range_) {
    if (maxPrice <= minPrice) {
        throw std::invalid_argument("FlatOrderBook: maxPrice must exceed minPrice");
    }
}

size_t FlatOrderBook::indexOf(Price p) const {
    if (p < minPrice_ || p > maxPrice_) {
        throw std::out_of_range("FlatOrderBook: price outside configured range");
    }
    return static_cast<size_t>(p - minPrice_);
}

void FlatOrderBook::advanceBestBidDown() noexcept {
    while (bestBidIdx_ >= 0 && bidLevels_[static_cast<size_t>(bestBidIdx_)].empty()) {
        --bestBidIdx_;
    }
}

void FlatOrderBook::advanceBestAskUp() noexcept {
    while (bestAskIdx_ < range_ && askLevels_[bestAskIdx_].empty()) {
        ++bestAskIdx_;
    }
}

std::vector<Fill> FlatOrderBook::match(Order& incoming) {
    std::vector<Fill> fills;
    fills.reserve(4);

    if (incoming.side == Side::Buy) {
        while (incoming.qty > 0 && bestAskIdx_ < range_ &&
               (incoming.type == OrderType::Market || priceOf(bestAskIdx_) <= incoming.price)) {
            PriceLevel& level = askLevels_[bestAskIdx_];

            while (incoming.qty > 0 && !level.empty()) {
                Order& resting = level.front();
                const Qty tradeQty = std::min(incoming.qty, resting.qty);

                fills.push_back({resting.id, incoming.id, priceOf(bestAskIdx_), tradeQty});

                incoming.qty -= tradeQty;
                resting.qty  -= tradeQty;
                level.reduceTotalQty(tradeQty);

                if (resting.qty == 0) {
                    lookup_.erase(resting.id);
                    level.popFront();
                }
            }

            if (level.empty()) advanceBestAskUp();
            else break;
        }
    } else { // Sell
        while (incoming.qty > 0 && bestBidIdx_ >= 0 &&
               (incoming.type == OrderType::Market ||
                priceOf(static_cast<size_t>(bestBidIdx_)) >= incoming.price)) {
            PriceLevel& level = bidLevels_[static_cast<size_t>(bestBidIdx_)];

            while (incoming.qty > 0 && !level.empty()) {
                Order& resting = level.front();
                const Qty tradeQty = std::min(incoming.qty, resting.qty);

                fills.push_back({resting.id, incoming.id,
                                  priceOf(static_cast<size_t>(bestBidIdx_)), tradeQty});

                incoming.qty -= tradeQty;
                resting.qty  -= tradeQty;
                level.reduceTotalQty(tradeQty);

                if (resting.qty == 0) {
                    lookup_.erase(resting.id);
                    level.popFront();
                }
            }

            if (level.empty()) advanceBestBidDown();
            else break;
        }
    }

    return fills;
}

std::vector<Fill> FlatOrderBook::addLimitOrder(Order order) {
    auto fills = match(order);

    if (order.qty > 0) {
        const size_t idx = indexOf(order.price);
        if (order.side == Side::Buy) {
            auto it = bidLevels_[idx].addOrder(order);
            lookup_[order.id] = OrderLocation{order.side, idx, it};
            if (static_cast<int64_t>(idx) > bestBidIdx_) bestBidIdx_ = static_cast<int64_t>(idx);
        } else {
            auto it = askLevels_[idx].addOrder(order);
            lookup_[order.id] = OrderLocation{order.side, idx, it};
            if (idx < bestAskIdx_) bestAskIdx_ = idx;
        }
    }

    return fills;
}

std::vector<Fill> FlatOrderBook::addMarketOrder(OrderId id, Side side, Qty qty) {
    Order incoming(id, side, OrderType::Market, 0, qty);
    return match(incoming);
}

bool FlatOrderBook::cancelOrder(OrderId id) {
    auto found = lookup_.find(id);
    if (found == lookup_.end()) return false;

    const Side   side = found->second.side;
    const size_t idx  = found->second.idx;
    const auto   it   = found->second.it;

    if (side == Side::Buy) {
        bidLevels_[idx].erase(it);
        if (bidLevels_[idx].empty() && static_cast<int64_t>(idx) == bestBidIdx_) {
            advanceBestBidDown();
        }
    } else {
        askLevels_[idx].erase(it);
        if (askLevels_[idx].empty() && idx == bestAskIdx_) {
            advanceBestAskUp();
        }
    }

    lookup_.erase(found);
    return true;
}

ModifyResult FlatOrderBook::modifyOrder(OrderId id, Qty newQty) {
    auto found = lookup_.find(id);
    if (found == lookup_.end()) return ModifyResult{false, {}};

    const Side      side  = found->second.side;
    const Price     price = priceOf(found->second.idx);
    const OrderType type  = found->second.it->type;

    cancelOrder(id);

    Order refreshed(id, side, type, price, newQty);
    auto fills = addLimitOrder(refreshed);
    return ModifyResult{true, std::move(fills)};
}

std::optional<Price> FlatOrderBook::bestBid() const noexcept {
    if (bestBidIdx_ < 0) return std::nullopt;
    return priceOf(static_cast<size_t>(bestBidIdx_));
}

std::optional<Price> FlatOrderBook::bestAsk() const noexcept {
    if (bestAskIdx_ >= range_) return std::nullopt;
    return priceOf(bestAskIdx_);
}

Qty FlatOrderBook::totalRestingQty() const noexcept {
    Qty total = 0;
    for (const auto& level : bidLevels_) total += level.totalQty();
    for (const auto& level : askLevels_) total += level.totalQty();
    return total;
}

void FlatOrderBook::printBook() const {
    std::cout << "----- ASKS (low->high) -----\n";
    for (size_t i = 0; i < range_; ++i) {
        if (!askLevels_[i].empty()) {
            std::cout << "  " << priceOf(i) << "  x" << askLevels_[i].totalQty()
                      << "  (" << askLevels_[i].orderCount() << " orders)\n";
        }
    }
    std::cout << "----- BIDS (high->low) -----\n";
    for (size_t i = range_; i-- > 0;) {
        if (!bidLevels_[i].empty()) {
            std::cout << "  " << priceOf(i) << "  x" << bidLevels_[i].totalQty()
                      << "  (" << bidLevels_[i].orderCount() << " orders)\n";
        }
    }
    std::cout << "-----------------------------\n";
}

} 