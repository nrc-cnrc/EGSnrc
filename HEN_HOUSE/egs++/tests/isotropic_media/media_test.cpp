// Run with make check after building egs++. The isotropic source is built
// from its source so an installed copy of the library cannot mask a
// regression. The geometry and the shape are loaded from the egs++ libraries.
#include "../../sources/egs_isotropic_source/egs_isotropic_source.h"
#include "egs_base_geometry.h"
#include "egs_input.h"
#include <cstdio>
#include <memory>
#include <string>

// Three slabs along z: region 0 (-1 < z < 0) is M0, region 1 (0 < z < 1) is
// M1 and region 2 (1 < z < 2) is M2. Particles start uniformly in a box that
// covers all three slabs.
static const char *geometry_text =
    ":start geometry definition:\n"
    "  :start geometry:\n"
    "    library = egs_planes\n"
    "    type = EGS_Zplanes\n"
    "    name = slabs\n"
    "    positions = -1 0 1 2\n"
    "    :start media input:\n"
    "      media = M0 M1 M2\n"
    "      set medium = 1 1\n"
    "      set medium = 2 2\n"
    "    :stop media input:\n"
    "  :stop geometry:\n"
    "  simulation geometry = slabs\n"
    ":stop geometry definition:\n";

static const char *source_head =
    ":start source:\n"
    "  library = egs_isotropic_source\n"
    "  name = src\n"
    "  charge = 0\n"
    "  geometry = slabs\n"
    "  :start shape:\n"
    "    library = egs_box_shape\n"
    "    box size = 1 1 3\n"
    "    :start transformation:\n"
    "      translation = 0 0 0.5\n"
    "    :stop transformation:\n"
    "  :stop shape:\n"
    "  :start spectrum:\n"
    "    type = monoenergetic\n"
    "    energy = 1\n"
    "  :stop spectrum:\n";

// Count the source particles that start in each slab.
static bool countRegions(const std::string &selection, EGS_BaseGeometry *geom,
                         int counts[3]) {
    std::string text = std::string(source_head) + selection + ":stop source:\n";
    EGS_Input input;
    if (input.setContentFromString(text)) {
        std::fprintf(stderr, "Could not parse the source input\n");
        return false;
    }
    std::unique_ptr<EGS_Input> block(input.takeInputItem("source"));
    std::unique_ptr<EGS_IsotropicSource> source(new EGS_IsotropicSource(block.get()));
    if (!source->isValid()) {
        std::fprintf(stderr, "Invalid isotropic source\n");
        return false;
    }
    std::unique_ptr<EGS_RandomGenerator> rng(EGS_RandomGenerator::defaultRNG(11));
    counts[0] = counts[1] = counts[2] = 0;
    for (int i=0; i<30000; ++i) {
        int q, latch;
        EGS_Float E, wt;
        EGS_Vector x, u;
        source->getNextParticle(rng.get(), q, latch, E, wt, x, u);
        int ireg = geom->isWhere(x);
        if (ireg < 0 || ireg > 2) {
            std::fprintf(stderr, "Particle outside the geometry at z = %g\n", x.z);
            return false;
        }
        ++counts[ireg];
    }
    return true;
}

static int checkCase(const char *name, const std::string &selection,
                     EGS_BaseGeometry *geom, const bool expected[3]) {
    int counts[3];
    if (!countRegions(selection, geom, counts)) {
        return 1;
    }
    bool ok = true;
    for (int j=0; j<3; ++j) {
        // Allowed slabs receive about 10000 particles each.
        ok = ok && (expected[j] ? counts[j] > 9000 : counts[j] == 0);
    }
    std::printf("%-44s M0 %5d  M1 %5d  M2 %5d  %s\n", name, counts[0], counts[1],
                counts[2], ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}

int main() {
    std::string gtext(geometry_text);
    EGS_Input ginput;
    if (ginput.setContentFromString(gtext)) {
        std::fprintf(stderr, "Could not parse the geometry input\n");
        return 1;
    }
    EGS_BaseGeometry *geom = EGS_BaseGeometry::createGeometry(&ginput);
    if (!geom || geom->regions() != 3) {
        std::fprintf(stderr, "Could not create the slab geometry\n");
        return 1;
    }
    // Hold a reference, as an application does, so that deleting a source
    // does not delete the geometry.
    geom->ref();

    int failures = 0;
    const bool all[3] = {true, true, true};
    const bool only1[3] = {false, true, false};
    const bool not1[3] = {true, false, true};
    const bool not12[3] = {true, false, false};
    failures += checkCase("no selection", "", geom, all);
    failures += checkCase("IncludeSelected M1",
                          "  medium selection = IncludeSelected\n  selected media = M1\n", geom, only1);
    failures += checkCase("ExcludeSelected M1",
                          "  medium selection = ExcludeSelected\n  selected media = M1\n", geom, not1);
    failures += checkCase("ExcludeSelected M1 M2",
                          "  medium selection = ExcludeSelected\n  selected media = M1 M2\n", geom, not12);
    // With a region selection the medium filter must still compare media.
    failures += checkCase("regions 0 1 2, ExcludeSelected M1",
                          "  region selection = IncludeSelected\n  selected regions = 0 1 2\n"
                          "  medium selection = ExcludeSelected\n  selected media = M1\n", geom, not1);

    if (failures) {
        std::fprintf(stderr, "%d medium selection check(s) failed\n", failures);
        return 1;
    }
    std::printf("All medium selection checks passed\n");
    return 0;
}
