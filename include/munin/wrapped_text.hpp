#pragma once
#include "munin/basic_component.hpp"

#include <terminalpp/string.hpp>

#include <vector>
namespace munin {
// A read-only, vertically scrolling document. Paragraphs are separated by a
// blank row.
class MUNIN_EXPORT wrapped_text final : public basic_component
{
public:
    void set_content(std::vector<std::string> paragraphs);
    [[nodiscard]] bool scrollable() const;
    boost::signals2::signal<void(bool)> on_scrollable_changed;

private:
    struct line
    {
        std::size_t offset;
        terminalpp::string cells;
    };
    void reflow(std::size_t anchor);
    std::size_t last_top() const;
    bool do_can_receive_focus() const override;
    terminalpp::extent do_get_preferred_size() const override;
    void do_set_size(terminalpp::extent const &size) override;
    void do_draw(render_surface &surface, terminalpp::rectangle const &region)
        const override;
    void do_event(std::any const &event, event_context &context) override;
    std::vector<std::string> paragraphs_;
    std::vector<line> lines_;
    std::size_t top_ = 0;
};
}  // namespace munin
