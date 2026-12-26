# Phase E · Frames and quantity kinds

## Executive Summary

Jonathan Noble approved decisions 001 and 003 for Phase E on 26 December 2026.
Orion now resolves rigid motion at one instant and checks pressure references.
Legacy scenes keep local coordinates. Environmental fields and further physics work remain outside this change.

## Architecture and scope

[Plan](../architecture/2026-12-26-world-roadmap.md) · [Survey pilot](../../../../Resolution/docs/reports/commits/2026-12-26-architecture-e.md)

`R540` adds a [frame graph](../../../include/orion/Spatial.h) alongside the visual transform tree.
The caller supplies one revision at one instant in nanoseconds from a common epoch.
A new graph replaces the entire pose cache for a new revision or instant.

Each link uses a unit quaternion and an origin in metres. The right-handed axes have positive Y up.
The start is inclusive and the end is exclusive. A static link has zero relative rates.
Supply both rates for a moving link at the requested instant. There is no interpolation.

```mermaid
flowchart LR
    Links[Active links] --> Validate{Unique path and valid rates?}
    Validate -->|Yes| Pose[Compose in binary64]
    Validate -->|No| Reject[Reject graph]
    Pose --> Offset[Subtract camera origin]
    Offset --> Render[Local floats]
```

![Coordinate path](figures/2026-12-26-architecture-e.svg)

## Velocity equation

For a local point $p$ and velocity $v$, the parent measures $u + Rv + \omega \times (Rp)$.
Here $u$ is the origin velocity and $R$ rotates local axes into parent axes.
Remove the target motion at the same point before applying the inverse rotation.
The [implementation](../../../src/orion/Spatial.cpp) excludes visual scale and shear.
A camera offset changes no pose. [Inspection](../../ModelControl.md#coordinate-context) names the unlocated frame.

`R541` extends the seven powers of `R319` and `R320` with [quantity kinds](../../../include/orion/Measure.h).
Use distinct energy and torque types. Add an observed reference to a gauge difference in pascals.
Reject missing references and negative absolute results. There is no default reference.

## Verification results

The original float control lost all 10 mm at 6400 km.
[Regression tests](../../../tests/CoreSpatialTests.cpp) require less than 0.1 mm error after a round trip.
They also check a lift on a rotating ship, a camera change, expired links, cycles and invalid rates.
Compile checks reject torque as energy and addition of two temperature points.
The pressure control requires 105 kPa absolute from 10 kPa gauge and a 95 kPa reference.
See the [proof boundary](../../../verification/TCB.md#frames-and-quantity-kinds).
