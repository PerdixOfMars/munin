#include "assert_similar.hpp"

#include <gtest/gtest.h>
#include <munin/button.hpp>
#include <munin/event_context.hpp>
#include <munin/render_surface.hpp>
#include <munin/table.hpp>
#include <munin/view.hpp>
#include <munin/wrapped_text.hpp>
#include <terminalpp/mouse.hpp>
#include <terminalpp/virtual_key.hpp>

using namespace terminalpp::literals;
namespace {
void check(
    munin::component &text, std::vector<terminalpp::string> const &expected)
{
    terminalpp::canvas canvas(text.get_size());
    munin::render_surface surface{canvas};
    text.draw(surface, {{}, text.get_size()});
    assert_similar_canvas_block(expected, canvas);
}

TEST(table, reserves_last_column_wraps_both_cells_and_keeps_header)
{
    munin::table t{"Name", "Out"};
    t.set_size({10, 3});
    t.set_rows({
        {"abc de f", "Yes"},
        {"tail",     "No" }
    });
    t.set_focus();
    ASSERT_TRUE(t.scrollable());
    check(t, {"Name   Out"_ts, "abc de Yes"_ts, "f         "_ts});
    munin::event_context context;
    auto press = [&](auto k) { t.event(terminalpp::virtual_key{k}, context); };
    press(terminalpp::vk::end);
    press(terminalpp::vk::cursor_down);
    t.set_rows({
        {"abc de f", "Yes"},
        {"tail",     "No" }
    });
    check(t, {"Name   Out"_ts, "f         "_ts, "tail   No "_ts});
    press(terminalpp::vk::pgup);
    press(terminalpp::vk::cursor_up);
    check(t, {"Name   Out"_ts, "abc de Yes"_ts, "f         "_ts});
    t.set_size({12, 3});
    EXPECT_FALSE(t.scrollable());
    check(t, {"Name     Out"_ts, "abc de f Yes"_ts, "tail     No "_ts});
    t.set_rows({
        {"A", "Longer"}
    });
    check(t, {"Name  Out   "_ts, "A     Longer"_ts, "            "_ts});
    t.set_rows({});
    EXPECT_FALSE(t.scrollable());
}
TEST(table, scrolls_inside_a_tall_row_and_clamps_on_resize)
{
    munin::table t{"A", "B"};
    t.set_size({5, 2});
    t.set_rows({
        {"abcdef", "1234"},
        {"zz",     "99"  }
    });
    t.set_focus();
    munin::event_context context;
    auto press = [&](auto k) { t.event(terminalpp::virtual_key{k}, context); };
    press(terminalpp::vk::pgdn);
    check(t, {"A  B "_ts, "cd 34"_ts});
    press(terminalpp::vk::cursor_down);
    check(t, {"A  B "_ts, "ef   "_ts});
    press(terminalpp::vk::end);
    t.set_size({7, 2});
    check(t, {"A   B  "_ts, "zz  99 "_ts});
    press(terminalpp::vk::home);
    check(t, {"A   B  "_ts, "abc 123"_ts});
    t.set_size({0, 0});
    t.set_size({1, 1});
    check(t, {"A"_ts});
}
TEST(table, reflow_keeps_the_source_passage_in_either_column)
{
    munin::table t{"A", "B"};
    t.set_size({5, 2});
    t.set_rows({
        {"abcdefghijkl", "1234"},
        {"zz",           "99"  }
    });
    t.set_focus();
    munin::event_context context;
    auto down = [&] {
        t.event(terminalpp::virtual_key{terminalpp::vk::cursor_down}, context);
    };
    down();
    down();
    check(t, {"A  B "_ts, "ef   "_ts});
    t.set_size({7, 2});
    check(t, {"A   B  "_ts, "def 4  "_ts});
    t.set_rows({
        {"xy", "abcdefghijkl"},
        {"zz", "99"          }
    });
    down();
    down();
    check(t, {"A   B  "_ts, "    ghi"_ts});
    t.set_size({5, 2});
    check(t, {"A  B "_ts, "   gh"_ts});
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

TEST(wrapped_text, unrelated_key_preserves_focus_and_passage_without_redrawing)
{
    munin::wrapped_text text;
    text.set_content({"abcd efgh ijkl mnop"});
    text.set_size({4, 2});
    text.set_focus();
    munin::event_context context;
    text.event(terminalpp::virtual_key{terminalpp::vk::cursor_down}, context);
    check(text, {"efgh"_ts, "ijkl"_ts});
    bool redrawn = false;
    text.on_redraw.connect([&](auto const &) { redrawn = true; });
    text.event(terminalpp::virtual_key{terminalpp::vk::cursor_left}, context);
    EXPECT_FALSE(redrawn);
    EXPECT_TRUE(text.has_focus());
    check(text, {"efgh"_ts, "ijkl"_ts});
}

TEST(wrapped_text, ignores_scroll_keys_until_mouse_press_gives_focus)
{
    munin::wrapped_text text;
    text.set_content({"abcd efgh"});
    text.set_size({4, 1});
    munin::event_context context;
    terminalpp::virtual_key down{terminalpp::vk::cursor_down};
    text.event(down, context);
    EXPECT_FALSE(text.has_focus());
    check(text, {"abcd"_ts});
    text.event(
        terminalpp::mouse::event{
            terminalpp::mouse::event_type::left_button_down},
        context);
    ASSERT_TRUE(text.has_focus());
    text.event(down, context);
    check(text, {"efgh"_ts});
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
