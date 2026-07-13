#pragma once
#include <vector>
#include "Order.hpp"

namespace ob {

struct Fill {
    OrderId restingId;
    OrderId incomingId;
    Price   price;
    Qty     qty;
};

struct ModifyResult {
    bool found = false;
    std::vector<Fill> fills;
};

} 