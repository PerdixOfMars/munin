#include "munin/text_area.hpp"

#include "document_view.hpp"
#include "text_change.hpp"

#include <boost/signals2/connection.hpp>
#include <terminalpp/mouse.hpp>
#include <terminalpp/virtual_key.hpp>

#include <algorithm>
#include <memory>
#include <utility>

using namespace terminalpp::literals;  // NOLINT

namespace munin {

// ==========================================================================
// TEXT_AREA::IMPLEMENTATION STRUCTURE
// ==========================================================================
struct text_area::impl : detail::document_cursor
{
    impl(text_area &self, std::shared_ptr<text_document> document)
      : self_(self), document_(std::move(document))
    {
        if (!document_ || !document_->multiline())
            throw std::invalid_argument(
                "A text area requires a multiline document");
        connection_ = document_->observe([this] { refresh(); });
        layout_text();
    }
    auto get_preferred_size() const
    {
        return terminalpp::extent{width_, layout_.height()};
    }
    auto get_length() const
    {
        return static_cast<text_index>(document_->snapshot()->content_.size());
    }
    auto get_caret_position() const
    {
        return caret_position_;
    }
    auto get_cursor_position() const
    {
        return cursor_position_;
    }
    void set_caret_position(text_index index)
    {
        seek(index, get_length());
        update_cursor_position();
    }
    void set_cursor_position(terminalpp::point position)
    {
        set_caret_position(layout_.position_at(position, width_));
    }
    void insert_text(terminalpp::string const &text)
    {
        insert_at(text, caret_position_);
    }
    void insert_text(terminalpp::string const &text, text_index position)
    {
        document_->insert(position, text);
    }
    auto get_text() const
    {
        return document_->snapshot()->content_;
    }
    void draw(render_surface &surface, terminalpp::rectangle const &region)
    {
        detail::draw_document(surface, region, [this](auto x, auto y) {
            return layout_.cell(x, y);
        });
    }
    void event(std::any const &ev, event_context & /*context*/)
    {
        if (auto const *mouse_event =
                std::any_cast<terminalpp::mouse::event>(&ev);
            mouse_event != nullptr)
        {
            handle_mouse_event(*mouse_event);
            return;
        }

        if (auto const *keypress_event =
                std::any_cast<terminalpp::virtual_key>(&ev);
            keypress_event != nullptr)
        {
            handle_keypress_event(*keypress_event);
            return;
        }
    }

    // ======================================================================
    // RESIZE
    // ======================================================================
    void resize(terminalpp::extent size)
    {
        width_ = size.width_;
        layout_text();
        update_cursor_position();
    }

private:
    // ======================================================================
    // LAYOUT_TEXT
    // ======================================================================
    void layout_text()
    {
        layout_.reflow(document_->snapshot()->content_, width_);
    }
    void update_cursor_position()
    {
        cursor_position_ = layout_.location_of(caret_position_, width_);
        self_.on_cursor_position_changed();
    }
    void refresh()
    {
        layout_text();
        auto change = document_->current_change();
        auto position = change && change->origin_ == origin_ ? change->position_
                                                             : caret_position_;
        seek(position, get_length());
        auto next = layout_.location_of(caret_position_, width_);
        if (std::exchange(cursor_position_, next) != next)
            self_.on_cursor_position_changed();
        self_.on_preferred_size_changed();
        self_.on_redraw({
            {{}, self_.get_size()}
        });
    }
    void insert_at(terminalpp::string const &text, text_index position)
    {
        document_->apply(
            {detail::text_change::insert, position, text, origin_});
    }
    void handle_mouse_event(terminalpp::mouse::event const &ev)
    {
        self_.set_focus();
        self_.set_cursor_position(ev.position_);
    }

    // ======================================================================
    // HANDLE_CURSOR_LEFT
    // ======================================================================
    void handle_cursor_left(int repeat_count)
    {
        set_caret_position(caret_position_ - repeat_count);
    }

    // ======================================================================
    // HANDLE_CURSOR_RIGHT
    // ======================================================================
    void handle_cursor_right(int repeat_count)
    {
        set_caret_position(caret_position_ + repeat_count);
    }

    // ======================================================================
    // HANDLE_CURSOR_UP
    // ======================================================================
    void handle_cursor_up(int repeat_count)
    {
        set_cursor_position(
            {cursor_position_.x_,
             std::max(cursor_position_.y_ - repeat_count, 0)});
    }

    // ======================================================================
    // HANDLE_CURSOR_DOWN
    // ======================================================================
    void handle_cursor_down(int repeat_count)
    {
        set_cursor_position(
            {cursor_position_.x_,
             std::max(cursor_position_.y_ + repeat_count, 0)});
    }

    // ======================================================================
    // HANDLE_HOME
    // ======================================================================
    void handle_home(terminalpp::vk_modifier modifiers)
    {
        set_cursor_position(
            {0,
             modifiers == terminalpp::vk_modifier::ctrl ? 0
                                                        : cursor_position_.y_});
    }

    // ======================================================================
    // HANDLE_END
    // ======================================================================
    void handle_end(terminalpp::vk_modifier modifiers)
    {
        set_cursor_position(
            {width_,
             modifiers == terminalpp::vk_modifier::ctrl ? layout_.height() - 1
                                                        : cursor_position_.y_});
    }

    // ======================================================================
    // HANDLE_BACKSPACE
    // ======================================================================
    void handle_backspace()
    {
        document_->apply(
            {detail::text_change::backspace, caret_position_, {}, origin_});
    }
    void handle_enter()
    {
        insert_text("\n"_ts);
    }
    void handle_control_key(terminalpp::virtual_key const &ev)
    {
        switch (ev.key)
        {
            case terminalpp::vk::cursor_left:
                handle_cursor_left(ev.repeat_count);
                break;

            case terminalpp::vk::cursor_right:
                handle_cursor_right(ev.repeat_count);
                break;

            case terminalpp::vk::cursor_up:
                handle_cursor_up(ev.repeat_count);
                break;

            case terminalpp::vk::cursor_down:
                handle_cursor_down(ev.repeat_count);
                break;

            case terminalpp::vk::home:
                handle_home(ev.modifiers);
                break;

            case terminalpp::vk::end:
                handle_end(ev.modifiers);
                break;

            case terminalpp::vk::del:
                // Fall-through
            case terminalpp::vk::bs:
                handle_backspace();
                break;

            case terminalpp::vk::enter:
                handle_enter();
                break;

            default:
                break;
        }
    }

    // ======================================================================
    // HANDLE_TEXT
    // ======================================================================
    void handle_text(terminalpp::byte by)
    {
        terminalpp::string text;
        text += by;
        insert_text(text);
    }
    void handle_keypress_event(terminalpp::virtual_key const &ev)
    {
        if (terminalpp::is_control_key(ev.key))
        {
            handle_control_key(ev);
        }
        else
        {
            handle_text(static_cast<terminalpp::byte>(ev.key));
        }
    }

    text_area &self_;
    std::shared_ptr<text_document> document_;
    std::shared_ptr<detail::edit_origin const> origin_ =
        std::make_shared<detail::edit_origin>();
    boost::signals2::scoped_connection connection_;
    terminalpp::coordinate_type width_ = 0;
    detail::text_layout layout_;
};

// ==========================================================================
// CONSTRUCTOR
// ==========================================================================
text_area::text_area() : text_area(make_multiline_text_document())
{
}
text_area::text_area(std::shared_ptr<text_document> document)
  : pimpl_(std::make_unique<impl>(*this, std::move(document)))
{
}

// ==========================================================================
// DESTRUCTOR
// ==========================================================================
text_area::~text_area() = default;

// ==========================================================================
// GET_CARET_POSITION
// ==========================================================================
text_area::text_index text_area::get_caret_position() const
{
    return pimpl_->get_caret_position();
}

// ==========================================================================
// SET_CARET_POSITION
// ==========================================================================
void text_area::set_caret_position(text_index position)
{
    pimpl_->set_caret_position(position);
}

// ==========================================================================
// GET_LENGTH
// ==========================================================================
text_area::text_index text_area::get_length() const
{
    return pimpl_->get_length();
}

// ==========================================================================
// INSERT_TEXT
// ==========================================================================
void text_area::insert_text(terminalpp::string const &text)
{
    pimpl_->insert_text(text);
}

// ==========================================================================
// INSERT_TEXT
// ==========================================================================
void text_area::insert_text(
    terminalpp::string const &text, text_area::text_index position)
{
    pimpl_->insert_text(text, position);
}

// ==========================================================================
// GET_TEXT
// ==========================================================================
terminalpp::string text_area::get_text() const
{
    return pimpl_->get_text();
}

// ==========================================================================
// DO_SET_SIZE
// ==========================================================================
void text_area::do_set_size(terminalpp::extent const &size)
{
    auto const old_preferred_size = get_preferred_size();

    basic_component::do_set_size(size);
    pimpl_->resize(size);

    if (get_preferred_size() != old_preferred_size)
    {
        on_preferred_size_changed();
    }
}

// ==========================================================================
// DO_GET_PREFERRED_SIZE
// ==========================================================================
terminalpp::extent text_area::do_get_preferred_size() const
{
    return pimpl_->get_preferred_size();
}

// ==========================================================================
// DO_GET_CURSOR_POSITION
// ==========================================================================
terminalpp::point text_area::do_get_cursor_position() const
{
    return pimpl_->get_cursor_position();
}

// ==========================================================================
// DO_GET_CURSOR_POSITION
// ==========================================================================
void text_area::do_set_cursor_position(terminalpp::point const &position)
{
    pimpl_->set_cursor_position(position);
}

// ==========================================================================
// DO_GET_CURSOR_STATE
// ==========================================================================
bool text_area::do_get_cursor_state() const
{
    return true;
}

// ==========================================================================
// DO_DRAW
// ==========================================================================
void text_area::do_draw(
    render_surface &surface, terminalpp::rectangle const &region) const
{
    pimpl_->draw(surface, region);
}

// ==========================================================================
// DO_EVENT
// ==========================================================================
void text_area::do_event(std::any const &ev, event_context &context)
{
    pimpl_->event(ev, context);
}

// ==========================================================================
// DO_TO_JSON
// ==========================================================================
nlohmann::json text_area::do_to_json() const
{
    auto json = basic_component::do_to_json();
    json["type"] = "text_area";
    json["text"] = terminalpp::to_string(get_text());
    json["caret_position"] = get_caret_position();
    return json;
}

// ==========================================================================
// MAKE_TEXT_AREA
// ==========================================================================
std::shared_ptr<text_area> make_text_area()
{
    return std::make_shared<text_area>();
}

}  // namespace munin
