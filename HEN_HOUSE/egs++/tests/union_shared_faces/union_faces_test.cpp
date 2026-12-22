/*
###############################################################################
#
#  EGSnrc egs++ test: unions of geometries that share a face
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

/*! \file iplanes_hownear_test.cpp
/*! \file union_faces_test.cpp
 *  \brief Check that particles are not lost at a face that two geometries of a
 *         union share.
 *
 * When a particle leaves one geometry of a union, EGS_UnionGeometry::howfar has
 * to find the geometry it enters. On a shared face, round-off can put the exit
 * point just short of the other geometry. The particle then used to leave the
 * union in the middle of it.
 *
 * Each case follows straight rays, from random points inside, through a union
 * and through one geometry with the same outer surface. In every tenth ray one
 * direction cosine is very small, so that the ray grazes the faces. A ray fails
 * if
 *  - its path inside the union is not the one inside the single geometry,
 *  - the region in the middle of a step is not the one isWhere() gives there,
 *  - it does not leave the union after a reasonable number of steps.
 *
 * The case with overlapping boxes is a control: it passes without the fix.
 *
 * Usage: union_faces_test [number of rays per case]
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
#include <vector>

using namespace std;

static const char *media =
    ":start media input:\nmedia = WATER\n:stop media input:\n:stop geometry:\n";

static string boxOf(const string &name, const string &x, const string &y, const string &z) {
    return ":start geometry:\nname = " + name +
           "\nlibrary = egs_ndgeometry\ntype = EGS_XYZGeometry\nx-planes = " + x +
           "\ny-planes = " + y + "\nz-planes = " + z + "\n" + media;
}

static string cylinderOf(const string &name, const string &z) {
    return ":start geometry:\nname = " + name +
           "\nlibrary = egs_rz\nradii = 0.4 1\nz-planes = " + z + "\n" + media;
}

static string spheresOf(const string &name, const string &type, const string &radii,
                        const string &midpoint) {
    return ":start geometry:\nname = " + name + "\nlibrary = egs_spheres\n" + type +
           "radii = " + radii + "\nmidpoint = " + midpoint + "\n" + media;
}

static string unionOf(const string &names) {
    return ":start geometry:\nname = union\nlibrary = egs_gunion\ngeometries = " + names +
           "\n:stop geometry:\n";
}

struct Case {
    const char *what;
    string parts;       // the geometries of the union
    string names;       // and their names, in order of priority
    string single;      // one geometry, named single, with the same outer surface
    EGS_Vector lo, hi;  // the box in which rays start
};

static double cosine(mt19937_64 &rng, bool graze) {
    uniform_real_distribution<double> uniform(-1, 1);
    return graze ? 1e-6*uniform(rng) : uniform(rng);
}

static bool run(const Case &c, int nrays) {
    EGS_BaseGeometry::clearGeometries();
    EGS_Input input;
    string spec = ":start geometry definition:\n" + c.parts + unionOf(c.names) + c.single +
                  "simulation geometry = union\n:stop geometry definition:\n";
    input.setContentFromString(spec);
    EGS_BaseGeometry *g = EGS_BaseGeometry::createGeometry(&input);
    EGS_BaseGeometry *single = EGS_BaseGeometry::getGeometry("single");
    if (!g || !single) {
        printf("FAIL %s: could not create the geometry\n", c.what);
        return false;
    }

    mt19937_64 rng(1);
    uniform_real_distribution<double> uniform(0, 1);
    int n = 0, wrong_path = 0, wrong_region = 0, endless = 0;
    for (int i = 0; i < nrays; i++) {
        EGS_Vector x0(c.lo.x + uniform(rng)*(c.hi.x - c.lo.x),
                      c.lo.y + uniform(rng)*(c.hi.y - c.lo.y),
                      c.lo.z + uniform(rng)*(c.hi.z - c.lo.z));
        int graze = i % 10 ? -1 : (i/10) % 3;
        EGS_Vector u(cosine(rng, graze == 0), cosine(rng, graze == 1), cosine(rng, graze == 2));
        u.normalize();
        int ireg = g->isWhere(x0);
        int isingle = single->isWhere(x0);
        if (ireg < 0 || isingle < 0) {
            continue;
        }
        n++;

        double expected = 0;
        EGS_Vector x(x0);
        for (int k = 0; k < 1000 && isingle >= 0; k++) {
            EGS_Float t = veryFar;
            isingle = single->howfar(isingle, x, u, t);
            x += u*t;
            expected += t;
        }

        double path = 0;
        bool region_ok = true;
        x = x0;
        for (int k = 0; k < 100 && ireg >= 0; k++) {
            EGS_Float t = veryFar;
            int inew = g->howfar(ireg, x, u, t);
            if (t > 1e-5 && g->isWhere(x + u*(0.5*t)) != ireg) {
                region_ok = false;
            }
            x += u*t;
            path += t;
            ireg = inew;
        }
        if (ireg >= 0) {
            endless++;
        }
        else if (fabs(path - expected) > 1e-6) {
            wrong_path++;
        }
        if (!region_ok) {
            wrong_region++;
        }
    }
    bool ok = n > 0 && !wrong_path && !wrong_region && !endless;
    printf("%s %-46s %7d rays: %6d with a wrong path, %6d with a wrong region, %d endless\n",
           ok ? "PASS" : "FAIL", c.what, n, wrong_path, wrong_region, endless);
    return ok;
}

int main(int argc, char **argv) {
    int nrays = argc > 1 ? atoi(argv[1]) : 200000;
    const string p = "-1 1", solid = "", shell = "type = shell\n";
    const string two = boxOf("a", "-1 0", p, p) + boxOf("b", "0 1", p, p);
    const string far = boxOf("a", "99.1 100.1", p, p) + boxOf("b", "100.1 101.1", p, p);
    const string four = boxOf("a", "-1 0.3", "-1 0.1", p) + boxOf("b", "0.3 1", "-1 0.1", p) +
                        boxOf("c", "-1 0.3", "0.1 1", p) + boxOf("d", "0.3 1", "0.1 1", p);
    const string stack = cylinderOf("a", "-1 -0.3 0.3") + cylinderOf("b", "0.3 1");
    const string onion = spheresOf("a", solid, "0.3 0.7", "0.1 0.2 0.3") +
                         spheresOf("b", shell, "0.7 1", "0.1 0.2 0.3");
    const string inner = boxOf("a", "-0.3 0.3", "-0.5 0.5", "-0.5 0.5") +
                         boxOf("b", "-1 -0.3 0.3 1", p, p);
    const string touching = spheresOf("a", solid, "0.5", "0.5 0 0") +
                            boxOf("b", "-1 0", p, p) + boxOf("c", "0 1", p, p);
    const string single = boxOf("single", p, p, p);
    const EGS_Vector lo(-1, -1, -1), hi(1, 1, 1);

    vector<Case> cases;
    cases.push_back({"two boxes", two, "a b", single, lo, hi});
    cases.push_back({"two boxes, other priority", two, "b a", single, lo, hi});
    cases.push_back({"two boxes, far from the origin", far, "a b",
                     boxOf("single", "99.1 101.1", p, p), EGS_Vector(99.1, -1, -1),
                     EGS_Vector(101.1, 1, 1)});
    cases.push_back({"four boxes", four, "a b c d", single, lo, hi});
    cases.push_back({"four boxes, other priority", four, "c b d a", single, lo, hi});
    cases.push_back({"two stacked cylinders", stack, "a b", cylinderOf("single", p), lo, hi});
    cases.push_back({"two stacked cylinders, other priority", stack, "b a",
                     cylinderOf("single", p), lo, hi});
    cases.push_back({"sphere in a shell", onion, "a b",
                     spheresOf("single", solid, "1", "0.1 0.2 0.3"), lo, EGS_Vector(1.1, 1.2, 1.3)});
    cases.push_back({"sphere in a shell, other priority", onion, "b a",
                     spheresOf("single", solid, "1", "0.1 0.2 0.3"), lo, EGS_Vector(1.1, 1.2, 1.3)});
    cases.push_back({"box on the planes of a larger box", inner, "a b", single, lo, hi});
    cases.push_back({"sphere that touches the shared face", touching, "a b c",
                     single, lo, hi});
    cases.push_back({"overlapping boxes (control)", boxOf("a", "-1 0.2", p, p) +
                     boxOf("b", "-0.2 1", p, p), "a b", single, lo, hi});

    bool ok = true;
    for (size_t i = 0; i < cases.size(); i++) {
        ok = run(cases[i], nrays) && ok;
    }
    return ok ? 0 : 1;
}
