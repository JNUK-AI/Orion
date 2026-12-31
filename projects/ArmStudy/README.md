# Articulated arm

Press **3** for bones. Hold **Q** to pronate the forearm. Hold **E** to supinate it. The turquoise radius carries the hand around the gold ulna. Press **3** again to see the muscle paths. Press **3** a third time to see tissue pressure through the skin. Hold **Q** or **E** in this view to inspect the forearm contour. Press **7** to return to the skin.

Start with a stationary arm. Press **2** to remove the short sleeve and inspect the shoulder. Hold **D** to flex the elbow. Use **Q** and **E** to turn the forearm. Press **5** to request maximum flexion. The forearm and upper arm meet along the inner elbow. The skin contact map appears on the left. Turn the forearm until the skin slides. Release the key to hold the pose. Reverse the turn to unload the skin and change the direction of friction. Hold **Q** or **E** to inspect the crease as the hand turns. At the limit, press **4** to compare the elbow shape and the measured volume. Press **7** to reset the study.

## Run the player

Use the [Orion dependencies](../../README.md#dependencies). Run these commands from the repository root.

```sh
cmake --preset release -B build/arm -DORION_EXTENSION="$PWD/projects/ArmStudy/Study.cpp"
cmake --build build/arm --target player
"$PWD/build/arm/player" --msaa 4 "$PWD/projects/ArmStudy/ArmStudy.world"
```

The [project](ArmStudy.world) selects the study camera. The [extension](Study.cpp) creates the surfaces in the Play copy. Other worlds retain their own cameras and surfaces.

| Control | Action |
| --- | --- |
| A, D | Extend or flex the elbow. Hold Shift for faster motion. |
| Q, E | Turn the forearm and hand. Manual joint input stops the automatic cycle. |
| W, S | Move the camera closer or farther away. |
| Arrow keys or right mouse drag | Orbit the arm. |
| 1 | Start or stop the automatic flexion and twist cycle. |
| 2 | Show or hide the sleeve in the surface view. |
| 3 | Cycle through skin, bones, muscles, the translucent pressure overlay, joint weights and triangle edges. The inspection views hide the sleeve. |
| 4 | Switch between dual quaternion skinning with volume correction and linear skinning without correction. |
| 5 | Request maximum flexion. Press again to extend. |
| 6 | Hide or show the controls and measurements. |
| 7 | Restore the initial pose, camera and display settings. |
| Space, Escape | Pause or resume the player, or exit. |

## What to inspect

- **Skin** — The [bind mesh](Geometry.cpp) has one connected surface from the shoulder to all five fingertips. Each finger shares edges with the palm. The thumb has an opening in the palm at its root. The radius carries the hand. The forearm skin distributes the turn between the elbow and wrist. The fingers keep a relaxed pose.
- **Weights** — Blue indicates the upper arm. Green indicates the ulna. Orange indicates the radius. Gold indicates the hand. The colours use the actual joint contributions.
- **Volume** — The display gives the enclosed arm volume as a percentage of the rest volume. The [pose calculation](Anatomy.cpp) applies a muscle displacement and rebuilds normals. The corrected path scales depth perpendicular to the bend plane. The relative areas of the two guard sections determine how much each region can change depth. This gives the thinner forearm less compression. The hand weight reduces the correction to zero across the wrist. This preserves total volume. Local tissue can change shape and volume.
- **Contact** — Two capsules move with the bones outside the shared elbow. The solver keeps a 3 mm margin between the capsules. LIMIT means that the requested pose would violate this margin. The display gives the accepted angle. The 3 mm margin applies to the guards. The [skin fold](../../include/orion/Tissue.h) closes as the guards approach the limit. At full flexion, a small separation keeps the two surfaces distinct. The [fold tests](PressureTests.cpp) measure a 20 mm by 8 mm patch between the two skin surfaces. The maximum permitted gap at the samples is 0.3 mm. The [continuity tests](StudyTests.cpp) also check for penetration.
- **Pressure** — Blue marks unloaded sections. Red and yellow show more compression. The scale stays fixed from 0 to 20 kPa. PEAK gives the largest value on any section, including those behind other muscles. ELBOW shows the separate contact limit for flexion.
- **Sleeve** — Two layers of fabric meet at the hems. Both ends are open around the complete upper arm. The sleeve follows the same muscle displacement and depth correction as the skin. It is a fitted garment with no cloth dynamics.

## Anatomical model

The [fitted atlas](atlas/ATTRIBUTION.md) uses the left arm from the Anatomy project. The study aligns the elbow hinge and the forearm in a common frame. It fits the hand bones to the relaxed finger positions. CMake copies the four meshes and their credits to the ArmStudy directory beside the executable. Keep this directory with the player.

The [rig](Forearm.cpp) uses the joint hierarchy and tendon routes in [MyoArm](https://github.com/MyoHub/myo_sim/tree/47a8413aa583fa4e2b2555b99acfa0e6d110f4c2/myo_sim/models/arm/assets) as a reference. Flexion turns the ulna about the humerus. The rotation axis passes through the proximal radial head and the distal ulnar head. The display gives the angle from neutral up to 85 degrees in either direction. PRO indicates pronation. SUP indicates supination.

| Muscle | Attachment frames | Motion to inspect |
| --- | --- | --- |
| Biceps brachii | Fixed shoulder to radius | Shortens in flexion and responds to supination. |
| Triceps brachii | Fixed shoulder to ulna | Lengthens in flexion. Pure forearm rotation keeps its length. |
| Brachialis | Humerus to ulna | Shortens in flexion. |
| Brachioradialis | Humerus to distal radius | Connects the upper arm to the thumb side of the wrist. |
| Pronator teres | Humerus to radius | Shortens in pronation. |
| Pronator quadratus | Distal ulna to radius | Shortens in pronation. |
| Supinator | Proximal ulna to radius | Shortens in supination. |
| Extensor carpi radialis longus | Humerus to second metacarpal | Follows the radial side of the wrist. |
| Flexor carpi radialis | Humerus to second metacarpal | Passes on the palm side of the wrist. |
| Flexor carpi ulnaris | Humerus to pisiform | Follows the ulna to the heel of the palm. |
| Extensor carpi ulnaris | Humerus to fifth metacarpal | Passes behind the distal ulna. |

The [path solver](../../include/orion/Muscle.h) follows each site in its bone frame. It scales transverse dimensions by the square root of rest length divided by current length. The [muscle view](Dissection.cpp) shows the tapered lengths and pale tendons.

The [tissue solver](../../src/orion/Tissue.cpp) checks all 55 pairs of muscles. Each pose starts from the unloaded paths. The solver moves the internal sections against elastic resistance and keeps the tendon ends on their bones. It then reduces the transverse radii to separate the surfaces. The skin, sleeve and muscle mesh use the same solution.

The skin contact constraint uses the angle between the links, their radii and the guard clearance. It moves facing points towards the plane that bisects the joint. The crease opens again as the guard clearance increases. The pressure overlay shows compression between muscles only.

### Skin pressure and friction

The [contact solver](../../src/orion/SkinContact.cpp) uses the final body triangles. A grid of 40 by 40 cells follows the plane of the fold. The sample pitch is 3 mm. The map points away from the elbow to the right and along the hinge axis upwards. Blue, red and yellow indicate increasing pressure from 0 to 12 kPa. Dots indicate no contact.

- **PEAK** gives the highest skin pressure in kPa. The solver multiplies closure of the 0.6 mm layer by a normal stiffness of 20 MPa/m.
- **SHEAR** gives the resultant friction force on the forearm in N. The arrow starts at the centre of pressure and shows the direction of forces of at least 0.5 N. Relative motion stretches the layer with a tangential stiffness of 2 MPa/m.
- **SLIP** gives the percentage of the loaded area that slides on this step. Each cell limits shear stress to 0.45 times its pressure. At rest the elastic stress remains. Separation clears the load.

The moment of the friction forces about the forearm axis resists manual rotation on the next step. An opposing moment of 0.45 N m halves the rotation speed. Reverse motion can release the stored load. The automatic cycle prescribes both angles. A change of skinning method starts a new contact history. The material values illustrate the response. They have no calibration to human skin.

The muscle overlay estimates pressure from the largest fractional reduction in radius at each section. It multiplies this strain by an illustrative elastic modulus of 20 kPa. This is a quasi-static model. It does not simulate inertia, individual fibre contact, muscle contact with the bone surfaces or conservation of each muscle volume.

The skin and garment use the same elliptical sections as the visible muscles. At each skin point, Orion measures the gap to each nearby section along the direction from its centre. The outward displacement depends on the gap and direction. It falls to zero at the smaller of 30 mm and the section diameter. The strongest section determines the lift. Each layer of the sleeve uses the underlying skin position for this calculation.

The shoulder stays fixed. One path represents each muscle. Guide sites approximate tendon routing. This geometric study does not calculate muscle activation, muscle forces or contact between individual muscle fibres.

## Repeat the checks

After a [development build](../../README.md#quick-start), run the following command.

```sh
ctest --preset headless -R '^(SkinPressure[.]|SkinFriction[.]|SoftTissue[.]|TissueFolds[.]|TissueContacts[.]|MuscleEnvelopes[.]|MusclePaths[.]|WeightedSkinning[.]|VolumeCorrection[.]|Standalone[.]ArmStudy)'
```
