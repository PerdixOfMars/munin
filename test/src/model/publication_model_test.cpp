#include <gtest/gtest.h>
#include <munin/publication_model.hpp>

TEST(a_publication, installs_all_projections_before_the_first_observer)
{
    auto root = munin::make_publication_model(1);
    std::shared_ptr<munin::model<int> const> first, second;
    std::vector<int> order;
    auto a = root->observe([&] {
        EXPECT_EQ(4, *first->snapshot());
        EXPECT_EQ(6, *second->snapshot());
        order.push_back(0);
    });
    first = munin::derive(root, [](int n) { return n * 2; });
    second = munin::derive(root, [](int n) { return n * 3; });
    auto old = first->snapshot();
    auto b = first->observe([&] {
        EXPECT_EQ(6, *second->snapshot());
        order.push_back(1);
    });
    auto c = second->observe([&] { order.push_back(2); });
    root->set(2);
    root->set(2);
    EXPECT_EQ(2, *old);
    EXPECT_EQ((std::vector<int>{0, 1, 2, 0}), order);
}

TEST(a_publication, keeps_the_previous_revision_when_preparation_fails)
{
    auto root = munin::make_publication_model(1);
    auto first = munin::derive(root, [](int i) { return i; });
    auto second = munin::derive(root, [](int i) {
        if (i == 2) throw std::runtime_error("projection");
        return i + 1;
    });
    int calls = 0;
    auto c = first->observe([&] { ++calls; });
    EXPECT_THROW(root->set(2), std::runtime_error);
    EXPECT_EQ(1, *root->snapshot());
    EXPECT_EQ(1, *first->snapshot());
    EXPECT_EQ(2, *second->snapshot());
    EXPECT_EQ(0, calls);
    root->set(3);
    EXPECT_EQ(3, *first->snapshot());
    EXPECT_EQ(1, calls);
}

TEST(
    a_projection, retains_equivalent_values_and_publishes_non_comparable_values)
{
    struct opaque
    {
        int i;
    };
    auto root = munin::make_publication_model(1);
    auto parity = munin::derive(
        root,
        [](int i) { return i; },
        [](int a, int b) { return a % 2 == b % 2; });
    auto data = munin::derive(root, [](int i) { return opaque{i}; });
    auto old = parity->snapshot();
    int calls = 0;
    auto c = data->observe([&] { ++calls; });
    root->set(3);
    EXPECT_EQ(old, parity->snapshot());
    root->set(4);
    root->set(4);
    EXPECT_EQ(4, *parity->snapshot());
    EXPECT_EQ(4, data->snapshot()->i);
    EXPECT_EQ(3, calls);
}

TEST(a_projection, retains_its_root_until_disposed_and_stops_evaluating)
{
    auto root = munin::make_publication_model(1);
    std::weak_ptr weak = root;
    int calls = 0;
    auto project = [&](int i) {
        ++calls;
        return i;
    };
    auto value = munin::derive(root, project);
    root.reset();
    EXPECT_FALSE(weak.expired());
    root = weak.lock();
    value.reset();
    root->set(2);
    EXPECT_EQ(1, calls);
    root.reset();
    EXPECT_TRUE(weak.expired());
    EXPECT_THROW((void)munin::derive(root, project), std::invalid_argument);
}
