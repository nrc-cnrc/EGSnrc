// Run with make check after building egs++. Build the ellipse shape from its
// source so an installed copy of the library cannot mask a regression.
#include "../../shapes/egs_ellipse/egs_ellipse.h"
#include "egs_input.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

extern "C" EGS_ELLIPSE_EXPORT EGS_BaseShape *createShape(EGS_Input *, EGS_ObjectFactory *);

int main() {
    const double pi = std::acos(-1.);
    int failures = 0;

    // The area must be pi*a*b, both for the class and for the input block.
    const double half_axes[][2] = {{1,1}, {2,3}, {0.5,4}};
    for (const auto &h : half_axes) {
        EGS_EllipseShape direct(0, 0, h[0], h[1]);
        char text[256];
        std::snprintf(text, sizeof(text), ":start shape:\nlibrary = egs_ellipse\n"
                      "halfaxis = %g %g\n:stop shape:\n", h[0], h[1]);
        std::string content(text);
        EGS_Input input;
        if (input.setContentFromString(content)) {
            std::fprintf(stderr, "Could not parse the ellipse input\n");
            return 1;
        }
        std::unique_ptr<EGS_Input> block(input.takeInputItem("shape"));
        std::unique_ptr<EGS_BaseShape> parsed(createShape(block.get(), nullptr));
        if (!parsed) {
            std::fprintf(stderr, "createShape failed for halfaxis = %g %g\n", h[0], h[1]);
            return 1;
        }
        double expected = pi*h[0]*h[1];
        for (double area : {direct.area(), parsed->area()}) {
            if (std::fabs(area/expected - 1) > 1e-12) {
                std::fprintf(stderr, "halfaxis %g %g: area %g, expected %g\n",
                             h[0], h[1], area, expected);
                ++failures;
            }
        }
    }

    // The direction weight of a point source on the axis of a circular
    // ellipse, averaged over the shape, is the solid angle of the disk.
    const double radius = 2, distance = 5;
    EGS_EllipseShape disk(0, 0, radius, radius);
    std::unique_ptr<EGS_RandomGenerator> rng(EGS_RandomGenerator::defaultRNG(7));
    const int n = 1000000;
    double sum = 0, sum2 = 0;
    for (int i=0; i<n; ++i) {
        EGS_Vector u;
        EGS_Float wt;
        disk.getPointSourceDirection(EGS_Vector(0,0,-distance), rng.get(), u, wt);
        sum += wt;
        sum2 += wt*wt;
    }
    double mean = sum/n, sigma = std::sqrt((sum2/n - mean*mean)/(n-1));
    double omega = 2*pi*(1 - distance/std::sqrt(distance*distance + radius*radius));
    if (std::fabs(mean - omega) > 5*sigma) {
        std::fprintf(stderr, "Mean direction weight %g +/- %g, expected solid angle %g\n",
                     mean, sigma, omega);
        ++failures;
    }

    if (failures) {
        std::fprintf(stderr, "%d ellipse check(s) failed\n", failures);
        return 1;
    }
    std::printf("All ellipse checks passed\n");
    return 0;
}
