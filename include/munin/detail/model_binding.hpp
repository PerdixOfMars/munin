#pragma once
#include "munin/model.hpp"

namespace munin::detail {

//* =========================================================================
/// \brief Retain one source and disconnect before releasing it.
/// The component reads its initial value directly, without constructor signals.
//* =========================================================================
template <typename T>
class model_binding
{
public:
    using source_type = std::shared_ptr<model<T> const>;
    model_binding(source_type source, std::function<void()> refresh)
      : refresh_(std::move(refresh))
    {
        install(std::move(source));
    }

    void bind(std::shared_ptr<model_base const> source)
    {
        auto typed =
            std::dynamic_pointer_cast<model<T> const>(std::move(source));
        if (!typed) throw std::invalid_argument("Incompatible model type");
        install(std::move(typed));
        auto refresh = refresh_;
        refresh();
    }

    [[nodiscard]] auto snapshot() const
    {
        return source_->snapshot();
    }
    [[nodiscard]] std::weak_ptr<void> lifetime() const
    {
        return lifetime_;
    }

private:
    void install(source_type source)
    {
        if (!source) throw std::invalid_argument("Cannot bind a null model");
        (void)source->snapshot();
        auto lifetime = std::make_shared<int>(0);
        auto next = source->observe(
            [guard = std::weak_ptr<void>(lifetime), refresh = refresh_] {
                if (!guard.expired()) refresh();
            });
        connection_.disconnect();
        lifetime_ = std::move(lifetime);
        source_ = std::move(source);
        connection_ = std::move(next);
    }

    std::function<void()> refresh_;
    source_type source_;
    std::shared_ptr<void> lifetime_;
    boost::signals2::scoped_connection connection_;
};
}  // namespace munin::detail
