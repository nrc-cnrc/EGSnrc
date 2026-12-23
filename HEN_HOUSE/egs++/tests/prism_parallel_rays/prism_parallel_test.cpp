/*
###############################################################################
#
#  EGSnrc egs++ test: rays parallel to the end planes of a closed prism
#
#  This file is part of EGSnrc.
#
#  EGSnrc is free software: you can redistribute it and/or modify it under
#  the terms of the GNU Affero General Public License as published by the
#  Free Software Foundation, either version 3 of the License, or (at your
#  option) any later version.
#
#  EGSnrc is distributed in the hope that it will be useful, but WITHOUT ANY
#  WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
#  FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for
#  more details.
#
#  You should have received a copy of the GNU Affero General Public License
#  along with EGSnrc. If not, see <http://www.gnu.org/licenses/>.
#
###############################################################################
*/

/*! \file prism_parallel_test.cpp
 *  \brief Check rays that are parallel to the end planes of a closed prism.
 *
 * For a particle inside a closed prism that moves parallel to its end planes,
 * EGS_PrismT::howfar used to say that it leaves at once, after a step of length
 * zero. A prism inside an envelope sent such a particle back and forth between
 * the prism and the envelope without end.
 *
 * Each case follows rays through a prism, alone or in an envelope, and through
 * a box with the same surface. The rays are parallel or nearly parallel to the
 * end planes, except in the last two cases, which are controls. A ray fails if
 *  - its path inside the prism is not the one inside the box,
 *  - it does not leave after a reasonable number of steps.
 *
 * Usage: prism_parallel_test [number of rays per case]
 * Exit status 0 if no ray fails.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace std;

static const char *media =
    ":start media input:\nmedia = WATER\n:stop media input:\n:stop geometry:\n";

// The prisms and the box fill -1 to 1 in x, -0.5 to 1.5 in y and -2 to 0.5 in z.
static const char *box =
    ":start geometry:\nname = box\nlibrary = egs_ndgeometry\ntype = EGS_XYZGeometry\n"
    "x-planes = -1 1\ny-planes = -0.5 1.5\nz-planes = -2 0.5\n";

static const char *envelope =
    ":start geometry:\nname = outside\nlibrary = egs_box\nbox size = 6\n"
    ":start media input:\nmedia = WATER\n:stop media input:\n:stop geometry:\n"
    ":start geometry:\nname = envelope\nlibrary = egs_genvelope\n"
    "base geometry = outside\ninscribed geometries = prism\n:stop geometry:\n";

static string prism(const string &type, const string &points, const string &closed) {
    return ":start geometry:\nname = prism\nlibrary = egs_prism\ntype = " + type +
           "\npoints = " + points + "\nclosed = " + closed + "\n" + media;
}

// The path inside the prism (or the box) of a ray that starts at x. Negative if
// the ray does not come to an end.
static double pathInside(EGS_BaseGeometry *g, EGS_BaseGeometry *inside, EGS_Vector x, const EGS_Vector &u) {
    double path = 0;
    int ireg = g->isWhere(x);
    if (ireg < 0) {
        EGS_Float t = veryFar;
        ireg = g->howfar(ireg, x, u, t);
        if (ireg < 0) {
            return 0;
        }
        x += u*t;
    }
    for (int k = 0; k < 100; k++) {
        EGS_Float t = veryFar;
        int inew = g->howfar(ireg, x, u, t);
        if (g == inside || inside->isInside(x + u*(0.5*t))) {
            path += t;
        }
        x += u*t;
        ireg = inew;
        if (ireg < 0) {
            return path;
        }
    }
    return -1;
}

// axis: the axis of the prism; tilt: the largest direction cosine along it
static bool run(const string &what, const string &spec, const string &name, int axis, double tilt, int nrays) {
    EGS_BaseGeometry::clearGeometries();
    EGS_Input input;
    string definition = ":start geometry definition:\n" + spec + box + media + envelope +
                        "simulation geometry = envelope\n:stop geometry definition:\n";
    input.setContentFromString(definition);
    EGS_BaseGeometry::createGeometry(&input);
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    EGS_BaseGeometry *p = EGS_BaseGeometry::getGeometry("prism");
    EGS_BaseGeometry *b = EGS_BaseGeometry::getGeometry("box");
    if (!g || !p || !b) {
        printf("FAIL %s: could not create the geometry\n", what.c_str());
        return false;
    }

    mt19937_64 rng(1);
    uniform_real_distribution<double> uniform(-1, 1);
    int hit = 0, wrong_path = 0, endless = 0;
    for (int i = 0; i < nrays; i++) {
        EGS_Vector x(2.5*uniform(rng), 2.5*uniform(rng), 2.5*uniform(rng));
        double u[3], phi = M_PI*uniform(rng);
        u[axis] = tilt*uniform(rng);
        double s = sqrt(1 - u[axis]*u[axis]);
        u[(axis+1)%3] = s*cos(phi);
        u[(axis+2)%3] = s*sin(phi);
        if (i % 4 == 0 && tilt == 0) {     // along one of the axes
            u[(axis+1)%3] = i % 8 ? 0 : 1;
            u[(axis+2)%3] = i % 8 ? -1 : 0;
        }
        EGS_Vector dir(u[0], u[1], u[2]);
        double expected = pathInside(b, b, x, dir);
        double path = pathInside(g, p, x, dir);
        if (expected > 0) {
            hit++;
        }
        if (path < 0) {
            endless++;
        }
        else if (fabs(path - expected) > 1e-6) {
            wrong_path++;
        }
    }
    bool ok = hit > 0 && !wrong_path && !endless;
    printf("%s %-42s %7d rays, %6d through the prism: %6d with a wrong path, %6d endless\n",
           ok ? "PASS" : "FAIL", what.c_str(), nrays, hit, wrong_path, endless);
    return ok;
}

int main(int argc, char **argv) {
    int nrays = argc > 1 ? atoi(argv[1]) : 100000;
    const string x = prism("EGS_PrismX", "-0.5 -2  1.5 -2  1.5 0.5  -0.5 0.5", "-1 1");
    const string y = prism("EGS_PrismY", "-1 -2  1 -2  1 0.5  -1 0.5", "-0.5 1.5");
    const string z = prism("EGS_PrismZ", "-1 -0.5  1 -0.5  1 1.5  -1 1.5", "-2 0.5");

    bool ok = true;
    ok = run("prism along x", x, "prism", 0, 0, nrays) && ok;
    ok = run("prism along y", y, "prism", 1, 0, nrays) && ok;
    ok = run("prism along z", z, "prism", 2, 0, nrays) && ok;
    ok = run("prism along x in an envelope", x, "envelope", 0, 0, nrays) && ok;
    ok = run("prism along y in an envelope", y, "envelope", 1, 0, nrays) && ok;
    ok = run("prism along z in an envelope", z, "envelope", 2, 0, nrays) && ok;
    ok = run("prism along z, nearly parallel rays", z, "envelope", 2, 1e-9, nrays) && ok;
    ok = run("prism along z, other rays (control)", z, "prism", 2, 1, nrays) && ok;
    ok = run("prism along z in an envelope (control)", z, "envelope", 2, 1, nrays) && ok;
    return ok ? 0 : 1;
}
