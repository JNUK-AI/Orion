# Right leg study

Start with the knee selected. Hold **D** to flex it. Watch the quadriceps lengthen and the hamstrings shorten. Press **E** to see the gold patella move over the knee. Release **E** and press it again to see the same pose through the skin. Select **6** and hold **W** to inspect the toes.

## Run the study

Install the [Orion dependencies](../../README.md#dependencies). Run these commands from the repository root.

```sh
cmake --preset release -B build/leg -DORION_EXTENSION="$PWD/projects/LegStudy/Study.cpp"
cmake --build build/leg --target player
"$PWD/build/leg/player" --msaa 4 "$PWD/projects/LegStudy/LegStudy.world"
```

Keep the `LegStudy` asset directory beside the player. CMake copies it at configuration. The player starts the study only for a visible root camera with the `LegStudy` behaviour.

## Check real-time motion

On an OpenGL 4.3 device, the renderer uses compute shaders for skinning, muscle displacement, bone distance queries and smooth normals. Workers resolve crossings while the player displays the previous accepted pose. This adds one update of latency to a moving joint. The last request completes after key release. The camera can orbit the published pose while the workers run. OpenGL 3.3 and sessions without a compute device use the synchronous processor path.

Run the hardware regression from the repository root after the Release build.

```sh
cmake --build build/leg --target check-articulation
```

The test uses a hidden 1440 × 900 context, four samples per pixel and the muscle preset. It reverses the direction of each control every 16 fixed steps. It checks that the bone positions change on every measured frame. A fresh upload and a retained device stream must give identical resolved colours. The test checks throughput over at least 10 s for each axis, the slowest group of 60 consecutive frames and the 95th percentile of frame times. It reports the longest frame separately. The normal headless suite checks the same controls without applying hardware timing limits to a software renderer.

## Pose and inspect

Press a number to select an axis. Hold **A** to decrease the angle or **D** to increase it. Hold **Shift** for a faster change. Release the keys to keep the pose.

| Key | Joint | Increase the angle to | Study range in degrees |
|---|---|---|---|
| 1 | Hip flexion | Lift the thigh forward | −15 to 100 |
| 2 | Hip abduction | Move the thigh out to the side | −15 to 45 |
| 3 | Hip rotation | Turn the thigh inwards | −35 to 40 |
| 4 | Knee | Bend the knee | 0 to 115 |
| 5 | Ankle | Lift the forefoot towards the shin | −40 to 22 |
| 6 | Toes | Lift all five toes | −45 to 70 at the big toe base |

Use **Q** and **E** to move between muscles, bones and skin. Use the arrow keys or drag with the right mouse button to orbit the leg. Hold **W** to zoom towards the selected joint. Hold **S** to zoom out. Press **7** to restore the initial pose, layers, opacities and camera.

### Inspect the layers

The muscle preset shows the bones, muscles and tendons at full opacity. It shows the fascia at 30 per cent opacity. The pale band on the outside of the thigh is the iliotibial tract. Press **Shift+4** to select it. Hold **D** to make it opaque or press **Shift+4** again to hide it. The muscle below it and the tendons in the lower leg stay visible.

| Shortcut | Layer | Geometry in this study |
|---|---|---|
| **Shift+1** | Bones | Pelvis to toe tips, including the patella |
| **Shift+2** | Superficial muscles | Outer hip, thigh, leg and foot groups |
| **Shift+3** | Tendons | Obturator internus, calcaneal and extensor digitorum longus tendons |
| **Shift+4** | Fascia | Iliotibial tract |
| **Shift+5** | Skin | Continuous outer surface |
| **Shift+6** | Deep muscles | Six short hip rotators, inner hip and thigh groups, and soleus |

Use a shortcut once to select the layer. Repeat it to switch the layer on or off. Hold **A** to reduce opacity or **D** to increase it. The panel shows the switch and opacity percentage separately. A layer at zero opacity is invisible even when its switch is on.

To see the muscles through the skin, start in the muscle preset. Press **Shift+5** twice and hold **A**. Press **4** without **Shift** to return to knee motion. The layers follow the same pose.

The bones and skin presets each show a single layer. **Q** and **E** restore the visibility switches for the chosen preset and keep the opacity of each layer. The [layer tests](LayerTests.cpp) check the controls, the posed geometry and the rendered thigh.

### Inspect the deep hip

1. Press **7** to reset. Select **3** and hold **W** to centre the hip.
2. Press **Shift+2** twice. This hides the superficial group, including gluteus maximus. Press **Shift+4** twice to hide the fascia.
3. Orbit to the back of the hip. The piriformis is above the two gemelli. The gold tendon of obturator internus passes between the superior and inferior gemellus. Quadratus femoris lies below them.
4. Select **Shift+1** and hold **A** to see through the pelvis. Look from the inner side to see the belly of obturator internus. Obturator externus lies on the other side of the obturator foramen. Select **Shift+6** to adjust the deep group. Use **Shift+3** to inspect the tendon separately.
5. Press **3** without **Shift**. Hold **A** or **D** to rotate the femur. The tendon bends around a guide at the lesser sciatic notch. If the femur would cross the pelvis or the solver cannot separate the tissue, the player keeps the last clear pose. The display shows **HIP CONTACT LIMIT**. Reverse the movement or adjust another hip angle.

The [hip binding](Hip.cpp) uses the distance to each bone to distribute the attachment weights. The femoral and pelvic surfaces constrain the shared muscle vertices before Orion calculates the normals. The [hip tests](HipTests.cpp) measure the hamstring origin and test actual triangles at neutral, at 39 degrees of flexion with 15 degrees of adduction and 22 degrees of internal rotation, and at a separate control pose.

## Anatomy and deformation

The [atlas](atlas/ATTRIBUTION.md) supplies the reference geometry in metres. The pelvis stays fixed. Orion composes the three hip rotations and the knee, ankle and toe hinges. The patella follows an arc at 64 per cent of the knee angle. Each phalanx turns about its own joint.

### Toe motion

Select **6**. Hold **A** to curl the toes towards the sole. Hold **D** to straighten and lift them. The panel shows the angle between the first metatarsal and the proximal phalanx of the big toe. Zero means that their axes align in the side view. The reference pose starts at about 21 degrees of extension.

The [toe base ranges](https://www.kenhub.com/en/library/anatomy/metatarsophalangeal-mtp-joints) apply to each toe relative to its own metatarsal. The study projects the principal axes of the atlas meshes onto the sagittal plane. The five resting angles from the big toe to the little toe are 21.2, 17.0, 18.1, 11.4 and 12.6 degrees. Orion subtracts each resting angle from both limits before it constrains the hinge.

The [joints between phalanges](https://www.kenhub.com/en/library/anatomy/interphalangeal-joints-of-the-foot) permit more curl than lift. The study uses the atlas pose as the straight reference for these small hinges. The table gives the study limits and the smaller motions used in the coordinated pose. All values are in degrees. Negative values indicate flexion.

| Joint | Hinge limits | Full curl | Full lift |
|---|---|---|---|
| Big toe base | −45 to 70 | −45 | 70 |
| Big toe tip | −80 to 0 | −42 | 0 |
| Other toe bases | −40 to 40 | −40 | 40 |
| Other middle joints | −35 to 0 | −29 | 0 |
| Other tips | −60 to 10 | −20 | 5 |

The small toes start to lift early. During flexion the base leads and the tip curls progressively. The coupling is an illustrative motion for one control. Skin weights follow the bones along each toe and blend across the webbing.

### Muscle response

The right panel shows four representative paths. Each length is the sum of the distances between the current attachment and guide points in millimetres. The radius is a percentage of its neutral value. A shorter path increases the radius. Amber indicates a radius above the neutral value.

Orion estimates the relative radius as the square root of the neutral length divided by the current length. The model assumes constant volume for a cylinder. The study blends this response across each segment and reduces it near the attachments. Muscle and skin vertices use the same field. The outer surface uses dual quaternion skinning. The [regression tests](StudyTests.cpp) check the mesh edges and the response of both layers.

The joint limits, attachment sites and tissue response are approximations for graphics. The solver first tries a 0.5 mm gap. If the triangles still cross, it restores the attachment positions and tries a 1 mm gap. A remaining crossing prevents the pose change. These checks apply to the sampled surfaces and poses. The study has no ground constraint, walking cycle or clinical force model.
