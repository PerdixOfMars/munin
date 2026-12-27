#pragma once
#include "munin/render_surface.hpp"

#include <terminalpp/algorithm/for_each_in_region.hpp>
#include <terminalpp/string.hpp>

#include <algorithm>
#include <vector>

namespace munin::detail {
using coordinate = terminalpp::coordinate_type;

// Draw only the requested cells, including blanks left by shrinking content.
template <class Read>
void draw_document(
    render_surface &surface, terminalpp::rectangle region, Read read)
{
    terminalpp::for_each_in_region(
        surface,
        region,
        [&](terminalpp::element &cell, coordinate x, coordinate y) {
            cell = read(x, y);
        });
}

struct document_cursor
{
    std::int32_t caret_position_ = 0;
    terminalpp::point cursor_position_{};
    void seek(std::int32_t index, std::int32_t length)
    {
        caret_position_ = std::clamp(index, 0, length);
    }
};

// Line starts and cells are built together. An exact-width line reserves
// a following insertion point, which an immediate newline also occupies.
class text_layout
{
    struct row
    {
        coordinate start;
        terminalpp::string cells;
    };
    std::vector<row> rows_{
        {0, {}}
    };

public:
    void reflow(terminalpp::string const &text, coordinate width)
    {
        rows_.assign(1, row{0, {}});
        coordinate index = 0;
        bool wrapped = false;
        for (auto const &cell : text)
        {
            ++index;
            if (cell.glyph_.character_ == '\n')
            {
                if (wrapped)
                    rows_.back().start = index;
                else
                    rows_.push_back({index, {}});
                wrapped = false;
                continue;
            }
            rows_.back().cells += cell;
            wrapped =
                width > 0
                && rows_.back().cells.size() == static_cast<std::size_t>(width);
            if (wrapped) rows_.push_back({index, {}});
        }
    }
    coordinate height() const
    {
        return static_cast<coordinate>(rows_.size());
    }
    terminalpp::element cell(coordinate x, coordinate y) const
    {
        if (y >= height()
            || x >= static_cast<coordinate>(rows_[y].cells.size()))
            return terminalpp::element{' '};
        return rows_[y].cells[x];
    }
    terminalpp::point location_of(coordinate index, coordinate width) const
    {
        auto it = std::upper_bound(
            rows_.begin(),
            rows_.end(),
            index,
            [](coordinate offset, row const &line) {
                return offset < line.start;
            });
        auto y = static_cast<coordinate>(it - rows_.begin() - 1);
        auto x = index - rows_[y].start;
        if (width > 0 && x == width) return {0, y + 1};
        return {x, y};
    }
    coordinate position_at(terminalpp::point point, coordinate width) const
    {
        auto const &line = rows_[std::clamp(point.y_, 0, height() - 1)];
        auto last = std::min(
            std::max(0, width - 1), static_cast<coordinate>(line.cells.size()));
        return line.start + std::clamp(point.x_, 0, last);
    }
};
}  // namespace munin::detail
