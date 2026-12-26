#include <algorithm>
#include <array>
#include <openssl/rand.h>
#include <orion/World.h>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace orion {
namespace {
constexpr size_t width            = 16; ///< Bytes in an object key.
constexpr std::string_view digits = "0123456789abcdef"; ///< Canonical alphabet.

/// @brief Require a valid identity operation.
/// @details Fail before installing an invalid merge.
/// @param allowed True for a valid request.
void accept(bool allowed)
{
    if (!allowed) {
        throw std::invalid_argument("Invalid or conflicting object identity");
    }
}

/// @brief Translate a connection or representation owner.
/// @details Leave external references unchanged.
/// @param keys Copied identities.
/// @param key Original object key.
/// @return New or external key.
std::string translate(const std::map<std::string, std::string>& keys, const std::string& key)
{
    return keys.contains(key) ? keys.at(key) : key;
}

/// @brief Map incoming connections and representations.
/// @details A copy retains external destinations. Each copied form gets a new key.
/// @param target Staged destination.
/// @param source Original table.
/// @param keys Object translation.
/// @param copy True for a new copy.
void importRecords(World& target, const ObjectTable& source, const std::map<std::string, std::string>& keys, bool copy)
{
    std::map<std::string, std::string> forms;
    for (const ObjectLink& link : source.links) {
        if (!copy || keys.contains(link.from)) {
            target.connect({ link.kind, translate(keys, link.from), translate(keys, link.to) });
        }
    }
    for (const Representation& form : source.forms) {
        if (!keys.contains(form.object)) {
            continue;
        }
        if (copy && !forms.contains(form.key)) {
            forms.emplace(form.key, newObject());
        }
        target.represent({ keys.at(form.object), translate(forms, form.key), copy ? newObject() : form.revision });
    }
}
}

bool validObject(const std::string& value)
{
    return (value.size() == width * 2) && (value.find_first_not_of(digits) == std::string::npos)
        && (value.find_first_not_of('0') != std::string::npos);
}

std::string newObject()
{
    std::array<unsigned char, width> bytes { };
    if (RAND_bytes(bytes.data(), static_cast<int>(width)) != 1) {
        throw std::runtime_error("Cannot allocate an object identity");
    }
    std::string result;
    for (const unsigned char byte : bytes) {
        result += digits.at(static_cast<unsigned>(byte) >> 4U);
        result += digits.at(static_cast<unsigned>(byte) & 15U);
    }
    accept(validObject(result));
    return result;
}

bool World::readOnly() const
{
    return m_protected;
}

const ObjectTable* World::identities() const
{
    return m_table ? &*m_table : nullptr;
}

ObjectHandle World::handle(Id local) const
{
    return { m_generation, local, m_table.value().objects.at(local) };
}

Id World::resolve(const ObjectHandle& reference) const
{
    if (!m_table || (reference.generation != m_generation) || !contains(reference.local)) {
        return 0;
    }
    return m_table->objects.at(reference.local) == reference.object ? reference.local : 0;
}

Id World::locate(const std::string& key) const
{
    if (m_table) {
        for (const auto& [local, object] : m_table->objects) {
            if (object == key) {
                return local;
            }
        }
    }
    return 0;
}

void World::connect(ObjectLink link)
{
    ObjectTable& table = m_table.value();
    accept(validObject(link.from) && validObject(link.to));
    accept(!table.retired.contains(link.from) && !table.retired.contains(link.to));
    if (std::ranges::find(table.links, link) == table.links.end()) {
        table.links.push_back(std::move(link));
    }
}

void World::represent(Representation form)
{
    ObjectTable& table = m_table.value();
    accept((locate(form.object) != 0) && validObject(form.key) && validObject(form.revision));
    accept((form.object != form.key) && (form.key != form.revision) && (form.object != form.revision));
    for (const Representation& prior : table.forms) {
        accept((prior.key != form.key) || ((prior.object == form.object) && (prior.revision != form.revision)));
    }
    table.forms.push_back(std::move(form));
}

void World::copyLinks(const std::map<Id, Id>& copies)
{
    if (!m_table) {
        return;
    }
    std::map<std::string, std::string> keys;
    for (const auto& [original, copy] : copies) {
        keys.emplace(handle(original).object, handle(copy).object);
    }
    const ObjectTable source = *m_table;
    importRecords(*this, source, keys, true);
}

std::map<Id, Id> World::merge(const World& incoming, bool remap)
{
    accept(m_table.has_value() && incoming.m_table.has_value() && !incoming.readOnly());
    accept(m_requirements == incoming.m_requirements);
    World candidate = *this;
    std::map<Id, Id> locals;
    std::map<std::string, std::string> keys;
    const ObjectTable& source = *incoming.m_table;
    if (!remap) {
        for (const std::string& key : source.retired) {
            accept(locate(key) == 0);
            candidate.m_table->retired.insert(key);
        }
    }
    for (const auto& [local, key] : source.objects) {
        if (!remap) {
            accept((candidate.locate(key) == 0) && !candidate.m_table->retired.contains(key));
        }
        const Id created      = candidate.create(incoming.at(local).name);
        candidate.at(created) = incoming.at(local);
        if (!remap) {
            candidate.m_table->objects.at(created) = key;
        }
        keys.emplace(key, candidate.handle(created).object);
        locals.emplace(local, created);
    }
    for (const auto& [local, created] : locals) {
        const Id ancestor = incoming.parent(local);
        if (ancestor != 0) {
            accept(candidate.reparent(created, locals.at(ancestor)));
        }
    }
    importRecords(candidate, source, keys, remap);
    *this = std::move(candidate);
    return locals;
}

World World::unload(Id root)
{
    accept(m_table.has_value() && (parent(root) == 0));
    World detached;
    detached.m_requirements = m_requirements;
    detached.m_table.emplace();
    detached.m_table->origin.space  = newObject();
    detached.m_table->origin.source = m_table->origin.source;
    detached.m_generation           = newObject();
    const std::vector<Id> members   = branch(root);
    for (Id local : members) {
        detached.m_entities.insert(m_entities.extract(local));
        detached.m_parents.insert(m_parents.extract(local));
        detached.m_table->objects.insert(m_table->objects.extract(local));
    }
    detached.m_next = m_next;
    for (const Representation& form : m_table->forms) {
        if (detached.locate(form.object) != 0) {
            detached.represent(form);
        }
    }
    std::erase_if(m_table->forms, [&](const Representation& form) { return detached.locate(form.object) != 0; });
    detached.m_table->links = m_table->links;
    return detached;
}

void World::retainHistory(const World& previous)
{
    if (!m_table || !previous.m_table) {
        return;
    }
    m_next = std::max(m_next, previous.m_next);
    for (const auto& [local, key] : previous.m_table->objects) {
        if (locate(key) == 0) {
            m_table->retired.insert(key);
        }
    }
    for (const std::string& key : previous.m_table->retired) {
        if (locate(key) == 0) {
            m_table->retired.insert(key);
        }
    }
}

bool ObjectLink::operator==(const ObjectLink& other) const
{
    return (kind == other.kind) && (from == other.from) && (to == other.to);
}

bool Representation::operator==(const Representation& other) const
{
    return (object == other.object) && (key == other.key) && (revision == other.revision);
}

bool MigrationMap::operator==(const MigrationMap& other) const
{
    return (space == other.space) && (source == other.source) && (legacy == other.legacy);
}

bool ObjectTable::operator==(const ObjectTable& other) const
{
    return (origin == other.origin) && (objects == other.objects) && (retired == other.retired)
        && (links == other.links) && (forms == other.forms);
}
}
