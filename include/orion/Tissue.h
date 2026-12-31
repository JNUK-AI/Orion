#pragma once
#include <cstddef>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <orion/Muscle.h>
#include <orion/World.h>
#include <span>
#include <vector>

namespace orion {
/// @brief Describe one elastic body as a sequence of oriented sections.
/// @details The first and last centres are fixed attachments. Consecutive sections bound a convex span.
struct Tissue final {
    std::vector<MuscleSection> sections; ///< Unloaded or deformed geometry in metres.
    float modulus = 20000; ///< Positive transverse elastic modulus in pascals.
};

/// @brief Locate a possible overlap of two continuous spans.
/// @details The test uses a conservative projection along the shortest line between the two axes.
struct TissueContact final {
    std::size_t first; ///< First body index.
    std::size_t second; ///< Second body index.
    std::size_t start; ///< First section on the first body.
    std::size_t other; ///< First section on the second body.
    glm::vec3 normal; ///< Unit vector from the first span towards the second.
    float depth; ///< Overlap of the projected intervals in metres.
};

/// @brief Store one equilibrium estimate for the supplied pose.
/// @details Retain input order. The caller owns the result. A new solve starts from unloaded geometry.
struct TissueSolution final {
    std::vector<Tissue> bodies; ///< Deformed sections for rendering and surface queries.
    std::vector<std::vector<float>>
        pressure; ///< Maximum transverse compressive stress in pascals per body and section.
    float peak = 0; ///< Maximum pressure in pascals, zero without compression.
};

/// @brief Detect possible contact between different bodies.
/// @details Test the spans between stations as well as the end caps. Throw std::invalid_argument
/// for invalid sections, coincident neighbours, fewer than two sections or invalid moduli.
/// @param bodies Borrowed sections in one model frame.
/// @return Candidate contacts in body and span order. Tangency permits zero separation.
std::vector<TissueContact> tissueContacts(std::span<const Tissue> bodies);

/// @brief Settle deformable bodies against their neighbours in the current pose.
/// @details Use elastic displacement of interior sections followed by transverse compression.
/// Validate as for tissueContacts. Throw std::domain_error for unresolved contact. Inputs stay unchanged.
/// @param bodies Unloaded geometry in one frame, borrowed for this call.
/// @return Independent section geometry and pressure.
TissueSolution settleTissues(std::span<const Tissue> bodies);

/// @brief Compress the skin between two links at a hinge.
/// @details Use a common contact plane through the pivot. Opposite link directions describe an open joint.
class TissueFold final {
public:
    /// @brief Construct a fold in the frame of the posed skin.
    /// @details Throw std::invalid_argument for non-finite inputs, zero or equal directions,
    /// a non-positive radius or compression outside the closed unit interval.
    /// @param pivot Joint centre in metres.
    /// @param first Direction from the pivot along the first link.
    /// @param second Direction from the pivot along the second link.
    /// @param radius Effective radius of the soft tissue in metres.
    /// @param compression Fraction of full contact from zero to one.
    TissueFold(glm::vec3 pivot, glm::vec3 first, glm::vec3 second, float radius, float compression);

    /// @brief Move a skin point towards the inside of the joint.
    /// @details Keep the outer contour and the original side of the plane. Throw std::invalid_argument for non-finite
    /// input.
    /// @param point Posed skin point in metres.
    /// @return Adjusted position in the same frame.
    glm::vec3 deform(glm::vec3 point) const;

private:
    glm::vec3 m_pivot; ///< Origin in metres.
    float m_radius; ///< Tissue radius in metres.
    float m_compression; ///< Fraction of full compression.
    glm::vec3 m_normal { 0 }; ///< Unit normal from the first link towards the second.
    glm::vec3 m_axis { 0 }; ///< Unit hinge axis when bent.
    glm::vec3 m_inward { 0 }; ///< Direction into the fold along the bisector.
    float m_sine   = 0; ///< Sine of half the angle between the links.
    float m_cosine = 0; ///< Cosine of half the angle between the links.
};

/// @brief Set the elastic response of two skin layers in series.
/// @details The combined thickness includes the free space between the two reference surfaces.
struct SkinMaterial final {
    float thickness; ///< Unloaded thickness in metres.
    float compression; ///< Normal stiffness per unit area in pascals per metre.
    float shear; ///< Tangential stiffness per unit area in pascals per metre.
    float friction; ///< Non-negative Coulomb coefficient.
};

/// @brief Attach a square sample grid to an interface.
/// @details The cross product of the two unit tangents points towards the positive sheet.
struct SkinPlane final {
    glm::vec3 centre; ///< Grid centre in metres.
    glm::vec3 along; ///< Unit vector along each row.
    glm::vec3 lateral; ///< Orthogonal unit vector along each column.
};

/// @brief Store the reaction per unit area on the positive sheet.
/// @details The negative sheet receives the opposite reaction. Released cells have zero stress.
struct SkinStress final {
    float pressure = 0; ///< Normal stress in pascals.
    glm::vec2 traction { 0 }; ///< Tangential stress in pascals along the two grid axes.
    bool sliding = false; ///< True when friction limits the trial stress on this step.
};

/// @brief Integrate the contact patch over its projected area.
/// @details The tangent components refer to the supplied plane.
struct SkinReaction final {
    glm::vec3 force { 0 }; ///< Total force on the positive sheet in newtons in model coordinates.
    glm::vec2 shear { 0 }; ///< Tangential part of the force in newtons in grid coordinates.
    float peak        = 0; ///< Maximum skin pressure in pascals.
    float area        = 0; ///< Area under load in square metres.
    float slidingArea = 0; ///< Area at slip on this step in square metres.
};

/// @brief Resolve pressure and dry friction between two opposed skin surfaces.
/// @details Track elastic shear at fixed sites in a moving plane. Keep a separate instance for each interface.
class SkinContact final {
public:
    /// @brief Configure a square grid of independent elastic contacts.
    /// @details Throw std::invalid_argument for non-finite or non-positive values. Zero friction is valid.
    /// @param material Combined material properties.
    /// @param side Number of samples per grid axis.
    /// @param pitch Distance between samples in metres.
    SkinContact(SkinMaterial material, std::size_t side, float pitch);

    /// @brief Evaluate one step of imposed displacement.
    /// @details Supply outward winding and stable corner order. Keep the plane between the two surfaces.
    /// Use a new instance after a change of topology. Throw std::invalid_argument for invalid frames,
    /// missing geometry, incomplete faces, non-finite positions or changes of vertex count. Ignore faces
    /// that share a corner or face the same way. Throw std::overflow_error for excessive loads.
    /// Preserve state on failure.
    /// @param skin Immutable triangle list with both surfaces. Retain shared ownership until the next step.
    /// @param plane Orthonormal frame for this step in the same model space.
    void step(const Mesh& skin, const SkinPlane& plane);

    /// @brief Hold both sheets in the current pose for a step.
    /// @details Clear slip flags and keep the elastic reaction without another geometry query.
    void hold();

    /// @brief Read the pressure and shear field.
    /// @details Rows start at the negative lateral edge. Read each row in the positive along direction.
    /// @return Borrowed cells until the next step or destruction.
    std::span<const SkinStress> cells() const;

    /// @brief Integrate the friction moment about a point.
    /// @details Use the positive sheet and the last grid frame. Throw std::invalid_argument for a non-finite pivot
    /// and std::overflow_error for an excessive moment.
    /// @param pivot Point on the rotation axis in model coordinates in metres.
    /// @return Torque vector in newton metres.
    glm::vec3 frictionMoment(glm::vec3 pivot) const;

    /// @brief Read the integrated reaction.
    /// @details Each site represents a square with side length equal to the pitch.
    /// @return Last accepted load or zero before the first step.
    SkinReaction reaction() const;

private:
    SkinMaterial m_material; ///< Combined elastic and friction parameters.
    std::size_t m_side; ///< Cell count per axis.
    float m_pitch; ///< Cell width in metres.
    Mesh m_previous; ///< Immutable material points on the preceding step.
    SkinPlane m_frame { }; ///< Previous grid for material travel.
    std::vector<SkinStress> m_cells; ///< Local contact memory.
    SkinReaction m_reaction; ///< Integrated result.
};
}
