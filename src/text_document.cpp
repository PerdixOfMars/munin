#include "munin/text_document.hpp"

#include "munin/value_model.hpp"

#include <algorithm>
#include <deque>
namespace munin {
namespace {
class default_text_document final : public text_document
{
public:
    explicit default_text_document(std::size_t limit) : text_document(limit)
    {
    }

private:
    snapshot_type do_snapshot() const override
    {
        return state_.snapshot();
    }
    boost::signals2::connection do_observe(
        observer_type observer) const override
    {
        return state_.observe(std::move(observer));
    }
    void do_publish(text_state next) override
    {
        state_.set(std::move(next));
    }
    value_model<text_state> state_{text_state{}};
};
}  // namespace
struct text_document::impl
{
    explicit impl(std::size_t limit) : limit_(limit)
    {
    }
    std::size_t limit_;
    std::deque<std::function<void(text_state &)>> pending_;
    void apply(
        text_document &document, std::function<void(text_state &)> change)
    {
        pending_.push_back(std::move(change));
        if (pending_.size() > 1) return;
        try
        {
            while (!pending_.empty())
            {
                auto current = document.snapshot();
                auto next = *current;
                pending_.front()(next);
                if (next.content_ != current->content_
                    || next.excess_ != current->excess_)
                    document.do_publish(std::move(next));
                pending_.pop_front();
            }
        }
        catch (...)
        {
            pending_.clear();
            throw;
        }
    }
};
text_document::text_document(std::size_t limit)
  : pimpl_(std::make_unique<impl>(limit))
{
}
text_document::~text_document() = default;
std::size_t text_document::limit() const
{
    return pimpl_->limit_;
}
void text_document::replace(terminalpp::string const &text)
{
    pimpl_->apply(*this, [text, limit = limit()](text_state &state) {
        auto count = limit ? std::min(text.size(), limit) : text.size();
        state = {
            terminalpp::string(text.begin(), text.begin() + count),
            text.size() - count};
    });
}
void text_document::clear()
{
    replace({});
}
void text_document::insert(text_index position, terminalpp::string const &text)
{
    pimpl_->apply(*this, [position, text, limit = limit()](text_state &state) {
        auto &content = state.content_;
        auto at =
            std::clamp(position, 0, static_cast<text_index>(content.size()));
        terminalpp::string accepted;
        for (auto const &element : text)
        {
            if (!is_printable(element.glyph_)
                || element.glyph_.character_ <= terminalpp::detail::ascii::esc)
                continue;
            if (limit && content.size() + accepted.size() >= limit)
                ++state.excess_;
            else
                accepted += element;
        }
        content.insert(content.begin() + at, accepted.begin(), accepted.end());
    });
}
void text_document::backspace(text_index position)
{
    pimpl_->apply(*this, [position](text_state &state) {
        auto &content = state.content_;
        auto at =
            std::clamp(position, 0, static_cast<text_index>(content.size()));
        if (state.excess_)
            --state.excess_;
        else if (at)
            content.erase(content.begin() + at - 1, content.begin() + at);
    });
}
void text_document::erase(text_index position)
{
    pimpl_->apply(*this, [position](text_state &state) {
        auto &content = state.content_;
        auto at =
            std::clamp(position, 0, static_cast<text_index>(content.size()));
        if (!state.excess_ && at < static_cast<text_index>(content.size()))
            content.erase(content.begin() + at, content.begin() + at + 1);
    });
}
std::shared_ptr<text_document> make_text_document(
    terminalpp::string const &text, std::size_t limit)
{
    auto result = std::make_shared<default_text_document>(limit);
    result->replace(text);
    return result;
}
}  // namespace munin
