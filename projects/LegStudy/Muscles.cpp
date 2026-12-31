#include "Leg.h"
#include "orion/Muscle.h"
#include "orion/Skeleton.h"
#include <cstddef>

namespace LegStudy {
Paths attachments(const orion::Skeleton& bind)
{
    // Convert the study landmarks from the atlas frame to each local bone frame.
    const auto site = [&bind](Joint frame, Point landmark) {
        return orion::MuscleSite { .joint = frame, .offset = landmark - bind.position(frame) };
    };
    constexpr Point rectusOrigin { .107F, .906F, -.011F };
    constexpr Point rectusBelly { .111F, .677F, -.042F };
    constexpr Point patellarGuide { .086F, .449F, -.016F };
    constexpr Point tibialTuberosity { .084F, .393F, -.004F };
    constexpr Point ischium { .064F, .803F, .053F };
    constexpr Point hamstringBelly { .095F, .610F, .052F };
    constexpr Point fibularHead { .121F, .407F, .047F };
    constexpr Point condyle { .074F, .483F, .051F };
    constexpr Point calfBelly { .077F, .312F, .078F };
    constexpr Point achilles { .081F, .155F, .073F };
    constexpr Point heel { .074F, .036F, .085F };
    constexpr Point tibialisOrigin { .107F, .404F, .016F };
    constexpr Point shin { .092F, .103F, .011F };
    constexpr Point instep { .062F, .051F, -.025F };
    return { orion::MusclePath(bind,
                 { site(Pelvis, rectusOrigin), site(Hip, rectusBelly), site(Patella, patellarGuide),
                     site(Knee, tibialTuberosity) }),
        orion::MusclePath(bind, { site(Pelvis, ischium), site(Hip, hamstringBelly), site(Knee, fibularHead) }),
        orion::MusclePath(bind, { site(Hip, condyle), site(Knee, calfBelly), site(Knee, achilles), site(Ankle, heel) }),
        orion::MusclePath(bind, { site(Knee, tibialisOrigin), site(Knee, shin), site(Ankle, instep) }) };
}

Tissues measure(const Paths& paths, const orion::Skeleton& pose)
{
    Tissues tissues;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        tissues.at(i) = paths.at(i).sample(pose);
    }
    return tissues;
}
}
