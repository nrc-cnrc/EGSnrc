// Run with make check after building egs++. The circle shapes are header
// only and the spherical shell is built from its source, so an installed copy
// of the shape libraries cannot mask a regression.
#include "../../shapes/egs_circle/egs_circle.h"
#include "../../shapes/egs_circle_perpendicular/egs_circle_perpendicular.h"
#include "../../shapes/egs_spherical_shell/egs_spherical_shell.h"
#include <cmath>
#include <cstdio>
#include <memory>

// For points uniform in area (power 2) or volume (power 3) between radii ri
// and ro, the fraction u = (r^p - ri^p)/(ro^p - ri^p) is uniform on [0,1],
// so it has mean 1/2 and variance 1/12.
class FractionCheck {
public:
    FractionCheck(const char *Name, double Ri, double Ro, int Power) :
        name(Name), ri(Ri), ro(Ro), power(Power) {}
    bool add(double r) {
        double u = (std::pow(r,power) - std::pow(ri,power))/
                   (std::pow(ro,power) - std::pow(ri,power));
        if (!(u >= -1e-10 && u <= 1 + 1e-10)) {
            std::fprintf(stderr, "%s: radius %g outside [%g,%g]\n", name, r, ri, ro);
            return false;
        }
        ++n;
        sum += u;
        sum2 += u*u;
        return true;
    }
    bool passed() const {
        double mean = sum/n, var = sum2/n - mean*mean;
        // Standard errors of the mean and of the variance of a uniform variable.
        double mean_tol = 5*std::sqrt(1./12/n), var_tol = 5*std::sqrt(1./180/n);
        bool ok = std::fabs(mean - 0.5) < mean_tol && std::fabs(var - 1./12) < var_tol;
        std::printf("%-40s mean %.5f (0.5), variance %.5f (%.5f) %s\n",
                    name, mean, var, 1./12, ok ? "ok" : "FAILED");
        return ok;
    }
private:
    const char *name;
    double ri, ro;
    int power;
    long n = 0;
    double sum = 0, sum2 = 0;
};

static const int n = 250000;

template<class Shape>
static bool checkRing(const char *name, Shape &shape, double xo, double yo,
                      double ri, double ro, EGS_RandomGenerator *rng) {
    FractionCheck check(name, ri, ro, 2);
    for (int i=0; i<n; ++i) {
        EGS_Vector p = shape.getPoint(rng);
        if (p.z != 0 || !check.add(std::sqrt((p.x-xo)*(p.x-xo) + (p.y-yo)*(p.y-yo)))) {
            return false;
        }
    }
    return check.passed();
}

static bool checkShell(const char *name, EGS_SphericalShellShape &shape,
                       const EGS_Vector &xo, double ri, double ro, int zsign,
                       EGS_RandomGenerator *rng) {
    FractionCheck check(name, ri, ro, 3);
    for (int i=0; i<n; ++i) {
        EGS_Vector p = shape.getPoint(rng) - xo;
        if (zsign*p.z < 0) {
            std::fprintf(stderr, "%s: point with z = %g on the wrong side\n", name, p.z);
            return false;
        }
        if (!check.add(p.length())) {
            return false;
        }
    }
    return check.passed();
}

int main() {
    std::unique_ptr<EGS_RandomGenerator> rng(EGS_RandomGenerator::defaultRNG(7));
    int failures = 0;

    // Rings, full circles and a ring with the radii given in reverse order.
    const double rings[][4] = {{0,0,0,1}, {0,0,0.5,1}, {1,-2,0.9,1}, {0,0,3,0.2}};
    for (const auto &c : rings) {
        double ri = std::fmin(c[2], c[3]), ro = std::fmax(c[2], c[3]);
        EGS_CircleShape circle(c[0], c[1], c[3], c[2]);
        EGS_CirclePerpendicularShape perp(c[0], c[1], c[3], c[2]);
        double area = M_PI*(ro*ro - ri*ri);
        if (std::fabs(circle.area()/area - 1) > 1e-12 || std::fabs(perp.area()/area - 1) > 1e-12) {
            std::fprintf(stderr, "Wrong ring area for radii %g, %g\n", ri, ro);
            ++failures;
        }
        char name[64];
        std::snprintf(name, sizeof(name), "egs_circle %g < r < %g", ri, ro);
        failures += !checkRing(name, circle, c[0], c[1], ri, ro, rng.get());
        std::snprintf(name, sizeof(name), "egs_circle_perpendicular %g < r < %g", ri, ro);
        failures += !checkRing(name, perp, c[0], c[1], ri, ro, rng.get());
    }

    // Spherical shells, including the hemisphere and cone truncations.
    EGS_Vector xo(1,2,3);
    const double half_angle = 35*M_PI/180;
    struct {
        double ri, ro;
        int hemisphere;
        double half_angle;
        int zsign;
    } shells[] = {
        {0, 1, 0, 0, 0}, {0.5, 1, 0, 0, 0}, {0.9, 1, 0, 0, 0}, {0.5, 1, 1, 0, 1},
        {0.5, 1, -1, 0, -1}, {0.3, 2, 0, half_angle, 1}, {0.3, 2, 0, -half_angle, -1}
    };
    for (const auto &s : shells) {
        EGS_SphericalShellShape shell(s.ri, s.ro, s.hemisphere, s.half_angle, xo);
        char name[64];
        std::snprintf(name, sizeof(name), "egs_spherical_shell %g < r < %g (%d, %g)",
                      s.ri, s.ro, s.hemisphere, s.half_angle);
        failures += !checkShell(name, shell, xo, s.ri, s.ro, s.zsign, rng.get());
    }

    if (failures) {
        std::fprintf(stderr, "%d sampling check(s) failed\n", failures);
        return 1;
    }
    std::printf("All ring and shell sampling checks passed\n");
    return 0;
}
