#include <gtest/gtest.h>
#include <munin/event_context.hpp>
#include <munin/horizontal_scrollbar.hpp>
#include <terminalpp/mouse.hpp>
TEST(
    a_bound_horizontal_scrollbar,
    follows_replacements_without_generating_intent)
{
    auto source = munin::make_bounded_range({10, 4, 0});
    auto bar = munin::make_horizontal_scrollbar_with_range(source);
    bar->set_size({5, 1});
    int clicks = 0;
    bar->on_scroll_right.connect([&] { ++clicks; });
    munin::event_context context;
    auto click = [&] {
        bar->event(
            terminalpp::mouse::event{
                terminalpp::mouse::event_type::left_button_down, {1, 1}
        },
            context);
    };
    click();
    click();
    EXPECT_EQ(clicks, 2);
    EXPECT_EQ(source->snapshot()->offset, 0);
    auto other = munin::make_bounded_range(*source->snapshot());
    bar | munin::with_range(other);
    source->set_offset(6);
    click();
    EXPECT_EQ(clicks, 3);
    other->set_offset(6);
    click();
    EXPECT_EQ(clicks, 3);
    bar->set_slider_position(6, 6);
    other->set_offset(0);
    click();
    EXPECT_EQ(clicks, 3);
    EXPECT_THROW(bar->set_range(nullptr), std::invalid_argument);
    bar->set_range(other);
    bar.reset();
    other->set_offset(2);
}
