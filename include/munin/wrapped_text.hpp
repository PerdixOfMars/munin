#pragma once
#include "munin/scrolling_lines.hpp"

namespace munin {
class MUNIN_EXPORT wrapped_text final : public scrolling_lines
{
public:
    void set_content(std::vector<std::string> paragraphs);

private:
    void layout_lines(std::size_t width) override;
    std::vector<std::string> paragraphs_;
};
}  // namespace munin
