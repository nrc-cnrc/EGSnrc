// Run with make check after building egs++. Test the layer implementation
// directly so an installed copy of the shape cannot mask a regression.
#include "../../shapes/egs_conical_shell/egs_conical_shell.h"
#include "egs_functions.h"
#include "egs_input.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

extern "C" EGS_CONICAL_SHELL_EXPORT EGS_BaseShape *createShape(EGS_Input *, EGS_ObjectFactory *);

static bool checkShape(const std::string &layers, bool expect_shape) {
    std::string text = ":start shape:\nlibrary = egs_conical_shell\n" + layers + ":stop shape:\n";
    EGS_Input input;
    if (input.setContentFromString(text)) {
        return false;
    }
    std::unique_ptr<EGS_Input> block(input.takeInputItem("shape"));
    if (!block) {
        return false;
    }
    std::unique_ptr<EGS_BaseShape> shape(createShape(block.get(), nullptr));
    if (!expect_shape || !shape) {
        return bool(shape) == expect_shape;
    }
    // The two valid layers each have unit thickness. Check that the
    // second, which inherits its top radii, actually contributes points.
    std::unique_ptr<EGS_RandomGenerator> rng(EGS_RandomGenerator::defaultRNG(7));
    bool lower = false, upper = false;
    for (int i=0; i<100; ++i) {
        double z = shape->getPoint(rng.get()).z;
        lower |= z >= 0 && z < 1;
        upper |= z >= 1 && z <= 2;
    }
    return lower && upper;
}

static int fatal_errors = 0;

static void countFatal(const char *, ...) {
    ++fatal_errors;
}

static bool checkLayers(EGS_RandomGenerator *rng) {
    const std::string skipped = ":start layer:\ntop radii = 1\nbottom radii = 1\n:stop layer:\n";
    const std::string inherit = ":start layer:\nthickness = 1\nbottom radii = 2\n:stop layer:\n";
    const std::string first = ":start layer:\nthickness = 1\ntop radii = 1\nbottom radii = 1\n:stop layer:\n";
    if (!checkShape("", false) || !checkShape(skipped + inherit, false) ||
            !checkShape(skipped + first + inherit, true)) {
        std::fprintf(stderr, "Unexpected result constructing a conical shell stack\n");
        return false;
    }

    // Direct callers can also construct an empty stack without parsing input.
    EGS_ConicalShellStackShape stack(EGS_Vector(0,0,0));
    EGS_InfoFunction previous = egsSetInfoFunction(Fatal, countFatal);
    stack.addLayer(1, 0, 1);
    stack.getPoint(rng);
    egsSetInfoFunction(Fatal, previous);
    if (fatal_errors != 2 || stack.hasLayers()) {
        std::fprintf(stderr, "Empty stack accepted inherited radii or sampling\n");
        return false;
    }
    return true;
}

int main() {
    std::unique_ptr<EGS_RandomGenerator> rng(EGS_RandomGenerator::defaultRNG(7));
    if (!checkLayers(rng.get())) {
        return 1;
    }
    // Inner and outer radii at z = 0 and z = 1.
    const double cases[][4] = {
        {0,1,0,1}, {.8,1,.8,1}, {0,1,0,.2}, {0,.2,0,1},
        {.3,.4,.7,.8}, {.3,.4,.7,.75}, {.7,.75,.3,.4}, {0,0,0,1}
    };
    int failures = 0;
    const int n = 250000;
    for (const auto &d : cases) {
        CSSSLayer layer(1, d[0], d[1], d[2], d[3], 0);
        double area = 0, moment = 0, sum_z = 0, sum_fraction = 0, sum_fraction2 = 0;
        for (int i=0; i<n; ++i) {
            // Independent midpoint quadrature for the volume and mean z.
            double z = (i+0.5)/n;
            double inner = (1-z)*d[0] + z*d[2];
            double outer = (1-z)*d[1] + z*d[3];
            area += outer*outer - inner*inner;
            moment += z*(outer*outer - inner*inner);

            // Given z, the fraction of annular area inside the sampled
            // radius should be uniform on [0,1].
            EGS_Vector p = layer.getPoint(rng.get());
            z = p.z;
            inner = (1-z)*d[0] + z*d[2];
            outer = (1-z)*d[1] + z*d[3];
            double u = (p.x*p.x+p.y*p.y-inner*inner)/(outer*outer-inner*inner);
            if (!(u >= -1e-5 && u <= 1.00001 && z >= 0 && z <= 1)) {
                std::fprintf(stderr, "Point outside layer at z=%g, area fraction=%g\n", z, u);
                return 1;
            }
            sum_z += z;
            sum_fraction += u;
            sum_fraction2 += u*u;
        }
        double volume_error = layer.volume/(std::acos(-1.)*area/n)-1;
        double z_error = sum_z/n - moment/area;
        double mean = sum_fraction/n;
        double radial_error = mean - 0.5;
        double variance_error = sum_fraction2/n - mean*mean - 1./12;
        // The fixed-seed mean tolerances allow four standard errors
        // even for a variable bounded only by 0 and 1. For a uniform
        // fraction the variance has standard error about sqrt(1/(180*n)).
        if (!(std::fabs(volume_error) < 1e-5 && std::fabs(z_error) < .004 &&
                std::fabs(radial_error) < .004 && std::fabs(variance_error) < .001)) {
            std::fprintf(stderr, "(%g,%g) to (%g,%g): relative volume error %g, "
                         "mean z error %g, area fraction mean error %g, variance error %g\n",
                         d[0], d[1], d[2], d[3], volume_error, z_error, radial_error,
                         variance_error);
            ++failures;
        }
    }
    return failures ? 1 : 0;
}
