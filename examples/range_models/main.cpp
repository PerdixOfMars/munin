#include <boost/asio/io_context.hpp>
#include <munin/button.hpp>
#include <munin/compass_layout.hpp>
#include <munin/console_application.hpp>
#include <munin/grid_layout.hpp>
#include <munin/image.hpp>
#include <munin/vertical_scrollbar.hpp>
#include <munin/view.hpp>
#include <munin/viewport.hpp>
#include <terminalpp/terminal.hpp>

#include <string>
#include <vector>

int main()
{
    boost::asio::io_context io_context;
    auto work_guard = boost::asio::make_work_guard(io_context);
    terminalpp::behaviour behaviour;
    behaviour.supports_basic_mouse_tracking = true;
    behaviour.supports_window_title_bel = true;

    std::vector<terminalpp::string> lines;
    for (int line = 1; line <= 200; ++line)
        lines.emplace_back("Line " + std::to_string(line));
    auto viewport = munin::make_viewport(munin::make_image(std::move(lines)));
    auto range = viewport->get_vertical_range();
    auto bar = munin::make_vertical_scrollbar_with_range(range);
    // The application chooses how far each directional click moves.
    bar->on_scroll_up.connect(
        [range] { range->set_offset(range->snapshot()->offset - 1); });
    bar->on_scroll_down.connect(
        [range] { range->set_offset(range->snapshot()->offset + 1); });
    auto quit = munin::make_button("Quit") | munin::on_click([&] {
                    io_context.stop();
                    work_guard.reset();
                });
    using heading = munin::compass_layout::heading;
    auto controls = munin::view(
        munin::make_grid_layout({1, 3}),
        munin::make_button("Top")
            | munin::on_click([range] { range->set_offset(0); }),
        munin::make_button("Bottom") | munin::on_click([range] {
            range->set_offset(range->snapshot()->maximum_offset());
        }),
        quit);
    auto content = munin::view(
        munin::make_compass_layout(),
        controls,
        heading::south,
        bar,
        heading::east,
        viewport,
        heading::centre);
    munin::console_application app{behaviour, io_context, content};

    app.terminal() << terminalpp::enable_mouse() << terminalpp::hide_cursor()
                   << terminalpp::use_alternate_screen_buffer()
                   << terminalpp::set_window_title("Shared vertical range");
    io_context.run();
    app.terminal() << terminalpp::use_normal_screen_buffer()
                   << terminalpp::show_cursor() << terminalpp::disable_mouse();
}
