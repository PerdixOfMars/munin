#include "munin/wrapped_text.hpp"

#include "munin/render_surface.hpp"

#include <terminalpp/virtual_key.hpp>

#include <algorithm>
namespace munin {
void wrapped_text::set_content(std::vector<std::string> paragraphs)
{
    if (paragraphs == paragraphs_) return;
    auto const was = scrollable();
    paragraphs_ = std::move(paragraphs);
    reflow(0);
    if (was != scrollable()) on_scrollable_changed(scrollable());
}

void wrapped_text::do_set_size(terminalpp::extent const &size)
{
    if (size == get_size()) return;
    auto const was = scrollable();
    auto const anchor = lines_.empty() ? 0 : lines_[top_].offset;
    basic_component::do_set_size(size);
    reflow(anchor);
    if (was != scrollable()) on_scrollable_changed(scrollable());
}

void wrapped_text::reflow(std::size_t anchor)
{
    lines_.clear();
    top_ = 0;
    if (get_size().width_ <= 0 || get_size().height_ <= 0) return;
    auto const width = static_cast<std::size_t>(get_size().width_);
    std::size_t base = 0;
    for (auto const &text : paragraphs_)
    {
        if (base) lines_.push_back({base - 1, {}});
        std::size_t start = 0;
        do
        {
            auto end = std::min(start + width, text.size());
            if (end < text.size())
            {
                auto const space = text.rfind(' ', end);
                if (space != std::string::npos && space > start) end = space;
            }
            lines_.push_back(
                {base + start,
                 terminalpp::string{text.substr(start, end - start)}});
            start = text.find_first_not_of(' ', end);
        } while (start != std::string::npos);
        base += text.size() + 2;
    }
    while (top_ < last_top() && lines_[top_ + 1].offset <= anchor) ++top_;
    on_redraw({
        {{}, get_size()}
    });
}

std::size_t wrapped_text::last_top() const
{
    auto height = static_cast<std::size_t>(get_size().height_);
    return lines_.size() > height ? lines_.size() - height : 0;
}
bool wrapped_text::scrollable() const
{
    return last_top() != 0;
}
bool wrapped_text::do_can_receive_focus() const
{
    // Traversal also checks eligibility before releasing existing focus.
    return has_focus() || scrollable();
}
terminalpp::extent wrapped_text::do_get_preferred_size() const
{
    return {1, 1};
}

void wrapped_text::do_event(std::any const &event, event_context &context)
{
    auto key = std::any_cast<terminalpp::virtual_key>(&event);
    if (!key || !has_focus()) return basic_component::do_event(event, context);
    auto previous = top_;
    auto page = static_cast<std::size_t>(get_size().height_);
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
    if (previous != top_)
        on_redraw({
            {{}, get_size()}
        });
}

void wrapped_text::do_draw(
    render_surface &surface, terminalpp::rectangle const &region) const
{
    for (auto y = region.origin_.y_;
         y < region.origin_.y_ + region.size_.height_;
         ++y)
    {
        auto row = top_ + y;
        for (auto x = region.origin_.x_;
             x < region.origin_.x_ + region.size_.width_;
             ++x)
        {
            surface[x][y] = row < lines_.size()
                                 && static_cast<std::size_t>(x)
                                        < lines_[row].cells.size()
                              ? lines_[row].cells[x]
                              : terminalpp::element{' '};
        }
    }
}
}  // namespace munin
