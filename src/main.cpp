#include "OrderBook.hpp"
#include <iostream>

using namespace ob;

int main() {
    OrderBook book;
    OrderId nextId = 1;

    auto submit = [&](Side side, Price price, Qty qty) {
        Order o(nextId++, side, OrderType::Limit, price, qty);
        std::cout << "\n>> Order " << o.id << " "
                  << (side == Side::Buy ? "BUY" : "SELL")
                  << " " << qty << " @ " << price << "\n";

        auto fills = book.addLimitOrder(o);
        for (const auto& f : fills) {
            std::cout << "   FILL: resting#" << f.restingId
                      << " x incoming#" << f.incomingId
                      << "  qty=" << f.qty << " @ " << f.price << "\n";
        }
        book.printBook();
    };

   
    submit(Side::Buy,  100, 10);
    submit(Side::Buy,  99,  20);
    submit(Side::Sell, 105, 15);
    submit(Side::Sell, 106, 5);

    submit(Side::Buy, 106, 25);

    submit(Side::Sell, 99, 5);

    return 0;
}
