#include <gtest/gtest.h>

namespace {

int destructor_calls = 0;
int live_resources = 0;

class Item {
public:
    Item() : resource_(new int(42)) { ++live_resources; }

    ~Item() {
        delete resource_;
        --live_resources;
        ++destructor_calls;
    }

private:
    int* resource_;
};

TEST(ArrayPointerLeakTest, DeletingOnlyTheFirstObjectLeaksTheRest) {
    constexpr int item_count = 3;
    destructor_calls = 0;
    live_resources = 0;

    Item** items = new Item*[item_count];
    for (int i = 0; i < item_count; ++i) {
        items[i] = new Item;
    }

    delete items[0];
    EXPECT_EQ(1, destructor_calls);

    delete[] items;
    EXPECT_EQ(item_count - 1, live_resources);
    // items[1] and items[2] were not deleted; their objects and resources leak.
}

}  // namespace
