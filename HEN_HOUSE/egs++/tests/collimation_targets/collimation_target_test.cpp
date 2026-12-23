/*
###############################################################################
#
#  EGSnrc egs++ test: shapes as targets of a collimated source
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

/*! \file collimation_target_test.cpp
 *  \brief Check the directions from a point source to a shape.
 *
 * EGS_BaseShape::getPointSourceDirection() picks a direction from a point to the
 * shape, with a weight that accounts for the solid angle. Counted with this
 * weight, the directions must be those of an isotropic source that hit the
 * shape. In each case, the test compares
 *  - the mean weight with the solid angle of the shape,
 *  - the weighted distribution of the directions in the solid angle,
 * with isotropic directions from the source. A direction hits the shape if one
 * of many points along the ray is inside, which only needs to know whether a
 * point is in the shape. For flat shapes the ray is followed to their plane.
 *
 * Usage: collimation_target_test [number of directions per case]
 * Exit status 0 if all cases pass.
 */

#include "egs_input.h"
#include "egs_math.h"
#include "egs_rndm.h"
#include "egs_shapes.h"
#include "egs_transformations.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

using namespace std;

typedef function<bool(const EGS_Vector &)> Inside;

struct Case {
    string name, input;
    EGS_Vector source;
    Inside inside;
    bool flat;            // in the plane z = 0
    double size;          // the shape is within this distance from the origin
};

// Is the point in a cylinder along z between two azimuthal angles (in degrees)?
static Inside cylinder(double r, double h, double phi1 = 0, double phi2 = 360) {
    return [=](const EGS_Vector &x) {
        if (x.x*x.x + x.y*x.y > r*r || fabs(x.z) > h/2) {
            return false;
        }
        double phi = atan2(x.y, x.x)*180/M_PI;
        while (phi < phi1) {
            phi += 360;
        }
        return phi <= phi2;
    };
}

// Is the point in a spherical shell, within an angle from the z-axis (in
// degrees, from the negative z-axis if negative)?
static Inside shell(double ri, double ro, double angle = 180) {
    return [=](const EGS_Vector &x) {
        double r = x.length(), c = cos(fabs(angle)*M_PI/180);
        return r >= ri && r <= ro && (angle < 0 ? -x.z : x.z) >= c*r;
    };
}

static Inside moved(const Inside &f, const EGS_Vector &by) {
    return [=](const EGS_Vector &x) {
        return f(x - by);
    };
}

// The shape with its x-axis along y, y along z and z along x
static Inside permuted(const Inside &f) {
    return [=](const EGS_Vector &x) {
        return f(EGS_Vector(x.y, x.z, x.x));
    };
}

// The shape rotated by rotation = 0.3 -0.5 1.1
static Inside tilted(const Inside &f) {
    const EGS_RotationMatrix r(0.3, -0.5, 1.1);
    return [=](const EGS_Vector &x) {
        return f(x*r);
    };
}

static string shape(const string &content) {
    return ":start shape:\n" + content + "\n:stop shape:\n";
}

static bool hits(const Case &c, const EGS_Vector &u, EGS_RandomGenerator *rndm) {
    if (c.flat) {
        double t = -c.source.z/u.z;
        return t > 0 && c.inside(c.source + u*t);
    }
    // follow the ray in short steps while it can be in the shape
    double b = c.source*u, d = b*b - c.source.length2() + c.size*c.size;
    if (d <= 0) {
        return false;
    }
    const int nstep = 400;
    double t0 = max(0., -b - sqrt(d)), t1 = -b + sqrt(d), dt = (t1 - t0)/nstep;
    double t = t0 + dt*rndm->getUniform();
    for (int i = 0; i < nstep; i++) {
        if (c.inside(c.source + u*(t + i*dt))) {
            return true;
        }
    }
    return false;
}

// An isotropic direction, with a cosine to the axis of cost_min or more
static EGS_Vector isotropic(EGS_RandomGenerator *rndm, const EGS_Vector &axis, double cost_min) {
    EGS_Float cost = cost_min + (1 - cost_min)*rndm->getUniform(), sint = sqrt(1 - cost*cost), cphi, sphi;
    rndm->getAzimuth(cphi, sphi);
    // two directions perpendicular to the axis
    EGS_Vector a = axis%(fabs(axis.x) < 0.5 ? EGS_Vector(1,0,0) : EGS_Vector(0,1,0));
    a.normalize();
    return axis*cost + a*(sint*cphi) + (axis%a)*(sint*sphi);
}

static bool check(const Case &c, int n, EGS_RandomGenerator *rndm) {

    EGS_Input input;
    string content = shape(c.input);
    input.setContentFromString(content);
    EGS_Input *i = input.takeInputItem("shape");
    EGS_BaseShape *s = EGS_BaseShape::createShape(i);
    delete i;
    if (!s) {
        printf("%-50s no shape\n", c.name.c_str());
        return false;
    }

    // Each set of directions is summed up as the number, the direction and its
    // squares. The first is the solid angle.
    const int nq = 7;
    double a[nq] = {0}, a2[nq] = {0}, b[nq] = {0}, b2[nq] = {0};
    int npos = 0, ntiny = 0;
    // only directions to the sphere around the shape if the source is outside
    EGS_Vector axis(0,0,1);
    double d = c.source.length(), cost_min = -1;
    if (d > c.size) {
        axis = c.source*(-1/d);
        cost_min = sqrt(1 - c.size*c.size/(d*d));
    }
    auto add = [&](double *sum, double *sum2, const EGS_Vector &u, double w) {
        double q[nq] = {1, u.x, u.y, u.z, u.x*u.x, u.y*u.y, u.x*u.z};
        for (int k = 0; k < nq; k++) {
            sum[k] += w*q[k]/n;
            sum2[k] += w*w*q[k]*q[k]/n;
        }
    };
    for (int j = 0; j < n; j++) {
        EGS_Vector u;
        EGS_Float wt;
        s->getPointSourceDirection(c.source, rndm, u, wt);
        if (!(wt <= 0)) {
            npos++;
            ntiny += !(wt > 1e-9);
            add(a, a2, u, wt);
        }
        u = isotropic(rndm, axis, cost_min);
        if (hits(c, u, rndm)) {
            add(b, b2, u, 2*M_PI*(1 - cost_min));
        }
    }
    EGS_Object::deleteObject(s);

    double worst = 0;
    for (int k = 0; k < nq; k++) {
        double var = (a2[k] - a[k]*a[k] + b2[k] - b[k]*b[k])/n;
        // steps along the ray can miss a corner
        double diff = max(0., fabs(a[k] - b[k]) - 0.002*b[0]);
        worst = max(worst, diff/sqrt(var));
    }
    // rounding errors must not turn weights of zero into tiny weights
    bool ok = worst < 5 && npos > 0 && ntiny < 0.001*npos;
    printf("%-50s %8.4f %8.4f %8.1f   %s\n", c.name.c_str(), b[0], a[0], worst, ok ? "ok" : "FAILED");
    return ok;
}

int main(int argc, char **argv) {

    int n = argc > 1 ? atoi(argv[1]) : 200000;
    EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG(1);

    const string cyl = "library = egs_cylinder_shape\nradius = 1\nheight = 2\n";
    const string sph = "library = egs_spherical_shell\nouter radius = 1\ninner radius = ";
    // takes x to y, y to z and z to x
    const string turn = ":start transformation:\nrotation = 0 0 1 1 0 0 0 1 0\n:stop transformation:";
    const string tilt = ":start transformation:\nrotation = 0.3 -0.5 1.1\n:stop transformation:";
    const string small = "library = egs_circle\nradius = 0.5";
    const string large = "library = egs_circle\nradius = 1\nmidpoint = 3 0";
    Inside circles = [](const EGS_Vector &x) {
        return x.x*x.x + x.y*x.y <= 0.25 || (x.x-3)*(x.x-3) + x.y*x.y <= 1;
    };

    vector<Case> cases = {
        {"cylinder", cyl, EGS_Vector(2,0,3), cylinder(1,2), false, 1.5},
        {"cylinder, source inside", cyl, EGS_Vector(0.2,0.1,0.4), cylinder(1,2), false, 1.5},
        {
            "cylinder with a midpoint", cyl + "midpoint = 1 0 -1", EGS_Vector(0,0,3),
            moved(cylinder(1,2), EGS_Vector(1,0,-1)), false, 3
        },
        {
            "cylinder with a midpoint, along x", cyl + "midpoint = 1 0 -1\naxis = 1 0 0", EGS_Vector(0,1,3),
            moved(permuted(cylinder(1,2)), EGS_Vector(1,0,-1)), false, 3
        },
        {"cylinder, phi range 0 90", cyl + "phi range = 0 90", EGS_Vector(0,0,3), cylinder(1,2,0,90), false, 1.5},
        {"cylinder, phi range 0 90, from the side", cyl + "phi range = 0 90", EGS_Vector(-2,-3,0.5), cylinder(1,2,0,90), false, 1.5},
        {"cylinder, phi range -20 10", cyl + "phi range = -20 10", EGS_Vector(3,1,1), cylinder(1,2,-20,10), false, 1.5},
        {"cylinder, phi range 30 210", cyl + "phi range = 30 210", EGS_Vector(1,-2,0), cylinder(1,2,30,210), false, 1.5},
        {"cylinder, phi range 0 270", cyl + "phi range = 0 270", EGS_Vector(2,-2.5,0.3), cylinder(1,2,0,270), false, 1.5},
        {"cylinder, phi range 0 270, source in the gap", cyl + "phi range = 0 270", EGS_Vector(0.3,-0.3,0.1), cylinder(1,2,0,270), false, 1.5},
        {"cylinder, phi range 0 270, source inside", cyl + "phi range = 0 270", EGS_Vector(-0.3,0.3,0.1), cylinder(1,2,0,270), false, 1.5},
        {"cylinder, phi range 0 90, source on the axis", cyl + "phi range = 0 90", EGS_Vector(0,0,0.5), cylinder(1,2,0,90), false, 1.5},
        {
            "cylinder, phi range 0 270, tilted, source inside", cyl + "phi range = 0 270\n" + tilt, EGS_Vector(0,0,0),
            tilted(cylinder(1,2,0,270)), false, 1.5
        },
        {"spherical shell", sph + "0.5", EGS_Vector(1,0,3), shell(0.5,1), false, 1},
        {"spherical shell, source in the cavity", sph + "0.5", EGS_Vector(0.1,0.2,0.1), shell(0.5,1), false, 1},
        {"hemisphere 1", sph + "0.5\nhemisphere = 1", EGS_Vector(3,0,0.2), shell(0.5,1,90), false, 1},
        {"hemisphere -1", sph + "0.5\nhemisphere = -1", EGS_Vector(1,1,2), shell(0.5,1,-90), false, 1},
        {"hemisphere 1, source in the cavity", sph + "0.8\nhemisphere = 1", EGS_Vector(0.1,0,0.3), shell(0.8,1,90), false, 1},
        {"half angle 40", sph + "0.5\nhalf angle = 40", EGS_Vector(2,0,-1), shell(0.5,1,40), false, 1},
        {"half angle 40, source at the center", sph + "0.5\nhalf angle = 40", EGS_Vector(0,0,0), shell(0.5,1,40), false, 1},
        {"half angle -40", sph + "0\nhalf angle = -40", EGS_Vector(1,2,0), shell(0,1,-40), false, 1},
        {"half angle 130", sph + "0.8\nhalf angle = 130", EGS_Vector(0.5,0,-2), shell(0.8,1,130), false, 1},
        {"half angle 130, source inside", sph + "0.8\nhalf angle = 130", EGS_Vector(0.2,0,-0.4), shell(0.8,1,130), false, 1},
        {"half angle 130, no cavity, source at the center", sph + "0\nhalf angle = 130", EGS_Vector(0,0,0), shell(0,1,130), false, 1},
        {
            "half angle 40 with midpoint and transformation", sph + "0.5\nhalf angle = 40\nmidpoint = 0 0.5 1\n" + turn,
            EGS_Vector(0,2,-1), permuted(moved(shell(0.5,1,40), EGS_Vector(0,0.5,1))), false, 2.2
        },
        {"half angle 40, inner radius = outer radius", sph + "1\nhalf angle = 40", EGS_Vector(0,0,3), shell(0.99,1,40), false, 1},
        {"hemisphere 1, inner radius = outer radius", sph + "1\nhemisphere = 1", EGS_Vector(0,0,3), shell(0.99,1,90), false, 1},
        {
            "two circles, probabilities as the areas", "library = egs_shape_collection\n" + shape(small) + shape(large) +
            "probabilities = 1 4", EGS_Vector(1,0,2), circles, true, 4
        },
        {
            "two circles, equal probabilities", "library = egs_shape_collection\n" + shape(small) + shape(large) +
            "probabilities = 1 1", EGS_Vector(1,0,2), circles, true, 4
        }
    };

    printf("%-50s %17s %8s\n", "", "solid angle    ", "largest");
    printf("%-50s %8s %8s %8s\n", "", "expected", "found", "diff/sd");
    int nfail = 0;
    for (const Case &c : cases) {
        if (!check(c, n, rndm)) {
            nfail++;
        }
    }
    printf("%d of %d cases passed\n", (int)cases.size() - nfail, (int)cases.size());
    return nfail ? 1 : 0;
}
