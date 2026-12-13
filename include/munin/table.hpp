#pragma once
#include "munin/scrolling_lines.hpp"

namespace munin {
// Read-only two-column table. The first column takes spare width.
class MUNIN_EXPORT table final : public scrolling_lines
{
public:
    using row = std::pair<std::string, std::string>;
    table(std::string first, std::string second);
    void set_rows(std::vector<row> rows);

private:
    void layout_lines(std::size_t width) override;
    bool focus_when_fitting() const override
    {
        return !rows_.empty();
    }
    row headings_;
    std::vector<row> rows_;
};
}  // namespace munin
