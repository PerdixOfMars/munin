#include "munin/wrapped_text.hpp"

#include "munin/render_surface.hpp"
#include "munin/table.hpp"

#include <terminalpp/virtual_key.hpp>

#include <algorithm>
namespace munin {
namespace {
template <class Emit>
void wrap(std::string const &text, std::size_t width, Emit emit)
{
    std::size_t start = 0;
    do
    {
        auto end = std::min(start + width, text.size());
        if (end < text.size())
        {
            auto const space = text.rfind(' ', end);
            if (space != std::string::npos && space > start) end = space;
        }
        emit(start, text.substr(start, end - start));
        start = text.find_first_not_of(' ', end);
    } while (start != std::string::npos);
}
}  // namespace
void wrapped_text::set_content(std::vector<std::string> paragraphs)
{
    set_model(make_constant_model(std::move(paragraphs)));
}
void wrapped_text::do_set_model(std::shared_ptr<model_base const> source)
{
    paragraphs_.bind(std::move(source));
}
std::shared_ptr<wrapped_text> make_wrapped_text_from_model(
    std::shared_ptr<model<std::vector<std::string>> const> source)
{
    return std::make_shared<wrapped_text>() | with_model(std::move(source));
}
void wrapped_text::layout_lines(std::size_t width)
{
    for (std::size_t i = 0; i < paragraphs_.get().size(); ++i)
    {
        if (i)
            lines_.push_back({
                {i, 0},
                {}
            });
        wrap(paragraphs_.get()[i], width, [&](auto offset, auto text) {
            lines_.push_back({
                {i, offset + 1},
                terminalpp::string{text}
            });
        });
    }
}
table::table(std::string first, std::string second)
  : headings_{std::move(first), std::move(second)}
{
}
void table::set_rows(std::vector<row> rows)
{
    set_model(make_constant_model(std::move(rows)));
}
void table::do_set_model(std::shared_ptr<model_base const> source)
{
    rows_.bind(std::move(source));
}
std::shared_ptr<table> make_table_from_model(
    std::string first,
    std::string second,
    std::shared_ptr<model<std::vector<table::row>> const> source)
{
    return std::make_shared<table>(std::move(first), std::move(second))
         | with_model(std::move(source));
}
void table::layout_lines(std::size_t width)
{
    auto preferred = headings_.second.size();
    for (auto const &r : rows_.get())
        preferred = std::max(preferred, r.second.size());
    auto right = std::max(std::size_t{1}, std::min(preferred, width / 2));
    auto left = width > 2 ? width - 1 - right : 1;
    auto combine = [&](std::string a, std::string const &b) {
        a.resize(left, ' ');
        return terminalpp::string{a + " " + b};
    };
    header_ = combine(headings_.first, headings_.second);
    for (std::size_t i = 0; i < rows_.get().size(); ++i)
    {
        auto cells = [](auto const &text, auto size) {
            struct fragment
            {
                std::size_t offset = std::string::npos;
                std::string text;
            };
            std::vector<fragment> result;
            wrap(text, size, [&](auto offset, auto part) {
                result.push_back({offset, std::move(part)});
            });
            return result;
        };
        auto a = cells(rows_.get()[i].first, left);
        auto b = cells(rows_.get()[i].second, right);
        auto height = std::max(a.size(), b.size());
        a.resize(height);
        b.resize(height);
        for (std::size_t y = 0; y < height; ++y)
            lines_.push_back({
                {i, a[y].offset, b[y].offset},
                combine(a[y].text, b[y].text)
            });
    }
}
void scrolling_lines::reset_content()
{
    refresh_content(false);
}
void scrolling_lines::refresh_content(bool appended)
{
    auto was = scrollable();
    if (!appended) anchor_ = {};
    reflow();
    if (was != scrollable()) on_scrollable_changed(scrollable());
}
void scrolling_lines::do_set_size(terminalpp::extent const &size)
{
    if (size == get_size()) return;
    auto const was = scrollable();
    basic_component::do_set_size(size);
    reflow();
    if (was != scrollable()) on_scrollable_changed(scrollable());
}

void scrolling_lines::reflow()
{
    lines_.clear();
    top_ = 0;
    if (get_size().width_ <= 0 || get_size().height_ <= 0) return;
    auto const width = static_cast<std::size_t>(get_size().width_);
    layout_lines(width);
    while (top_ < last_top() && lines_[top_ + 1].offset.at_or_before(anchor_))
        ++top_;
    on_redraw({
        {{}, get_size()}
    });
}

std::size_t scrolling_lines::body_height() const
{
    return static_cast<std::size_t>(
        std::max(0, get_size().height_ - (header_.empty() ? 0 : 1)));
}
std::size_t scrolling_lines::last_top() const
{
    auto height = body_height();
    if (!height) return 0;
    return lines_.size() > height ? lines_.size() - height : 0;
}
bool scrolling_lines::scrollable() const
{
    return last_top() != 0;
}
bool scrolling_lines::do_can_receive_focus() const
{
    // Traversal also checks eligibility before releasing existing focus.
    return has_focus() || scrollable() || focus_when_fitting();
}
terminalpp::extent scrolling_lines::do_get_preferred_size() const
{
    return {1, 1};
}

void scrolling_lines::do_event(std::any const &event, event_context &context)
{
    auto key = std::any_cast<terminalpp::virtual_key>(&event);
    if (!key || !has_focus()) return basic_component::do_event(event, context);
    auto previous = top_;
    auto page = body_height();
    using terminalpp::vk;
    switch (key->key)
    {
        case vk::home:
            top_ = 0;
            break;
        case vk::end:
            top_ = last_top();
            break;
        case vk::cursor_up:
            if (top_) --top_;
            break;
        case vk::cursor_down:
            top_ = std::min(last_top(), top_ + 1);
            break;
        case vk::pgup:
            top_ -= std::min(page, top_);
            break;
        case vk::pgdn:
            top_ = std::min(last_top(), top_ + page);
            break;
        default:
            return basic_component::do_event(event, context);
    }
    if (!lines_.empty() && (previous != top_ || key->key == vk::home))
        anchor_ = lines_[top_].offset;
    if (previous != top_)
        on_redraw({
            {{}, get_size()}
        });
}

void scrolling_lines::do_draw(
    render_surface &surface, terminalpp::rectangle const &region) const
{
    for (auto y = region.origin_.y_;
         y < region.origin_.y_ + region.size_.height_;
         ++y)
    {
        bool heading = !header_.empty() && y == 0;
        auto row = top_ + y - (!header_.empty() && !heading ? 1 : 0);
        auto cells = heading             ? &header_
                   : row < lines_.size() ? &lines_[row].cells
                                         : nullptr;
        for (auto x = region.origin_.x_;
             x < region.origin_.x_ + region.size_.width_;
             ++x)
        {
            surface[x][y] = cells && static_cast<std::size_t>(x) < cells->size()
                              ? (*cells)[x]
                              : terminalpp::element{' '};
        }
    }
}
}  // namespace munin
