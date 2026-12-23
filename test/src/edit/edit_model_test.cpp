#include "assert_similar.hpp"

#include <gtest/gtest.h>
#include <munin/container.hpp>
#include <munin/edit.hpp>
#include <munin/event_context.hpp>
#include <munin/render_surface.hpp>
#include <munin/text_document.hpp>
#include <terminalpp/canvas.hpp>
#include <terminalpp/virtual_key.hpp>

using namespace terminalpp::literals;
namespace {
class custom_field : public munin::line_edit
{
public:
    custom_field() : line_edit(3, false)
    {
    }
    using line_edit::replace_text;
    using line_edit::value;
};
}  // namespace

TEST(a_custom_line_editor, retains_repeated_replacement_and_overflow_signals)
{
    custom_field field;
    std::string calls;
    field.on_cursor_position_changed.connect([&] { calls += 'c'; });
    field.on_preferred_size_changed.connect([&] { calls += 'p'; });
    field.on_text_changed.connect([&] { calls += 't'; });
    field.replace_text("abcd");
    field.replace_text("abcd");
    EXPECT_EQ("cptcpt", calls);
    EXPECT_TRUE(field.overflowed());
    EXPECT_EQ("abc", terminalpp::to_string(field.value()));
    field.clear();
    EXPECT_FALSE(field.overflowed());
}

TEST(a_legacy_edit, preserves_factory_and_setter_signatures)
{
    std::shared_ptr<munin::edit> (*factory)(std::size_t) = &munin::make_edit;
    auto setter = &munin::edit::set_text;
    auto field = factory({});
    (field.get()->*setter)("hello");
    EXPECT_EQ(5, field->get_length());
    EXPECT_EQ(0, munin::make_edit({})->get_length());
}

TEST(shared_edits, route_input_only_to_focus_but_refresh_both_views)
{
    auto doc = munin::make_text_document("ab", 3);
    auto a = munin::make_edit_from_document(doc);
    auto b = munin::make_edit();
    EXPECT_EQ(b, b | munin::with_text_document(doc));
    auto root = munin::make_container();
    root->add_component(a);
    root->add_component(b);
    root->set_focus();
    a->set_focus();
    a->set_caret_position(1);
    b->set_caret_position(2);
    int ac = 0, bc = 0, aa = 0, ba = 0;
    a->on_text_changed.connect([&] { ++ac; });
    b->on_text_changed.connect([&] { ++bc; });
    a->on_accept.connect([&] { ++aa; });
    b->on_accept.connect([&] { ++ba; });
    munin::event_context context;
    auto key = [&](auto k) {
        root->event(terminalpp::virtual_key{k}, context);
    };
    key(terminalpp::vk::lowercase_t);
    EXPECT_EQ("atb", terminalpp::to_string(b->get_text()));
    EXPECT_EQ(2, a->get_caret_position());
    EXPECT_EQ(2, b->get_caret_position());
    b->insert_text("XY");
    EXPECT_TRUE(a->overflowed());
    key(terminalpp::vk::bs);
    EXPECT_TRUE(b->overflowed());
    key(terminalpp::vk::enter);
    key(terminalpp::vk::enter);
    key(terminalpp::vk::bs);
    key(terminalpp::vk::bs);
    EXPECT_EQ(1, a->get_caret_position());
    EXPECT_EQ(2, b->get_caret_position());
    doc->replace("x");
    EXPECT_EQ(1, b->get_caret_position());
    EXPECT_TRUE(a->has_focus());
    EXPECT_FALSE(b->has_focus());
    doc->clear();
    EXPECT_EQ(0, a->get_length());
    EXPECT_EQ(0, b->get_length());
    EXPECT_EQ(7, ac);
    EXPECT_EQ(7, bc);
    EXPECT_EQ(2, aa);
    EXPECT_EQ(0, ba);
}
TEST(shared_edits, detach_to_private_writable_text_even_on_equal_replacement)
{
    auto doc = munin::make_text_document("a", 2);
    auto other = munin::make_text_document("a", 2);
    auto field = munin::make_edit_from_document(doc);
    field->set_text_document(other);
    doc->replace("x");
    EXPECT_EQ("a", terminalpp::to_string(field->get_text()));
    EXPECT_THROW(field->set_text_document(nullptr), std::invalid_argument);
    other->replace("b");
    EXPECT_EQ("b", terminalpp::to_string(field->get_text()));
    field->set_text("b");
    field->insert_text("xx");
    EXPECT_TRUE(field->overflowed());
    EXPECT_EQ("b", terminalpp::to_string(other->snapshot()->content_));
    field->set_text_document(other);
    field->clear();
    other->replace("c");
    field->insert_text("z");
    EXPECT_EQ("z", terminalpp::to_string(field->get_text()));
    EXPECT_EQ("c", terminalpp::to_string(other->snapshot()->content_));
    field.reset();
    other->clear();
}
TEST(shared_edits, clear_from_a_change_handler_disconnects_safely)
{
    auto doc = munin::make_text_document();
    auto field = munin::make_edit_from_document(doc);
    int changes = 0;
    field->on_text_changed.connect([&] {
        if (++changes == 1) field->clear();
    });
    field->insert_text("a");
    doc->replace("z");
    EXPECT_EQ(2, changes);
    EXPECT_EQ(0, field->get_length());
}
TEST(shared_edits, erase_stale_columns_after_shrinking_a_scrolled_document)
{
    auto doc = munin::make_text_document("abcd", 4);
    auto field = munin::make_edit_from_document(doc);
    field->set_size({3, 1});
    field->set_caret_position(4);
    terminalpp::canvas canvas{
        {3, 1}
    };
    munin::render_surface surface{canvas};
    field->draw(surface);
    assert_similar_canvas_block({"cd "_ts}, canvas);
    doc->replace("x");
    field->draw(surface);
    assert_similar_canvas_block({"x  "_ts}, canvas);
}
template <typename T>
concept bindable = requires(T &field) {
    field.set_text_document(munin::make_text_document());
};
static_assert(!bindable<munin::password_edit>);
static_assert(!bindable<munin::line_edit>);
TEST(a_password_field, refuses_generic_binding_and_masks_nested_diagnostics)
{
    auto root = munin::make_container();
    auto field = munin::make_password_edit(8);
    root->add_component(field);
    field->insert_text("Sentinel");
    EXPECT_THROW(
        field->set_model(munin::make_text_document()), std::invalid_argument);
    EXPECT_EQ(std::string::npos, root->to_json().dump().find("Sentinel"));
    EXPECT_EQ("********", field->to_json().at("text"));
    EXPECT_EQ("Sentinel", terminalpp::to_string(field->take_secret()));
    EXPECT_EQ(0, field->get_length());
}
namespace {
class independent_document final : public munin::text_document
{
public:
    independent_document() : text_document(5)
    {
    }
    mutable boost::signals2::signal<void()> changed_;
    bool reject_ = false;

private:
    snapshot_type current_ = std::make_shared<munin::text_state>();
    snapshot_type do_snapshot() const override
    {
        return current_;
    }
    boost::signals2::connection do_observe(
        observer_type observer) const override
    {
        if (reject_) throw std::runtime_error("subscription failure");
        return changed_.connect(std::move(observer));
    }
    void do_publish(munin::text_state next) override
    {
        current_ = std::make_shared<munin::text_state>(std::move(next));
        changed_();
    }
};
}  // namespace
TEST(
    shared_edits,
    preserve_a_working_subscription_on_failure_and_disconnect_on_destruction)
{
    auto good = std::make_shared<independent_document>();
    auto bad = std::make_shared<independent_document>();
    bad->reject_ = true;
    auto field = munin::make_edit_from_document(good);
    EXPECT_THROW(field->set_text_document(bad), std::runtime_error);
    field->insert_text("abc");
    EXPECT_EQ("abc", terminalpp::to_string(good->snapshot()->content_));
    good->changed_();
    good->erase(1);
    EXPECT_EQ(2, field->get_caret_position());
    EXPECT_EQ(1U, good->changed_.num_slots());
    field.reset();
    EXPECT_EQ(0U, good->changed_.num_slots());
}
TEST(shared_edits, track_nested_edits_by_origin_before_signalling)
{
    auto doc = munin::make_text_document();
    auto a = munin::make_edit_from_document(doc);
    auto b = munin::make_edit_from_document(doc);
    int changes = 0;
    a->on_text_changed.connect([&] {
        EXPECT_EQ(1, a->get_caret_position());
        if (++changes == 1) b->insert_text("cd");
    });
    a->insert_text("a");
    EXPECT_EQ(2, changes);
    EXPECT_EQ(2, b->get_caret_position());
    EXPECT_EQ("cda", terminalpp::to_string(a->get_text()));
}
TEST(shared_edits, reconcile_equal_text_when_limit_changes)
{
    auto field =
        munin::make_edit_from_document(munin::make_text_document("abcd", 4));
    field->set_size({1, 1});
    field->set_caret_position(4);
    field->set_text_document(munin::make_text_document("abcd"));
    terminalpp::canvas canvas{
        {1, 1}
    };
    munin::render_surface surface{canvas};
    field->draw(surface);
    assert_similar_canvas_block({"a"_ts}, canvas);
    field->set_size({0, 1});
    field->set_text("x");
    EXPECT_EQ(0, field->get_cursor_position().x_);
}

TEST(a_legacy_edit, exposes_nested_insertions_before_returning_to_the_handler)
{
    auto field = munin::make_edit();
    int changes = 0;
    field->on_text_changed.connect([&] {
        if (++changes == 1)
        {
            field->insert_text("b");
            EXPECT_EQ("ab", terminalpp::to_string(field->get_text()));
            EXPECT_EQ(2, field->get_caret_position());
        }
    });
    field->insert_text("a");
    EXPECT_EQ(2, changes);
}
