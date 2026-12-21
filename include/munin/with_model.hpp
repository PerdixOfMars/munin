#pragma once
#include <memory>

namespace munin {

/// \brief Bind a source while preserving the concrete component pointer.
template <typename Source>
struct with_model
{
    std::shared_ptr<Source> source_;
    template <typename Component>
    friend std::shared_ptr<Component> operator|(
        std::shared_ptr<Component> const &component, with_model const &binding)
    {
        component->set_model(binding.source_);
        return component;
    }
};
}  // namespace munin
