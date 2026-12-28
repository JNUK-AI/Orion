#include <orion/Scene.h>

namespace orion {
bool Scene::add(unsigned id, unsigned mask) noexcept
{
    if ((id == 0U) || (id > 4096U) || (mask == 0U) || (mask > 7U) || (m_members[id] != 0U)) {
        return false;
    }
    m_members[id] = mask;
    return true;
}
bool Scene::enter(unsigned view) noexcept
{
    if ((m_depth >= 2U) || ((view != 1U) && (view != 2U) && (view != 4U))) {
        return false;
    }
    ++m_depth;
    m_views[m_depth]   = view;
    m_cameras[m_depth] = { };
    return true;
}
bool Scene::back() noexcept
{
    if (m_depth == 0U) {
        return false;
    }
    --m_depth;
    return true;
}
bool Scene::camera(SceneCamera value) noexcept
{
    if ((value.zoom < 1) || (value.zoom > 16) || (value.x < -10000000) || (value.x > 10000000) || (value.y < -10000000)
        || (value.y > 10000000)) {
        return false;
    }
    m_cameras[m_depth] = value;
    return true;
}
SceneCamera Scene::camera() const noexcept
{
    return m_cameras[m_depth];
}
bool Scene::apply(SceneAction action, unsigned value, unsigned grants) noexcept
{
    if ((grants & static_cast<unsigned>(action)) == 0U) {
        return false;
    }
    if (action == SceneAction::Filter) {
        if (value > 7U) {
            return false;
        }
        m_filter = value;
        return true;
    }
    if ((value > 4096U) || ((value != 0U) && (m_members[value] == 0U))) {
        return false;
    }
    if (action == SceneAction::Select) {
        m_selected = value;
    } else if (action == SceneAction::Highlight) {
        m_mark = value;
    } else {
        return false;
    }
    return true;
}
bool Scene::visible(unsigned id) const noexcept
{
    return (id <= 4096U) && ((m_members[id] & m_views[m_depth] & m_filter) != 0U);
}
unsigned Scene::selection() const noexcept
{
    return m_selected;
}
unsigned Scene::highlight() const noexcept
{
    return m_mark;
}
int Scene::project(int coordinate, unsigned axis) const noexcept
{
    const int bounded { coordinate < -10000000 ? -10000000 : (coordinate > 10000000 ? 10000000 : coordinate) };
    const SceneCamera current { camera() };
    return bounded * current.zoom + ((axis == 0U) ? current.x : current.y);
}
}
