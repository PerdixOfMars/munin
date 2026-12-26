#include "assert_similar.hpp"

#include <gtest/gtest.h>
#include <munin/edit.hpp>
#include <munin/event_context.hpp>
#include <munin/render_surface.hpp>
#include <munin/table.hpp>
#include <munin/value_model.hpp>
#include <munin/view.hpp>
#include <munin/wrapped_text.hpp>
#include <terminalpp/virtual_key.hpp>
using namespace terminalpp::literals;
namespace {
using paragraphs = std::vector<std::string>;
using records = std::vector<munin::table::row>;
void check(
    munin::component &view, std::vector<terminalpp::string> const &expected)
{
    ASSERT_EQ(view.get_size().height_, expected.size());
    terminalpp::canvas canvas(view.get_size());
    munin::render_surface surface(canvas);
    view.draw(surface, {{}, view.get_size()});
    assert_similar_canvas_block(expected, canvas);
}
void press(munin::component &view, terminalpp::vk key)
{
    munin::event_context context;
    view.event(terminalpp::virtual_key{key}, context);
}
TEST(live_readers, keep_independent_passages_while_typing)
{
    auto source = munin::make_model(paragraphs{"abcdefgh"});
    auto a = std::make_shared<munin::wrapped_text>();
    auto b = std::make_shared<munin::wrapped_text>();
    auto edit = munin::make_edit();
    edit->insert_text("draft"_ts);
    auto group = munin::columns(a, b, edit);
    a->set_size({2, 1});
    b->set_size({4, 2});
    a->set_model(source);
    b->set_model(source);
    a->set_focus();
    press(*a, terminalpp::vk::cursor_down);
    edit->set_focus();
    ASSERT_TRUE(a->scrollable());
    ASSERT_FALSE(b->scrollable());
    ASSERT_FALSE(a->has_focus());
    ASSERT_EQ(b->get_size(), (terminalpp::extent{4, 2}));
    auto caret = edit->get_caret_position();
    std::vector<bool> narrow, wide;
    a->on_scrollable_changed.connect([&](bool v) { narrow.push_back(v); });
    b->on_scrollable_changed.connect([&](bool v) { wide.push_back(v); });
    source->set({"abcdefgh", "ijkl"});
    check(*a, {"cd"_ts});
    check(*b, {"abcd"_ts, "efgh"_ts});
    source->set({"x"});
    check(*a, {"x "_ts});
    check(*b, {"x   "_ts, "    "_ts});
    EXPECT_EQ(narrow, std::vector<bool>{false});
    EXPECT_EQ(wide, (std::vector<bool>{true, false}));
    EXPECT_TRUE(edit->has_focus());
    EXPECT_EQ(edit->get_caret_position(), caret);
    EXPECT_EQ(edit->get_length(), 5);
}
TEST(live_paragraphs, synchronise_immediately)
{
    munin::wrapped_text reader;
    reader.set_size({2, 1});
    reader.set_model(munin::make_model(paragraphs{"ab"}));
    check(reader, {"ab"_ts});
}
}  // namespace
namespace {
TEST(live_paragraphs, distinguish_append_from_replacement_and_equal_detachment)
{
    auto source = munin::make_model(paragraphs{"abcdef"});
    auto reader = munin::make_wrapped_text_from_model(source);
    reader->set_size({2, 1});
    reader->set_focus();
    press(*reader, terminalpp::vk::cursor_down);
    source->set({"abcdef", "g"});
    check(*reader, {"cd"_ts});
    source->set({"uvwxyz", "g", "h"});
    check(*reader, {"uv"_ts});
    press(*reader, terminalpp::vk::cursor_down);
    auto other = munin::make_model(paragraphs{"uvwxyz", "g", "h"});
    int redraws = 0;
    reader->on_redraw.connect([&](auto const &) { ++redraws; });
    reader->set_model(other);
    source->set({});
    EXPECT_THROW(
        reader->set_model(munin::make_model(1)), std::invalid_argument);
    EXPECT_THROW(reader->set_model(nullptr), std::invalid_argument);
    EXPECT_EQ(redraws, 0);
    check(*reader, {"wx"_ts});
    other->set({"1234"});
    check(*reader, {"12"_ts});
    press(*reader, terminalpp::vk::cursor_down);
    reader->set_content({"1234"});
    other->set({});
    check(*reader, {"34"_ts});
    reader->set_content({"1234", "5"});
    check(*reader, {"12"_ts});
}
TEST(live_rows, preserve_the_record_when_an_append_changes_column_widths)
{
    auto source = munin::make_model(
        records{
            {"abcd", "1"},
            {"xy",   "2"}
    });
    auto t = munin::make_table_from_model("A", "B", source);
    t->set_size({6, 2});
    t->set_focus();
    press(*t, terminalpp::vk::end);
    t->lose_focus();
    source->set({
        {"abcd", "1"  },
        {"xy",   "2"  },
        {"z",    "123"}
    });
    check(*t, {"A  B  "_ts, "xy 2  "_ts});
    source->set({
        {"abcd", "1"},
        {"xy",   "2"}
    });
    check(*t, {"A    B"_ts, "abcd 1"_ts});
    t->set_rows({
        {"abcd", "1"},
        {"xy",   "2"}
    });
    source->set({});
    EXPECT_TRUE(t->scrollable());
}
}  // namespace
