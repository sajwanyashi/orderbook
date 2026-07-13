#pragma once
#include <cstdint>

namespace ob {

using Price   = int64_t;
using Qty     = int64_t;
using OrderId = uint64_t;

enum class Side : uint8_t { Buy = 0, Sell = 1 };
enum class OrderType : uint8_t { Limit = 0, Market = 1 };

struct Order {
    OrderId   id;
    Side      side;
    OrderType type;
    Price     price;   
    Qty       qty;     

    Order(OrderId id_, Side side_, OrderType type_, Price price_, Qty qty_) noexcept
        : id(id_), side(side_), type(type_), price(price_), qty(qty_) {}
};

} 
