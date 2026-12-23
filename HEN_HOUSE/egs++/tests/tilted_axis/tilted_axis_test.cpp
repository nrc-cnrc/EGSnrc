/*
###############################################################################
#
#  EGSnrc egs++ test: shapes and geometries with a tilted axis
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

/*! \file tilted_axis_test.cpp
 *  \brief Check shapes and geometries that are defined with an axis.
 *
 * Cylinder shapes, intersecting planes and radial repeaters with an axis that is
 * neither along nor perpendicular to z were built around the wrong axis, with x
 * and y reversed. The test checks them for several axes, with these controls:
 *  - EGS_RotationMatrix::fromAxis takes the axis to the z-axis,
 *  - for an axis along, perpendicular, or close to one of these directions, it is
 *    the matrix that was used before,
 *  - the angles around the axis start and increase as documented.
 *
 * It also checks the directions from a source to a perpendicular circle, which
 * was aimed at the origin instead of its midpoint.
 *
 * Usage: tilted_axis_test [number of samples per case]
 * Exit status 0 if all cases pass.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_math.h"
#include "egs_rndm.h"
#include "egs_shapes.h"
#include "egs_transformations.h"
#include "egs_vector.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace std;

static int nfail = 0;

// EGS_Input takes a reference to the text
static void setContent(EGS_Input &input, string content) {
    input.setContentFromString(content);
}

static void report(const string &name, bool ok) {
    printf("%-62s %s\n", name.c_str(), ok ? "ok" : "FAILED");
    if (!ok) {
        nfail++;
    }
}

static string text(const EGS_Vector &v) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%g %g %g", (double)v.x, (double)v.y, (double)v.z);
    return buf;
}

// Tolerance for the comparison of vectors, in single or double precision
static const double tol = 100*sqrt((double)epsilon);

static bool same(const EGS_Vector &a, const EGS_Vector &b, double eps = tol) {
    return (a - b).length() < eps;
}

static bool same(const EGS_RotationMatrix &a, const EGS_RotationMatrix &b, double eps) {
    return same(a*EGS_Vector(1,0,0), b*EGS_Vector(1,0,0), eps) &&
           same(a*EGS_Vector(0,1,0), b*EGS_Vector(0,1,0), eps) &&
           same(a*EGS_Vector(0,0,1), b*EGS_Vector(0,0,1), eps);
}

static EGS_BaseShape *makeShape(const string &content) {
    EGS_Input input;
    setContent(input, ":start shape:\n" + content + "\n:stop shape:\n");
    EGS_Input *i = input.takeInputItem("shape");
    EGS_BaseShape *shape = EGS_BaseShape::createShape(i);
    delete i;
    if (!shape) {
        printf("failed to create the shape\n%s\n", content.c_str());
        exit(1);
    }
    return shape;
}

static EGS_BaseGeometry *makeGeometry(const string &content, const string &name) {
    EGS_Input input;
    setContent(input, ":start geometry definition:\n" + content +
               "simulation geometry = " + name + "\n:stop geometry definition:\n");
    EGS_BaseGeometry *g = EGS_BaseGeometry::createGeometry(&input);
    if (!g) {
        printf("failed to create the geometry %s\n", name.c_str());
        exit(1);
    }
    return g;
}

// Rotate v around the unit vector a, without using the class under test
static EGS_Vector turn(const EGS_Vector &v, const EGS_Vector &a, double angle) {
    double c = cos(angle), s = sin(angle);
    return v*c + a.times(v)*s + a*((a*v)*(1-c));
}

static EGS_Vector randomPoint(EGS_RandomGenerator *rndm, double size) {
    EGS_Float x = rndm->getUniform(), y = rndm->getUniform(), z = rndm->getUniform();
    return EGS_Vector(size*(2*x-1), size*(2*y-1), size*(2*z-1));
}

// Directions from a point source to a perpendicular circle. They must fill the
// cone around the line to the midpoint evenly, and the mean weight must be its
// solid angle.
static void perpendicularCircle(const string &name, const string &input, const EGS_Vector &source,
                                const EGS_Vector &midpoint, double r, double ri, int n, EGS_RandomGenerator *rndm) {
    EGS_BaseShape *shape = makeShape("library = egs_circle_perpendicular\n" + input);
    EGS_Vector axis = midpoint - source;
    double dist = axis.length();
    axis *= 1/dist;
    double cmin = dist/sqrt(dist*dist + r*r), cmax = dist/sqrt(dist*dist + ri*ri);
    double sum = 0, sum2 = 0, sumc = 0;
    EGS_Vector mean;
    bool inside = true;
    for (int i = 0; i < n; i++) {
        EGS_Vector u;
        EGS_Float wt;
        shape->getPointSourceDirection(source, rndm, u, wt);
        double c = u*axis;
        if (c < cmin - tol || c > cmax + tol) {
            inside = false;
        }
        sum += wt;
        sum2 += wt*wt;
        sumc += wt*c;
        mean += (u - axis*c)*wt;
    }
    double omega = 2*M_PI*(cmax - cmin);
    double sd = sqrt((sum2/n - sum/n*sum/n)/n);
    bool ok = inside && fabs(sum/n - omega) < 5*sd + 1e-6*omega;
    // the cosine is uniform in the cone, and there is no preferred azimuth
    ok = ok && fabs(sumc/sum - 0.5*(cmin + cmax)) < 5*(cmax - cmin)/sqrt(12.*n) + 1e-6;
    ok = ok && mean.length()/sum < 5*r/dist/sqrt((double)n);
    report("perpendicular circle, " + name, ok);
    EGS_Object::deleteObject(shape);
}

int main(int argc, char **argv) {

    int n = argc > 1 ? atoi(argv[1]) : 100000;
    EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG(1);
    const EGS_Vector ex(1,0,0), ey(0,1,0), ez(0,0,1);

    // The matrix takes the axis to the z-axis, in one or the other direction
    const EGS_Vector v[] = {
        EGS_Vector(0,0,1), EGS_Vector(0,0,-1), EGS_Vector(1,0,0), EGS_Vector(-1,0,0),
        EGS_Vector(0,1,0), EGS_Vector(0,-1,0), EGS_Vector(1,2,0), EGS_Vector(1,1,1),
        EGS_Vector(-1,2,-3), EGS_Vector(0.1,0,5), EGS_Vector(0.3,-0.4,-0.2),
        EGS_Vector(1,2,1e-4), EGS_Vector(1,2,-1e-4), EGS_Vector(1e-4,2e-4,1), EGS_Vector(1e-4,2e-4,-1)
    };
    for (const EGS_Vector &a : v) {
        EGS_RotationMatrix m(EGS_RotationMatrix::fromAxis(a));
        EGS_Vector z = m*a;
        bool ok = m.isRotation() && (same(z, ez*a.length()) || same(z, ez*(-a.length())));
        if (fabs(a.z) < 1e-3 || a.x*a.x + a.y*a.y < 1e-6) {
            ok = ok && same(m, EGS_RotationMatrix(a), 1e-3);
        }
        report("matrix for the axis " + text(a), ok);
    }

    // Shapes and geometries with an axis
    const EGS_Vector axes[] = {
        ez, ex, ey, ez *(-1), EGS_Vector(1,0,1e-6), EGS_Vector(1e-6,0,1),
        EGS_Vector(1,0,1), EGS_Vector(1,1,0.5), EGS_Vector(-1,2,-3)
    };
    for (EGS_Vector a : axes) {
        string line = text(a);
        a.normalize();

        // points in a thin cylinder are close to its axis
        EGS_BaseShape *c = makeShape("library = egs_cylinder_shape\nradius = 0.01\nheight = 10\naxis = " + line);
        double far = 0;
        for (int i = 0; i < 1000; i++) {
            EGS_Vector x = c->getRandomPoint(rndm);
            far = max(far, (double)(x - a*(x*a)).length());
        }
        report("cylinder shape with axis " + line, far < 0.01 + tol);
        EGS_Object::deleteObject(c);

        // the region between two planes does not change along the axis
        EGS_BaseGeometry *g = makeGeometry(":start geometry:\nname = p" + line + "\nlibrary = egs_iplanes\naxis = 0 0 0 " +
                                           line + "\nangles = 0 20 90\n:stop geometry:\n", "p" + line);
        bool ok = true;
        for (int i = 0; i < 1000; i++) {
            EGS_Vector x = randomPoint(rndm, 1);
            ok = ok && g->isWhere(x) == g->isWhere(x + a*3);
        }
        report("intersecting planes with axis " + line, ok);

        // the direction where the angles start, and their direction around the axis
        bool along = a.z*a.z > a.x*a.x + a.y*a.y;
        EGS_Vector x0 = a.x*a.x + a.y*a.y == 0 ? ex : (ez - a*a.z)*(along ? -1 : 1);
        x0 *= 2/x0.length();
        const double angles[] = {10, 50, 100, 190, 230, 280};
        ok = true;
        for (int i = 0; i < 6; i++) {
            ok = ok && g->isWhere(turn(x0, along ? a : a*(-1), angles[i]*M_PI/180)) == i;
        }
        report("angles of the planes with axis " + line, ok);

        // four copies of a small sphere, a quarter turn apart, the first one at
        // the angle zero
        g = makeGeometry(":start geometry:\nname = s" + line + "\nlibrary = egs_spheres\nmidpoint = " + text(x0) +
                         "\nradii = 0.1\n:stop geometry:\n:start geometry:\nname = r" + line +
                         "\nlibrary = egs_iplanes\ntype = EGS_RadialRepeater\nmedium = vacuum\n"
                         "repeated geometry = s" + line + "\naxis = 0 0 0 " + line +
                         "\nnumber of repetitions = 4\n:stop geometry:\n", "r" + line);
        ok = true;
        int outer = g->regions() - 1;   // the region around the copies
        for (int i = 0; i < 4; i++) {
            int ireg = g->isWhere(turn(x0, a, i*M_PI/2));
            ok = ok && ireg >= 0 && ireg != outer;
        }
        report("radial repeater with axis " + line, ok);
    }

    perpendicularCircle("source on its axis", "radius = 1", EGS_Vector(0,0,5), EGS_Vector(0,0,0), 1, 0, n, rndm);
    perpendicularCircle("source off its axis", "radius = 1", EGS_Vector(3,-2,1), EGS_Vector(0,0,0), 1, 0, n, rndm);
    perpendicularCircle("source below", "radius = 1", EGS_Vector(1,1,-2), EGS_Vector(0,0,0), 1, 0, n, rndm);
    perpendicularCircle("with a midpoint", "radius = 1\nmidpoint = 3 -1", EGS_Vector(0,0,2), EGS_Vector(3,-1,0), 1, 0, n, rndm);
    perpendicularCircle("with a midpoint and a transformation",
                        "radius = 1\nmidpoint = 3 -1\n:start transformation:\ntranslation = 0 0 4\n"
                        "rotation = 0 0 1.5707963267948966\n:stop transformation:",
                        EGS_Vector(0,0,2), EGS_Vector(-1,-3,4), 1, 0, n, rndm);

    printf("%s\n", nfail ? "Some cases FAILED" : "All cases passed");
    return nfail ? 1 : 0;
}
