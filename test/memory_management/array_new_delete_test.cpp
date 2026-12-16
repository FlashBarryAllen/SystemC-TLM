#include <gtest/gtest.h>

namespace {

int constructor_calls = 0;
int destructor_calls = 0;
int live_resources = 0;

class Item {
public:
    Item() : resource_(new int(42)) {
        ++constructor_calls;
        ++live_resources;
    }

    ~Item() {
        delete resource_;
        --live_resources;
        ++destructor_calls;
    }

private:
    int* resource_;
};

TEST(ArrayNewTest, NewArrayConstructsEveryElement) {
    constexpr int element_count = 3;
    constructor_calls = 0;

    Item* items = new Item[element_count];
    EXPECT_EQ(element_count, constructor_calls);
    delete[] items;
}

TEST(ArrayDeleteTest, DeleteArrayDestroysEveryElement) {
    constexpr int element_count = 3;
    constructor_calls = 0;
    destructor_calls = 0;
    live_resources = 0;

    Item* items = new Item[element_count];
    EXPECT_EQ(element_count, live_resources);

    // Each array element owns a resource, so every element must be destroyed.
    // Using scalar `delete` for memory allocated with `new[]` is undefined behavior.
    delete[] items;

    EXPECT_EQ(element_count, destructor_calls);
    EXPECT_EQ(0, live_resources);
}

}  // namespace
