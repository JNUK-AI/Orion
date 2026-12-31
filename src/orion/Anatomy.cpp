#include "orion/Anatomy.h"
#include "orion/World.h"
#include <cmath>
#include <compare>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

namespace orion {
bool LayerAppearance::active() const
{
    return visible && (opacity > 0);
}

bool LayerAppearance::operator==(const LayerAppearance& other) const
{
    // Exact settings determine whether a cached surface can be reused, even near zero opacity.
    const std::partial_ordering order = opacity <=> other.opacity;
    return (visible == other.visible) && std::is_eq(order);
}

LayerAppearance AnatomicalLayers::at(AnatomicalLayer layer) const
{
    return m_settings.at(static_cast<std::size_t>(layer));
}

void AnatomicalLayers::setVisible(AnatomicalLayer layer, bool visible)
{
    m_settings.at(static_cast<std::size_t>(layer)).visible = visible;
}

void AnatomicalLayers::setOpacity(AnatomicalLayer layer, float opacity)
{
    if (!std::isfinite(opacity) || (opacity < 0) || (opacity > 1)) {
        throw std::invalid_argument("Anatomical opacity must be between zero and one");
    }
    m_settings.at(static_cast<std::size_t>(layer)).opacity = opacity;
}

Mesh AnatomicalLayers::apply(AnatomicalLayer layer, const Mesh& source) const
{
    const LayerAppearance appearance = at(layer);
    if (!source || !appearance.active()) {
        return { };
    }
    if (appearance.opacity >= 1) {
        return source;
    }
    auto mesh = std::make_shared<std::vector<Vertex>>(*source);
    for (Vertex& vertex : *mesh) {
        vertex.opacity *= appearance.opacity;
    }
    return mesh;
}
}
