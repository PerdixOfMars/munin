#include "assert_similar.hpp"
#include "fill_canvas.hpp"

#include <gtest/gtest.h>
#include <munin/brush.hpp>
#include <munin/render_surface.hpp>
#include <munin/value_model.hpp>
#include <munin/with_model.hpp>
#include <terminalpp/canvas.hpp>

using namespace terminalpp::literals;
namespace {
using rows = std::vector<terminalpp::string>;

TEST(a_legacy_brush_subclass, retains_value_overloads_and_virtual_dispatch)
{
    struct derived : munin::brush
    {
        using brush::brush;
        bool do_can_receive_focus() const override
        {
            return true;
        }
    };
    derived brush{};
    brush.set_focus();
    EXPECT_TRUE(brush.has_focus());
    std::shared_ptr<munin::brush> (*factory)(terminalpp::string) =
        &munin::make_brush;
    void (munin::brush::*replace)(rows const &) = &munin::brush::set_pattern;
    auto other = factory("legacy");
    ((*other).*replace)({"one"_ts, "two"_ts});
    EXPECT_EQ(terminalpp::extent(3, 2), other->get_preferred_size());
    brush.set_pattern("plain");
    EXPECT_EQ(terminalpp::extent(5, 1), brush.get_preferred_size());
}

TEST(a_rebound_brush, ignores_the_superseded_redraw_during_layout)
{
    munin::brush brush;
    auto source = munin::make_model(rows{"first"_ts});
    int redraws = 0;
    bool replace = true;
    brush.on_preferred_size_changed.connect([&] {
        if (std::exchange(replace, false)) brush.set_pattern("next");
    });
    brush.on_redraw.connect([&](auto const &) { ++redraws; });
    brush.set_model(source);
    source->set({"obsolete"_ts});
    EXPECT_EQ(1, redraws);
    EXPECT_EQ("next", brush.to_json()["pattern"]["content"][0]);
}

class custom_source final : public munin::model<rows>
{
public:
    snapshot_type current = std::make_shared<rows>(rows{"AB"_ts});
    mutable boost::signals2::signal<void()> changed;

private:
    snapshot_type do_snapshot() const override
    {
        return current;
    }
    boost::signals2::connection do_observe(
        observer_type callback) const override
    {
        return changed.connect(std::move(callback));
    }
};

TEST(two_unfocused_brushes, follow_until_one_replaces_an_equal_pattern)
{
    auto source = munin::make_model(rows{"AB"_ts});
    auto first = munin::make_brush_from_model(source);
    auto second = munin::make_brush() | munin::with_model(source)
                | munin::with_id("second");
    EXPECT_EQ(terminalpp::extent(2, 1), first->get_preferred_size());
    source->set({"X"_ts});
    EXPECT_EQ("X", first->to_json()["pattern"]["content"][0]);
    EXPECT_EQ("X", second->to_json()["pattern"]["content"][0]);
    std::string signals;
    first->on_preferred_size_changed.connect([&] { signals += 's'; });
    first->on_redraw.connect([&](auto const &) { signals += 'r'; });
    first->set_pattern("X"_ts);
    source->set({"Y"_ts, "YZ"_ts});
    EXPECT_EQ("sr", signals);
    EXPECT_EQ("X", first->to_json()["pattern"]["content"][0]);
    EXPECT_EQ(terminalpp::extent(2, 2), second->get_preferred_size());
    second->set_pattern();
    source->set({"Z"_ts});
    EXPECT_EQ(" ", second->to_json()["pattern"]["content"][0]);
}

TEST(a_stack_brush, owns_exactly_one_subscription_until_replaced_or_destroyed)
{
    auto source = std::make_shared<custom_source>();
    std::weak_ptr<custom_source> weak = source;
    {
        munin::brush brush;
        brush.set_model(source);
        brush.set_model(source);
        EXPECT_EQ(1U, source->changed.num_slots());
        EXPECT_THROW(brush.set_model(nullptr), std::invalid_argument);
        auto invalid = std::make_shared<custom_source>();
        invalid->current.reset();
        EXPECT_THROW(brush.set_model(invalid), std::logic_error);
        int calls = 0;
        brush.on_redraw.connect([&](auto const &) { ++calls; });
        source->current = std::make_shared<rows>(rows{"XYZ"_ts});
        source->changed();
        EXPECT_EQ(1, calls);
        source.reset();
        EXPECT_FALSE(weak.expired());
        EXPECT_EQ(terminalpp::extent(3, 1), brush.get_preferred_size());
        source = weak.lock();
    }
    ASSERT_TRUE(source);
    EXPECT_EQ(0U, source->changed.num_slots());
    source->changed();
}

TEST(a_live_brush, tiles_styled_and_empty_rows_inside_the_requested_region)
{
    auto source = munin::make_model(rows{" "_ts});
    auto brush = munin::make_brush_from_model(source);
    brush->set_size({5, 4});
    terminalpp::canvas canvas({5, 4});
    fill_canvas(canvas, '-');
    munin::render_surface surface{canvas};
    source->set({R"(\[1X\[2Y)"_ets, ""_ts});
    brush->draw(
        surface,
        {
            {1, 1},
            {3, 3}
    });
    assert_similar_canvas_block(
        {"-----"_ts,
         "-   -"_ts,
         "-"_ts + R"(\[2Y\[1X\[2Y)"_ets + "-"_ts,
         "-   -"_ts},
        canvas);
    source->set({});
    brush->draw(surface, {{}, brush->get_size()});
    EXPECT_EQ(terminalpp::extent(1, 1), brush->get_preferred_size());
    assert_similar_canvas_block(rows(4, "     "_ts), canvas);
}
}  // namespace
