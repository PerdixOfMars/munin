#pragma once
#include "munin/basic_component.hpp"

#include <terminalpp/string.hpp>

#include <utility>
#include <vector>
namespace munin {
class MUNIN_EXPORT scrolling_lines : public basic_component
{
public:
    [[nodiscard]] bool scrollable() const;
    boost::signals2::signal<void(bool)> on_scrollable_changed;

protected:
    // Reflow anchors are ordered by item and then position within that item.
    struct line
    {
        std::pair<std::size_t, std::size_t> offset;
        terminalpp::string cells;
    };
    virtual void layout_lines(std::size_t width) = 0;
    virtual bool focus_when_fitting() const
    {
        return false;
    }
    std::vector<line> lines_;
    terminalpp::string header_;
    void reset_content();

private:
    void reflow(std::pair<std::size_t, std::size_t> anchor);
    std::size_t body_height() const;
    std::size_t last_top() const;
    bool do_can_receive_focus() const override;
    terminalpp::extent do_get_preferred_size() const override;
    void do_set_size(terminalpp::extent const &size) override;
    void do_draw(render_surface &surface, terminalpp::rectangle const &region)
        const override;
    void do_event(std::any const &event, event_context &context) override;
    std::size_t top_ = 0;
};
}  // namespace munin
