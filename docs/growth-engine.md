# Crystal growth and inspection

## December revision

A standalone Lua preset selects a validated law, color and spin for each package.
A mismatched material is an error. The C law owns the numerical speeds. They are
provisional gameplay parameters. The TOML sketches are design references.

The simulation retains 98 samples on a closed surface with 288 edges and
192 triangles. Samples are quadrature points. A numerical index can move to
a different part of a convex surface after remeshing. Do not use it as a
persistent material label in Flower.

### Geometry

During nucleation, ray intersections with moving material planes and the
spherical cap determine the radius. Two distinct supports at equal distance
occupy both slots of the nearest-pair calculation. A fixed ordering of family
and normal components selects a normal for exact ties. The permutation test
compares the whole sequence with reversed storage and checks the two distances
against a separately sorted list.

For Halite, Quartz and Pyrite, the sampler clips each moving support plane
against all the others in material coordinates. When the sphere no longer cuts
the resulting solid, coincident corners are shared and each polygon is
triangulated within its own plane. Bisection splits both incident triangles of
each selected long edge until all 98 samples have been assigned. Radii are
then evaluated by the same growth law. A still-active spherical cap, unresolved
sliver or over-budget arrangement retains radial sampling. The exact polyhedral
tests apply to the fully faceted cases. Early curved regions remain approximate.

Bismuth uses a separate quadrature on the same closed triangular surface type.
It follows the two basal planes and their changing lateral extent. For each
azimuth, the other supports bound the width of the face. Six sectors resolve
three alternating short and long radial spans. Three annular cells on each cap
integrate a deposition rate increasing from center to rim. Unreleased advance
is measured along the basal normal. A new layer costs 0.08 units and residual
credit is released after at most 48 steps. The same incidence and sample rays
also run with hopper kinetics off. Six azimuths give coarse side faces, and the
three-cell sampling limits how many simultaneous ledges can be resolved.
No measured A7 bond energies or atomic structure are inferred.

Old Bismuth checkpoints refer to a different set of cells. The revised Android
app leaves the old file intact and starts a new Bismuth history in
`crystal-basal.state`. The other three materials keep their original state path.

### Viewer

HOLD SCALE stops spin and backs the camera out to at least 1.7 times the
current fit distance. The camera then stays there while the specimen grows.
Drag, pinch and the zoom buttons still work. The existing clearance limit
moves the eye if the crystal eventually reaches it. AUTO FIT or FIT resumes
tracking the growing specimen. SPIN remains independent. The numeric camera
distance and the growth step are shown on screen.

Quartz also has a MIRROR button. The sign shows the current hand. Pause and
hold the scale to compare the two at the same time and viewing angle. The
button changes the sign in the growth law, reflects sample directions in the
material frame, reverses winding and resamples the supporting planes. The
next step uses that hand. SEED retains the choice. Switching hands clears the
old comparison outline so that it never describes the opposite hand.

The Android checkpoint now appends an optional CRYSTAL_VIEW_1 record to
the growth data before the atomic rename. A relaunch restores the camera,
spin, automatic fit, edge and display settings, with distance bounded for
the new viewport. Old files without that record use the initial framing.
The paused flag and Quartz hand remain part of the specimen. Touch contacts
do not survive a restart. The first frame after a focus or pause transition
discards the previous frame's elapsed time.

The orange contour is a previous surface under the current rotation and
projection. The first comparison uses the launch or restored surface. As the
crystal grows the interval increases to keep the size change legible while
automatic fit backs away. Clipping candidate edges against the projected
earlier faces removes internal rims, especially on Bismuth. The viewer keeps
two bounded snapshots and rebuilds history after restoring a checkpoint.
SPIN is independent of PAUSE.
FIT frames the current specimen. SEED restarts at the launch framing and
preserves pause. Buttons activate on an uninterrupted press and release.
A pinch, cancellation or loss of focus disarms them. FACETS filters internal
subdivision lines. ALL EDGES exposes the sampling network. The line batch is
flushed before restoring width and depth state. Near and far clip planes track
camera clearance and specimen size. A slope-dependent fill offset prevents
oblique faces erasing portions of the two-pixel lines.

### Verification

The GLES test also renders step 150, saves and restores a paused crystal,
then grows it another 50 steps. The screen must show at least 30 percent
more foreground area without changing the camera distance, yaw or pitch.
Repeating the first frame must fail that comparison. For Quartz it clips
viewing rays against each hand’s 18 analytical planes and uses only the
pixels where their predictions differ, away from rasterized edges. A
repeated positive-hand frame must fail the negative-hand comparison.

The [paired workflow](../ci/producer-integration.md) builds four version 18
test APKs per phone with the registered public test fixture. It checks
the native payloads, Android producer test receipts and each A1/C67 pair
before the API 34 touch replay of the ARM64 set.
ICK compiles the policy kernel, including its assignment syntax. The
application is still built by the recorded NDK recipe. An emulator replay
can exercise launch, zoom, fixed-scale growth and relaunch. It cannot
establish physical A1 or C67 behavior, compatible replacement of an installed
APK, or deployment of the separate production service.

The [host runner](../tests/run-host.ysh) checks the NDK and dependency pins.
The [workflow](../.github/workflows/build-miro-apks.yml) runs the source tests
separately from the registered Android producer. The tests exercise

- [material surfaces](../tests/material_surface.c) using independently computed
  Quartz radii and areas of signed Halite and Pyrite faces
- [ridge coverage](../tests/growth_render.c) under normal redistribution and an
  ideal control, including gaps and overlapping segments
- [terraces](../tests/hopper.c) using connected planar patches, boundary cycles,
  nesting, time, reload and controls
- [support order](../tests/supports.c), [Lua choices](../tests/preset.c) and
  [viewer behavior](../tests/viewer.c) including camera projection, input and
  drawing calls. The restart test for each material holds the camera fixed,
  saves at step 150, reloads paused, then resumes through step 200. It checks
  the whole simulation against uninterrupted growth, along with a projected
  extent and volume increase. Quartz also changes hand during the pause.
- [offscreen GLES 2](../tests/gles.c) with the pinned drawing routines and
  the application frame function. This Linux component test needs Mesa EGL,
  GLES and software rasterization. At step 200 it checks 99 projections on
  each Halite ridge and all three hidden midpoints in both wireframe modes.
  It compares the orange outline with a separate solid render of step 150
  on all four materials, within two pixels on each axis. At Halite steps 150
  and 200 it predicts RGB values for two interior points on each of three
  faces at three rotations. A deliberate upload of averaged ridge normals
  must break this check, and restoring the flat normals must repair it.
  The offscreen test skips the HUD,
  Android lifecycle and touch backend.

The new counterexamples are tracked in ai-ci
[#494](https://github.com/isomorphisms/ai-ci/issues/494),
[#496](https://github.com/isomorphisms/ai-ci/issues/496) and
[#500](https://github.com/isomorphisms/ai-ci/issues/500).
An application test run is separate from independent acceptance. The earlier
signed APKs contain the October implementation. No new package, installation,
Android execution or physical C67 acceptance follows from these changes.

---

# October 2026 record (historical source and package evidence)

The following sections describe the earlier implementation as it was then.
The December section above supersedes its sampling, input and test descriptions.

# Executable crystal growth candidate

This replaces the application’s static material generators with one native C
front and one 98-node, 192-triangle sampling complex. The old template builders
remain regression fixtures. They are not called by the application growth path.

The state separates material law/frame, evolving time, sample directions,
embedded positions, incidence, and hopper/terrace memory. The renderer receives a
validated float conversion and never owns simulation state. Identical law, seed
identity and step sequence reproduce identical state. The seed identity is
retained for replay; this first seed is spherical and does not use randomness.

## Constitutive model

The provisional speeds in the existing material TOML files supply the three
family speeds in `growth_default_law`. These are configuration values, not
experimental kinetics or an atomic lattice. The C configuration is currently
the executable input; a TOML loader is not claimed.

Each material defines a symmetry orbit of unit plane normals in its own frame.
At time t each plane’s offset is seed_radius + speed × t. A baseline spherical
front bounds directions not yet captured by a material plane. The radius along
a world direction is the minimum positive intersection with those moving
planes and the baseline sphere. At time zero every node samples the same small
sphere. Slower planes progressively replace that sphere, so shape ratios change
with time. This is a finite-support crystalline-front collocation model, not a
triangular-mesh discretization of a general anisotropic curvature PDE.

The active supporting plane supplies the analytic surface normal and normal
speed; its normal is transformed from the material frame to world coordinates.
Ray directions transform in the opposite direction before intersection. Mesh
triangle normals are independently computed and validated for rendering. They
approximate the analytic front between samples and are not averaged across
rendered triangles.

Halite has full signed cubic {100}, {111} and {110} orbits. Pyrite uses the 12
signed cyclic {210} directions, not all 24 signed permutations, alongside {100}
and {111}. Quartz uses proper D3 orbits, competing prism/rhombohedral speeds and
a signed phase; opposite phases are mirror related. Bismuth uses centrosymmetric
trigonal orbits as a coarse A7-inspired anisotropy. These chosen normal slopes
are mesoscopic approximations, not calibrated Miller-to-Cartesian kinetics.

Bismuth’s configurable hopper mode slows face centers relative to edges.
Unreleased advance is stored per node until a material-normal terrace level
with spacing 0.08 is reached, or 48 steps of ledge retention expire. This is
retained simulation state, including in checkpoints. Hopper-off uses the same
engine without that kinetic rule. Physical appearance and usefulness of this
coarse terrace sampling remain unverified.

## Fixed-budget remeshing and rejection

Every step advances time by a bounded finite increment, redistributes directions
in the tangent plane, resamples the moving front, and validates transactionally.
Tangential Laplacian relaxation regulates local chord lengths and angles;
nearby competing-plane bisectors attract samples toward facet boundaries. Once
per 64 steps, a legal diagonal flip may improve the worst local spherical
triangle quality. No operation adds or removes nodes.

The validator checks finite coordinates, positive radii, normalized normals,
positive oriented triangles, exactly two opposite incidences per edge, one
cyclic link per vertex, Euler characteristic 2 and total spherical area 4π.
For this radial genus-zero representation, positive faces and total degree one
exclude overlapping triangle interiors: a regular ray has one positive
preimage. This proof relies on the radial representation and must not be
reused as a general nonradial triangle-intersection algorithm. Invalid proposed
remeshing is discarded while the front can advance on its preceding valid net;
invalid front evolution is rejected without modifying the caller’s state.

## Application and package boundary

The application updates dynamic vertex/normal buffers, displays growth time,
step count and volume, and provides pause, seed restart, orbit, zoom, fit and
occluded/x-ray edge modes. Coplanar internal subdivisions are excluded from
boundary drawing. User zoom disables automatic fit until FIT is selected.
Far clipping expands with the model. The existing GLES 100/desktop GLSL 330
lighting candidate is retained from the facet-lighting branch as source work;
it has not acquired physical GPU acceptance.

Checkpoint encoding round-trips simulation state, including remeshing and ledge
memory. Android pause/save/focus callbacks write an atomic checkpoint in the
application’s observed private directory and preserve raylib’s prior callback.
No lifecycle callback or displayed frame has been exercised on a physical C67.

The native recipe now declares ARM64 and all four material variants. The package
recipe derives ABI from its native receipt, uses the canonical Android-NDK
packager and produces the requested individual C67 filenames. Existing package
IDs and signer selection rules remain intact. All four ARM64 native variants
have now linked at commit `e745edd98f5b8c854fbba4c72bb0a0a699aa50b5`.
These are native candidates; no signed APK has been produced.

## Executed qualification and remaining obligations

Pinned NDK r27c compiler and linker hashes were checked before host execution.
`tests/run-host.ysh` ran through Grease at the exact current source gitlink
5651cf97a1b5042f24f14112a7ade9a1518eb0bc and a local Flexible Pipes envelope.
The inherited Flexible Pipes Python runner remains migration debt; no new
Python program was added. Early system-compiler exploratory runs are excluded
from maintained qualification. Host results and actual shape metrics are under
`evidence/growth-c67/`.

The suite executes 10,000 steps per material, replay, pause/checkpoint round
trips, invalid-input and incidence mutations, symmetry, orientation-frame
covariance, quartz mirror equivalence, family-weight competition, Halite cube
dominance and retained bismuth terrace state. Three compiled implementation
mutants erase speeds, handedness or diploidal distinction; each fails its named
independent expectation. The render adapter’s cube has 48 segments along its
12 boundaries, rather than 288 visible sampling edges. The host suite passed
again on October 21. The growth and rendering-adapter translation units are
unchanged from that run; application diagnostics subsequently received a larger
snapshot buffer and an additional ARM64 format check.

`evidence/growth-c67/native-20261021/` records a clean, exact-commit ARM64
compile/link/strip of all four variants through Flexible Pipes. Each stripped
library is 1,178,352 bytes. The retained AI-CI verifier source at
`5c80279dfcee565f4e999d2b1f97feb966b8efd3` reproduced its required executable
hash before the unchanged native recipe ran. Its own contract/signing cases
passed; this reproduces a candidate verifier and does not independently accept
Crystal's mathematics or authorize the shared producer.

Consumer ELF inspection checks the recorded library hashes, ELF64/AArch64,
exported NativeActivity entry point, non-executable stack, Android platform-only
dependencies, and absence of TEXTREL/RPATH/RUNPATH. This does not exercise GLES
or the Android lifecycle. The native build retains an upstream Lua `tmpnam`
deprecation warning. Native hashes and source hashes are in the evidence
directory; they are not APK hashes.

Wireframe-only occlusion now submits a surface depth pass with color writes
disabled. Previously that mode had no surface depth and could show rear edges
despite selecting occlusion. Device diagnostics now report actual growth time,
step count, volume and pause status, and report rejected geometry as failure.
Neither this depth-pass repair nor shader appearance has displayed-device
acceptance.

At the native-only checkpoint, independent AI-CI mathematical/producer acceptance
was PENDING. The FP Android registry then listed only Wegert, and its
producer required an ICK object and paired recipe that Crystal lacked. No dummy object, new operation
authority or policy exception was supplied. That checkpoint listed three
existing Crystal test identities. Installed C67 package
and certificate compatibility has not been observed. The earlier original-key
recovery obligation remains unresolved. No APK was signed, delivered, installed
or physically accepted at that checkpoint. This host evidence did not qualify
the application for merge.
The exact-commit GitHub run on October 21 failed before compilation with
`BLOCKED: registered Android operation is not deployed`:
https://github.com/isomorphismes/crystal/actions/runs/39597755932/job/119214209536.
The retained registered-operation work also requires qualified predecessor
decisions; the local native pipeline grants none of that authority. The
maintained Kitchen/producer route and installed C67
update identity remain completion obligations.

## Signing preparation correction

The stable public test-signing route is identifiable in Mostow's maintained
packaging workflow. It selects the publicly committed Wegert test keystore at
`89dcfb840cec1a66ee04c7f7404954cbd6c09839`. The declared certificate is the
same `de9b1d47…e92ff9` test identity already registered centrally for Halite,
Quartz and Bismuth. Calling this a missing private signer was too strong.
The human explicitly authorized retrieval/use for all four materials, including
Pyrite's registration, on October 21. The retrieved 2788-byte keystore matches
Git blob `7dc3fd0f38608bfcfe8e6942c8b2d183557b6396`; keytool observed exactly
the centrally registered certificate. No new key or installed signer migration
was performed.

[isomorphisms/ai-ci PR #314, “Propose Crystal Pyrite's shared public test signing identity”](https://github.com/isomorphisms/ai-ci/pull/314)
added the matching test-only Pyrite row and was merged as
`a9866eaef44f4a2f94e05da517783f136924335d`. Its fourteen registry cases passed
both locally and in exact-head hosted AI-CI with qualified ICK, including
wrong-signer and unregistered-release cases. This registration does not grant
production release, signer migration or physical acceptance.

Before packaging, the consumer now checks all four linked payload hashes and
unique receipt rows, validates Android's versionCode range, and refuses missing
signing input before creating output. Nine rejection/preservation cases pass
under Grease through Flexible Pipes. SDK35/API34 archive hashes were verified
and the real aapt2 runs. Source receipts reject an unknown native source commit.

## Signed ARM64 test candidates

Four standalone versionCode 17 APKs have now been packaged through Flexible
Pipes and the canonical direct android-NDK packager. The native payloads remain
exactly those built at `e745edd98f5b8c854fbba4c72bb0a0a699aa50b5`; the package
recipe is from `8c0299abc16106aa6fd9ea61e96b006650d26bff`. Every packaging
receipt records the native source revision. See `evidence/growth-c67/package-20261021`.

The unchanged approved AI-CI package checker at
`a9866eaef44f4a2f94e05da517783f136924335d` passed all four finished APKs:
canonical package/version/NativeActivity, registered test signer, exact ARM64
ABI, no DEX and matching packager receipt/digest. Extracted native payloads also
match the native build receipts and all four APKs pass zipalign. AI-CI's inherited
`cc` process interface used a narrow pinned NDK compiler/linker adapter; system
cc was not selected. These were local checker executions, not hosted Crystal
acceptance or proof of producer isolation.

Registered isolated-producer and independent mathematical acceptance remain
open. Cat Food's retained authenticated consumer cannot deliver while its
approved producer runtime is unavailable. C67 installed package/certificate
compatibility, installation, GPU rendering and interaction are unobserved.
These APKs are signed test candidates, not accepted releases. No application
merge or issue closure follows from package inspection.

Owners remain Crystal issues 2, 8 and 9. External sources in the separate
geometry-source PR were reviewed as references; none was imported into this
engine or relabeled as licensed runtime code.

## Findings for Flower

Fixed node identity, incidence and embedding can remain separate. An edge flip
preserves node count and sphere topology but changes adjacency and therefore
hop neighborhoods. Flower must decide separately whether that change is legal
for intrinsic/material neighborhoods; stable node IDs alone do not preserve
hop distance. Radial positivity is Crystal-specific and cannot validate
Flower’s open, ruffled or overhanging sheets. A useful common regression changes
embedding with incidence fixed, then changes a legal diagonal with geometry
fixed, checking intrinsic adjacency separately. Flower issue 2 owns that
downstream assessment; no Flower refactor follows merely from this candidate.
