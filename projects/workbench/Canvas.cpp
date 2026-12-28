#include <diagram/Geometry.hpp>
#include <diagram/Graph.hpp>
#include <orion/Scene.h>

/// Native and WebAssembly rendering state for one isolated diagram.
namespace workbench {
/// @brief Keep one instance per module.
/// @details A new workspace receives a fresh module and identifier table.
struct Canvas final {
    unsigned count { }; ///< Number of live rectangles.
    int width { }; ///< Horizontal clip extent.
    int height { }; ///< Vertical clip extent.
    diagram::Graph graph; ///< Ordered topology.
    diagram::Box boxes[diagram::capacity] { }; ///< Paint list for one frame.
};

/// @brief Access the active scene.
/// @details Each module instance owns its own storage.
/// @return State retained between commands.
Canvas& state()
{
    static Canvas instance;
    return instance;
}
/// @brief Keep nonzero camera defaults outside the zero-filled graph.
/// @details This avoids embedding the graph capacity in the module data.
/// @return The interactive view.
orion::Scene& scene()
{
    static orion::Scene current;
    return current;
}
extern "C" {
/// @brief Register a vertex and its view categories.
/// @details Register vertices before edges.
/// @param id Stable ordinal.
/// @param mask Allowed views.
/// @return One on success.
unsigned addNode(unsigned id, unsigned mask)
{
    return static_cast<unsigned>(scene().add(id, mask) && state().graph.insert(id));
}
/// @brief Insert an edge.
/// @details Missing identifiers do not create placeholder nodes.
/// @param from Origin.
/// @param to Destination.
/// @return Zero for success or an explicit link error.
unsigned addLink(unsigned from, unsigned to)
{
    return static_cast<unsigned>(state().graph.connect(from, to));
}
/// @brief Place all registered nodes.
/// @details Use stable identifier order for each layer.
void arrange()
{
    state().graph.layout();
}
/// @brief Submit one scene command.
/// @details A denied grant leaves all fields unchanged.
/// @param op Operation bit.
/// @param value Identifier or mask.
/// @param grants Authority supplied by the trusted adapter.
/// @return One for an accepted change.
unsigned change(unsigned op, unsigned value, unsigned grants)
{
    return static_cast<unsigned>(scene().apply(static_cast<orion::SceneAction>(op), value, grants));
}
/// @brief Query current state.
/// @details Neither query changes visibility.
/// @param key One for selection or four for highlight.
/// @return Stored identifier.
unsigned activeId(unsigned key)
{
    return key == 1U ? scene().selection() : scene().highlight();
}
/// @brief Change the visible level.
/// @details A zero request restores the prior view.
/// @param level Requested category.
/// @return One for success.
unsigned navigate(unsigned level)
{
    return static_cast<unsigned>(level == 0U ? scene().back() : scene().enter(level));
}
/// @brief Change the camera.
/// @details Retain the last valid camera on failure.
/// @param x Horizontal translation in pixels.
/// @param y Vertical translation in pixels.
/// @param zoom Pixels per diagram unit.
/// @return One for success.
unsigned positionCamera(int x, int y, int zoom)
{
    return static_cast<unsigned>(scene().camera({ x, y, zoom }));
}
/// @brief Read camera or layout coordinates.
/// @details Zero identifies the camera. Vertices use the full layout.
/// @param id Stable ordinal.
/// @param axis Zero for horizontal, one for vertical or two for scale.
/// @return Coordinate, or minus one for an unknown vertex.
int coordinate(unsigned id, unsigned axis)
{
    const orion::SceneCamera camera { scene().camera() };
    if (id == 0U) {
        return axis == 2U ? camera.zoom : (axis == 0U ? camera.x : camera.y);
    }
    const diagram::Position* const point { state().graph.find(id) };
    if (point == nullptr) {
        return -1;
    }
    return axis == 0U ? static_cast<int>(point->layer) * 240 : static_cast<int>(point->row) * 76;
}
/// @brief Begin a frame.
/// @details Reset only the paint list and viewport.
/// @param width Canvas width in pixels.
/// @param height Canvas height in pixels.
void resize(int width, int height)
{
    state().width  = width;
    state().height = height;
    state().count  = 0U;
}
/// @brief Project, clip and queue one node.
/// @details The host can supply local coordinates during neighbourhood inspection.
/// @param id Stable ordinal.
/// @param x Left edge in scene units.
/// @param y Top edge in scene units.
/// @return One for a visible primitive.
unsigned paint(unsigned id, int x, int y)
{
    if (!scene().visible(id) || (state().count == diagram::capacity)) {
        return 0U;
    }
    const int left { scene().project(x, 0U) };
    const int top { scene().project(y, 1U) };
    const int scale { scene().camera().zoom };
    const diagram::Box box { id, left, top, left + 200 * scale, top + 54 * scale };
    if ((box.right <= 0) || (box.bottom <= 0) || (box.left >= state().width) || (box.top >= state().height)) {
        return 0U;
    }
    state().boxes[state().count] = box;
    ++state().count;
    return 1U;
}
/// @brief Read the last visible primitive.
/// @details The host paints the label inside these exact bounds.
/// @param field Zero for left, one for top, two for right or three for bottom.
/// @return Selected coordinate or zero for an empty list.
int bound(unsigned field)
{
    if (state().count == 0U) {
        return 0;
    }
    const diagram::Box& box { state().boxes[state().count - 1U] };
    if (field < 2U) {
        return field == 0U ? box.left : box.top;
    }
    return field == 2U ? box.right : box.bottom;
}
/// @brief Pick in reverse paint order.
/// @details Ignore clipped pixels outside the viewport.
/// @param x Column in pixels.
/// @param y Row in pixels.
/// @return Topmost identifier or zero.
unsigned hit(int x, int y)
{
    if ((x < 0) || (y < 0) || (x >= state().width) || (y >= state().height)) {
        return 0U;
    }
    return diagram::pick(state().boxes, state().count, x, y);
}
}
}
