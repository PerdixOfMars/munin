#include "assert_similar.hpp"

#include <gtest/gtest.h>
#include <munin/button.hpp>
#include <munin/event_context.hpp>
#include <munin/render_surface.hpp>
#include <munin/view.hpp>
#include <munin/wrapped_text.hpp>
#include <terminalpp/virtual_key.hpp>

using namespace terminalpp::literals;
namespace {
void check(
    munin::wrapped_text &text, std::vector<terminalpp::string> const &expected)
{
    terminalpp::canvas canvas(text.get_size());
    munin::render_surface surface{canvas};
    text.draw(surface, {{}, text.get_size()});
    assert_similar_canvas_block(expected, canvas);
}

TEST(wrapped_text, forward_traversal_leaves_after_resize_and_skips_fitting_text)
{
    auto text = std::make_shared<munin::wrapped_text>();
    auto next = munin::make_button("Next");
    auto group = munin::columns(text, next);
    text->set_content({"abcd efgh"});
    text->set_size({4, 1});
    text->set_focus();
    ASSERT_TRUE(text->has_focus());
    text->set_size({4, 2});
    group->focus_next();
    EXPECT_TRUE(next->has_focus());
    group->focus_previous();
    EXPECT_FALSE(text->has_focus());
}

TEST(wrapped_text, backward_traversal_leaves_after_content_shortens)
{
    auto text = std::make_shared<munin::wrapped_text>();
    auto previous = munin::make_button("Previous");
    auto group = munin::columns(previous, text);
    text->set_content({"abcd efgh"});
    text->set_size({4, 1});
    text->set_focus();
    ASSERT_TRUE(text->has_focus());
    text->set_content({"abcd"});
    group->focus_previous();
    EXPECT_TRUE(previous->has_focus());
    group->focus_next();
    EXPECT_FALSE(text->has_focus());
}

TEST(wrapped_text, wraps_words_and_splits_only_overlong_words)
{
    munin::wrapped_text text;
    text.set_content({"abc de fghij", "end"});
    text.set_size({4, 6});
    check(
        text,
        {"abc "_ts, "de  "_ts, "fghi"_ts, "j   "_ts, "    "_ts, "end "_ts});
    EXPECT_FALSE(text.scrollable());
    text.set_size({4, 5});
    EXPECT_TRUE(text.scrollable());
    text.set_size({0, 0});
    text.set_content({});
    text.set_size({1, 1});
    check(text, {" "_ts});
}

TEST(wrapped_text, scrolls_by_line_and_page_and_preserves_a_passage_on_resize)
{
    munin::wrapped_text text;
    text.set_content({"abcd efgh ijkl mnop qrst"});
    text.set_size({4, 2});
    text.set_focus();
    munin::event_context context;
    auto press = [&](auto key) {
        text.event(terminalpp::virtual_key{key}, context);
    };
    press(terminalpp::vk::cursor_up);
    check(text, {"abcd"_ts, "efgh"_ts});
    press(terminalpp::vk::cursor_down);
    check(text, {"efgh"_ts, "ijkl"_ts});
    press(terminalpp::vk::pgdn);
    press(terminalpp::vk::cursor_down);
    check(text, {"mnop"_ts, "qrst"_ts});
    press(terminalpp::vk::pgup);
    check(text, {"efgh"_ts, "ijkl"_ts});
    press(terminalpp::vk::end);
    text.set_content({"abcd efgh ijkl mnop qrst"});
    text.set_size({2, 2});
    check(text, {"mn"_ts, "op"_ts});
    press(terminalpp::vk::home);
    check(text, {"ab"_ts, "cd"_ts});
    text.set_content({"x"});
    check(text, {"x "_ts, "  "_ts});
}
}  // namespace
