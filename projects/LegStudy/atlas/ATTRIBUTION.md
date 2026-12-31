# Leg Study anatomical data

The OBJ files adapt the right lower limb of the [Z-Anatomy human model](https://github.com/Z-Anatomy/Models-of-human-anatomy/tree/4a317a3b751835be3f4dcbc5550d3b7cd2cb8e97) by Kousaku Okubo, Gauthier Kervyn and Z-Anatomy contributors. Source revision `4a317a3b751835be3f4dcbc5550d3b7cd2cb8e97` comes from the JNUK-AI Anatomy export `ce900be`. The atlas geometry, derived landmark data and adaptations use [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). Retain these credits and identify changes when sharing adaptations.

BodyParts3D, © The Database Center for Life Science licensed under [CC Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).

The study selects and groups bones, muscles, tendons and fascia. It builds smooth muscle and connective tissue surfaces from voxel samples. The iliotibial tract has a separate file, `Fascia.obj`. The calcaneal tendon and the tendon of extensor digitorum longus remain in `Tendon.obj`.

The hip adaptation separates superficial and deep groups. It uses the right piriformis, superior and inferior gemelli, obturator internus and externus, and quadratus femoris from the same atlas. It separates the distal tendon from the obturator internus surface at the turn around the notch. The cut preserves the common boundary points. The study estimates the tendon boundary and guide from the geometry.

The conversion samples the pelvis and femur to fit the adjacent muscle surfaces. It reduces the triangle count, smooths the connected vertices with normalised neighbour weights and repairs shared edges. The joint surfaces allow for an articular gap around the fitted femoral head. The radial offset on each bone is 1.25 mm at a radius of 24 mm and decreases smoothly to zero at 38.4 mm.

The study reduces the triangle count and removes degenerate faces. The foot separates the fourteen phalanges into individual rigid meshes. The joint centres and resting angles use the atlas surfaces. The study fits a continuous outer surface to samples of the anatomy. It smooths the surface and shapes the heel, arch, toe pads and webbing. Coordinates use metres. The landmarks and joint paths approximate the anatomy for a graphics demonstration.
