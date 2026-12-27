#include "munin/wrapped_text.hpp"

#include "munin/table.hpp"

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
}  // namespace munin
