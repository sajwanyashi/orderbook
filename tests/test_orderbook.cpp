#include <iostream>
#include <string>
#include <vector>
#include <functional>
#include "OrderBook.hpp"

namespace testing {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

struct Registrar {
    Registrar(const std::string& name, std::function<void()> fn) {
        registry().push_back({name, std::move(fn)});
    }
};

inline int failures = 0;
inline std::string currentTest;

} 
#define CONCAT_(a, b) a##b
#define CONCAT(a, b) CONCAT_(a, b)

#define TEST_CASE(name) \
    void CONCAT(TEST_FN_, __LINE__)(); \
    static testing::Registrar CONCAT(REG_, __LINE__)(name, CONCAT(TEST_FN_, __LINE__)); \
    void CONCAT(TEST_FN_, __LINE__)()

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "  [FAIL] " << testing::currentTest << ": CHECK(" #cond ") at line " << __LINE__ << "\n"; \
            testing::failures++; \
        } \
    } while (0)


#define REQUIRE(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "  [FAIL] " << testing::currentTest << ": REQUIRE(" #cond ") at line " << __LINE__ << "\n"; \
            testing::failures++; \
            return; \
        } \
    } while (0)

using namespace ob;

TEST_CASE("simple full fill") {
    testing::currentTest = "simple full fill";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Sell, OrderType::Limit, 100, 10));
    auto fills = book.addLimitOrder(Order(2, Side::Buy, OrderType::Limit, 100, 10));

    REQUIRE(fills.size() == 1);
    CHECK(fills[0].restingId == 1);
    CHECK(fills[0].incomingId == 2);
    CHECK(fills[0].qty == 10);
    CHECK(fills[0].price == 100);
    CHECK(!book.bestAsk().has_value()); 

}

TEST_CASE("partial fill leaves remainder resting") {
    testing::currentTest = "partial fill leaves remainder resting";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Sell, OrderType::Limit, 100, 5));
    auto fills = book.addLimitOrder(Order(2, Side::Buy, OrderType::Limit, 100, 12));

    REQUIRE(fills.size() == 1);
    CHECK(fills[0].qty == 5);
    CHECK(!book.bestAsk().has_value());   
    REQUIRE(book.bestBid().has_value());
    CHECK(*book.bestBid() == 100);
    CHECK(book.totalRestingQty() == 7);  
}

TEST_CASE("sweeps multiple price levels") {
    testing::currentTest = "sweeps multiple price levels";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Sell, OrderType::Limit, 100, 5));
    book.addLimitOrder(Order(2, Side::Sell, OrderType::Limit, 101, 5));
    book.addLimitOrder(Order(3, Side::Sell, OrderType::Limit, 102, 5));

    auto fills = book.addLimitOrder(Order(4, Side::Buy, OrderType::Limit, 102, 12));

    REQUIRE(fills.size() == 3);
    CHECK(fills[0].price == 100);
    CHECK(fills[1].price == 101);
    CHECK(fills[2].price == 102);
    CHECK(fills[2].qty == 2); 
    REQUIRE(book.bestAsk().has_value());
    CHECK(*book.bestAsk() == 102);        
    CHECK(book.totalRestingQty() == 3);
}

TEST_CASE("cancel removes only the targeted order, FIFO intact for others") {
    testing::currentTest = "cancel removes only the targeted order, FIFO intact for others";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Buy, OrderType::Limit, 100, 5));
    book.addLimitOrder(Order(2, Side::Buy, OrderType::Limit, 100, 7));
    book.addLimitOrder(Order(3, Side::Buy, OrderType::Limit, 100, 9));

    REQUIRE(book.cancelOrder(2)); 
    CHECK(book.totalRestingQty() == 14); 

    auto fills = book.addLimitOrder(Order(4, Side::Sell, OrderType::Limit, 100, 14));
    REQUIRE(fills.size() == 2);
    CHECK(fills[0].restingId == 1);
    CHECK(fills[0].qty == 5);
    CHECK(fills[1].restingId == 3);
    CHECK(fills[1].qty == 9);

    CHECK(!book.cancelOrder(2));  
    CHECK(!book.cancelOrder(999)); 
}

TEST_CASE("market order against empty book fills nothing") {
    testing::currentTest = "market order against empty book fills nothing";
    OrderBook book;
    auto fills = book.addMarketOrder(1, Side::Buy, 100);
    CHECK(fills.empty());
    CHECK(book.totalRestingQty() == 0);
}

TEST_CASE("market order partially fills then the rest is discarded") {
    testing::currentTest = "market order partially fills then the rest is discarded";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Sell, OrderType::Limit, 100, 4));
    auto fills = book.addMarketOrder(2, Side::Buy, 10);

    REQUIRE(fills.size() == 1);
    CHECK(fills[0].qty == 4);
    CHECK(book.totalRestingQty() == 0); 
}

TEST_CASE("modify loses time priority") {
    testing::currentTest = "modify loses time priority";
    OrderBook book;
    book.addLimitOrder(Order(1, Side::Buy, OrderType::Limit, 100, 5));
    book.addLimitOrder(Order(2, Side::Buy, OrderType::Limit, 100, 5));

    auto result = book.modifyOrder(1, 20); 
    REQUIRE(result.found);
    CHECK(result.fills.empty()); 

    
    auto fills = book.addLimitOrder(Order(3, Side::Sell, OrderType::Limit, 100, 5));
    REQUIRE(fills.size() == 1);
    CHECK(fills[0].restingId == 2);

    CHECK(!book.modifyOrder(999, 10).found);
}

int main() {
    for (auto& tc : testing::registry()) {
        testing::currentTest = tc.name;
        tc.fn();
    }
    if (testing::failures == 0) {
        std::cout << testing::registry().size() << " test cases, all passed.\n";
        return 0;
    }
    std::cerr << testing::failures << " check(s) failed.\n";
    return 1;
}
