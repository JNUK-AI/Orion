#include <orion/Boundary.h>
#include <orion/Identity.h>

namespace orion {
bool agreesAcross(const ObjectLink& outgoing, const ObjectLink& incoming)
{
    return (outgoing.kind == Relation::Network) && (outgoing == incoming) && (outgoing.from != outgoing.to)
        && validObject(outgoing.from) && validObject(outgoing.to);
}
}
