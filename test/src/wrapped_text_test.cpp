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

TEST(table, fitting_rows_accept_focus_but_an_empty_table_does_not)
{
    munin::table t{"A", "B"};
    t.set_size({5, 3});
    ASSERT_FALSE(t.scrollable());
    t.set_focus();
    EXPECT_FALSE(t.has_focus());

    t.set_rows({
        {"a", "1"}
    });
    ASSERT_FALSE(t.scrollable());
    t.set_focus();
    ASSERT_TRUE(t.has_focus());
    t.lose_focus();

    t.set_rows({
        {"a", "1"},
        {"b", "2"}
    });
    ASSERT_FALSE(t.scrollable());
    t.set_focus();
    EXPECT_TRUE(t.has_focus());
}

TEST(wrapped_text, focus_requires_overflow_when_entering_the_reader)
{
    munin::wrapped_text text;
    text.set_size({4, 1});
    text.set_content({"abcd"});
    text.set_focus();
    EXPECT_FALSE(text.has_focus());
    text.set_content({"abcde"});
    text.set_focus();
    EXPECT_TRUE(text.has_focus());
}

TEST(
    table,
    wraps_an_overlong_word_after_a_short_word_without_reusing_the_previous_break)
{
    munin::table t{"A", "B"};
    t.set_size({6, 4});
    t.set_rows({
        {"a bcdef", "X"}
    });
    check(t, {"A    B"_ts, "a    X"_ts, "bcde  "_ts, "f     "_ts});
}

TEST(wrapped_text, retains_source_position_through_intermediate_widths_and_fit)
{
    munin::wrapped_text text;
    text.set_content({"abcdefgh"});
    text.set_size({2, 1});
    text.set_focus();
    munin::event_context context;
    text.event(terminalpp::virtual_key{terminalpp::vk::cursor_down}, context);
    text.set_size({3, 1});
    text.set_size({8, 1});
    text.set_size({2, 1});
    check(text, {"cd"_ts});
    text.set_content({"abcdefghij"});
    check(text, {"ab"_ts});
}
TEST(table, retains_a_row_through_resize_until_the_reader_moves)
{
    munin::table t{"A", "B"};
    t.set_rows({
        {"a", "1"},
        {"b", "2"},
        {"c", "3"}
    });
    t.set_size({3, 2});
    t.set_focus();
    munin::event_context context;
    t.event(terminalpp::virtual_key{terminalpp::vk::end}, context);
    t.set_size({3, 4});
    t.set_size({3, 2});
    check(t, {"A B"_ts, "c 3"_ts});
    t.event(terminalpp::virtual_key{terminalpp::vk::home}, context);
    t.set_size({3, 4});
    t.set_size({3, 2});
    check(t, {"A B"_ts, "a 1"_ts});
}
TEST(wrapped_text, only_movement_redraws_at_either_limit)
{
    munin::wrapped_text text;
    text.set_size({2, 1});
    text.set_content({"abcd"});
    text.set_focus();
    munin::event_context context;
    int redraws = 0;
    text.on_redraw.connect([&](auto const &) { ++redraws; });
    auto press = [&](auto key) {
        text.event(terminalpp::virtual_key{key}, context);
    };
    using terminalpp::vk;
    press(vk::home);
    press(vk::pgup);
    press(vk::cursor_up);
    EXPECT_EQ(redraws, 0);
    press(vk::cursor_down);
    check(text, {"cd"_ts});
    EXPECT_EQ(redraws, 1);
    press(vk::end);
    press(vk::pgdn);
    press(vk::cursor_down);
    EXPECT_EQ(redraws, 1);
    press(vk::cursor_up);
    check(text, {"ab"_ts});
    EXPECT_EQ(redraws, 2);
}

TEST(table, page_keys_move_by_body_height_and_clamp_a_partial_page)
{
    munin::table t{"A", "B"};
    t.set_size({3, 3});
    t.set_rows({
        {"a", "1"},
        {"b", "2"},
        {"c", "3"},
        {"d", "4"},
        {"e", "5"}
    });
    t.set_focus();
    munin::event_context context;
    auto press = [&](auto key) {
        t.event(terminalpp::virtual_key{key}, context);
    };
    using terminalpp::vk;
    press(vk::pgdn);
    check(t, {"A B"_ts, "c 3"_ts, "d 4"_ts});
    press(vk::pgdn);
    check(t, {"A B"_ts, "d 4"_ts, "e 5"_ts});
    press(vk::pgup);
    check(t, {"A B"_ts, "b 2"_ts, "c 3"_ts});
    press(vk::pgup);
    check(t, {"A B"_ts, "a 1"_ts, "b 2"_ts});
}

TEST(table, changing_rows_reports_only_transitions_across_the_fit_boundary)
{
    munin::table t{"A", "B"};
    t.set_size({3, 2});
    std::vector<bool> changes;
    t.on_scrollable_changed.connect(
        [&](bool overflow) { changes.push_back(overflow); });
    t.set_rows({
        {"a", "1"}
    });
    EXPECT_TRUE(changes.empty());
    t.set_rows({
        {"ab", "1"}
    });
    EXPECT_EQ(changes, std::vector<bool>{true});
    t.set_rows({
        {"a", "1"},
        {"b", "2"}
    });
    EXPECT_EQ(changes, std::vector<bool>{true});
    t.set_rows({});
    EXPECT_EQ(changes, (std::vector<bool>{true, false}));
    check(t, {"A B"_ts, "   "_ts});
}

TEST(table, resizing_reports_overflow_only_while_body_lines_are_available)
{
    munin::table t{"A", "B"};
    t.set_rows({
        {"a", "1"},
        {"b", "2"}
    });
    std::vector<bool> changes;
    t.on_scrollable_changed.connect(
        [&](bool overflow) { changes.push_back(overflow); });
    t.set_size({3, 0});
    t.set_size({0, 2});
    t.set_size({3, 1});
    check(t, {"A B"_ts});
    EXPECT_TRUE(changes.empty());
    t.set_size({3, 2});
    t.set_size({4, 2});
    EXPECT_EQ(changes, std::vector<bool>{true});
    t.set_size({4, 3});
    t.set_size({4, 4});
    EXPECT_EQ(changes, (std::vector<bool>{true, false}));
}

TEST(table, unchanged_rows_and_size_keep_the_viewport_without_redrawing)
{
    munin::table t{"A", "B"};
    t.set_size({3, 2});
    t.set_rows({
        {"a", "1"},
        {"b", "2"}
    });
    t.set_focus();
    munin::event_context context;
    t.event(terminalpp::virtual_key{terminalpp::vk::end}, context);
    int redraws = 0;
    t.on_redraw.connect([&](auto const &) { ++redraws; });
    t.set_rows({
        {"a", "1"},
        {"b", "2"}
    });
    t.set_size({3, 2});
    EXPECT_EQ(redraws, 0);
    check(t, {"A B"_ts, "b 2"_ts});
    t.set_rows({
        {"c", "3"},
        {"d", "4"}
    });
    EXPECT_EQ(redraws, 1);
    check(t, {"A B"_ts, "c 3"_ts});
}

TEST(wrapped_text, empty_paragraphs_and_separators_each_take_one_line)
{
    munin::wrapped_text text;
    text.set_size({2, 5});
    text.set_content({"ab", "", "cd"});
    check(text, {"ab"_ts, "  "_ts, "  "_ts, "  "_ts, "cd"_ts});
    EXPECT_FALSE(text.scrollable());
    text.set_size({2, 4});
    EXPECT_TRUE(text.scrollable());
    text.set_content({});
    EXPECT_FALSE(text.scrollable());
    check(text, {"  "_ts, "  "_ts, "  "_ts, "  "_ts});
}

TEST(table, partial_draw_only_changes_the_requested_cells)
{
    munin::table t{"A", "B"};
    t.set_size({3, 2});
    t.set_rows({
        {"a", "1"}
    });
    terminalpp::canvas canvas(t.get_size());
    munin::render_surface surface{canvas};
    t.draw(
        surface,
        {
            {0, 0},
            {0, 2}
    });
    t.draw(
        surface,
        {
            {0, 0},
            {3, 0}
    });
    assert_similar_canvas_block({"   "_ts, "   "_ts}, canvas);
    t.draw(
        surface,
        {
            {2, 1},
            {1, 1}
    });
    assert_similar_canvas_block({"   "_ts, "  1"_ts}, canvas);
}

TEST(table, resizing_keeps_the_middle_record_when_earlier_rows_change_height)
{
    munin::table t{"A", "B"};
    t.set_size({6, 2});
    t.set_rows({
        {"abcd", "1"},
        {"xy",   "2"},
        {"z",    "3"}
    });
    t.set_focus();
    munin::event_context context;
    t.event(terminalpp::virtual_key{terminalpp::vk::cursor_down}, context);
    check(t, {"A    B"_ts, "xy   2"_ts});
    t.set_size({4, 2});
    check(t, {"A  B"_ts, "xy 2"_ts});
    t.set_size({6, 2});
    check(t, {"A    B"_ts, "xy   2"_ts});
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
