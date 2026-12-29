# Crystal CPU regression probes

Both probes returned exit code **1** at [isomorphismes/crystal PR #7, “Implement shared crystal growth and C67 native application candidate”](https://github.com/isomorphismes/crystal/pull/7). Each writes the observations before returning failure. A crash, compiler error or assertion abort is a different result.

## Inputs

- Set `CPP` to the absolute path of [app/src/main/cpp at the reviewed head](https://github.com/isomorphismes/crystal/tree/bb03180350138bde39c6cd9bfd8a8d9707644946/app/src/main/cpp). The eight required files are listed in `crystal.sha256`.
- Set `RAY` to the directory containing the pinned [raylib.h](https://github.com/raysan5/raylib/blob/dbc56a87da87d973a9c5baa4e7438a9d20121d28/src/raylib.h) and [raymath.h](https://github.com/raysan5/raylib/blob/dbc56a87da87d973a9c5baa4e7438a9d20121d28/src/raymath.h). Both checksums are in `raylib.sha256`.
- Use `REVIEW` for the absolute path containing this Makefile. With these three variables set, verify the inputs using `(cd "$CPP" && sha256sum -c "$REVIEW/crystal.sha256")` and `(cd "$RAY" && sha256sum -c "$REVIEW/raylib.sha256")`.
- Build with `make -B -C "$REVIEW" CPP="$CPP" RAY="$RAY"`. Run `"$REVIEW/bismuth"` and `"$REVIEW/halite"` separately. The two TSV files record the observed output on Linux x86-64, GCC 14.2, C99, optimization level 2, static inline raymath. No NDK, APK, GLES or device behavior was exercised.

## What fails

**Bismuth.** At t = 0.04 along the negative x axis, two planes tie. Sorting all positive intersections, including the spherical cap, retains both. The production function replaces the second copy of the minimum with a farther plane. Reversing plane order changes that incorrect value. The probe includes the application translation unit to call its internal function directly. The last line reports the radius of node 12 after two ordinary simulation steps.

**Halite.** The control reproduces the render test with redistribution disabled. The application uses 0.002. Both runs use seed 1 and 0.02-second steps. A cube boundary segment should follow the intersection of two faces. For each segment the probe checks whether both endpoints lie on the same pair of signed cube faces. It reports the test's absolute tolerance of 0.00001 and a more generous diagnostic tolerance of 5% of the half-width. The latter is a sensitivity check chosen for this review. A segment count by itself cannot tell whether a boundary lies in the right place. The probe tests geometry before projection and occlusion.
