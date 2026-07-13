#pragma once
#include <list>
#include "Order.hpp"

namespace ob {
class PriceLevel {
public:
    using OrderIt = std::list<Order>::iterator;

    OrderIt addOrder(const Order& order) {
        totalQty_ += order.qty;
        orders_.push_back(order);
        auto it = orders_.end();
        --it;
        return it;
    }

    Order& front() noexcept { return orders_.front(); }
    const Order& front() const noexcept { return orders_.front(); }

    void popFront() noexcept {
        totalQty_ -= orders_.front().qty;
        orders_.pop_front();
    }

    void erase(OrderIt it) noexcept {
        totalQty_ -= it->qty;
        orders_.erase(it);
    }

    void reduceTotalQty(Qty amount) noexcept { totalQty_ -= amount; }

    [[nodiscard]] bool empty() const noexcept { return orders_.empty(); }
    [[nodiscard]] Qty totalQty() const noexcept { return totalQty_; }
    [[nodiscard]] size_t orderCount() const noexcept { return orders_.size(); }

    const std::list<Order>& orders() const noexcept { return orders_; }

private:
    std::list<Order> orders_;
    Qty totalQty_ = 0;
};

} 
