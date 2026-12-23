#include <gtest/gtest.h>
#include <munin/edit.hpp>
#include <munin/event_context.hpp>
#include <terminalpp/virtual_key.hpp>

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
