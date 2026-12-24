/*
###############################################################################
#
#  Test of the properties and hownear of repeaters and lattices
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

#include "egs_base_geometry.h"
#include "egs_input.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

using namespace std;

static int failures = 0;

static void check(bool ok, const string &what) {
    if (!ok) {
        cerr << "FAIL " << what << endl;
        ++failures;
    }
}

static EGS_BaseGeometry *geometry(const string &name) {
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    if (!g) {
        egsFatal("Missing geometry %s\n", name.c_str());
    }
    return g;
}

// The density and field scaling of the shells in the copy around center, and
// of the space around the copies at the point outside.
static void properties(const string &name, const EGS_Vector &center, const EGS_Vector &outside) {
    EGS_BaseGeometry *g = geometry(name);
    check(g->hasRhoScaling(), name + " has density scaling");
    check(g->hasBScaling(), name + " has field scaling");
    for (int i=0; i<2; ++i) {
        int region = g->isWhere(center + EGS_Vector(0, 0, i ? 0.3 : 0.1));
        check(g->getRelativeRho(region) == (i ? 1.5 : 1.25), name + " density");
        check(g->getBScaling(region) == (i ? 2.5 : 1.75), name + " field scaling");
        check(g->hasBooleanProperty(region, 1) == (i == 1), name + " flag");
    }
    int region = g->isWhere(outside);
    check(g->getRelativeRho(region) == 1, name + " density around the copies");
    check(g->getBScaling(region) == 1, name + " field scaling around the copies");
    check(!g->hasBooleanProperty(region, 1), name + " flag around the copies");
}

// hownear must not be larger than the distance to a boundary in any direction.
// Sample points in a cube around center and directions, and compare hownear
// with the shortest howfar.
static void nearest(const string &name, const EGS_Vector &center, double half) {
    EGS_BaseGeometry *g = geometry(name);
    mt19937 rndm(1);
    uniform_real_distribution<double> uniform(-1, 1);
    int points = 0, too_long = 0;
    for (int i=0; i<1000; ++i) {
        double px = uniform(rndm), py = uniform(rndm), pz = uniform(rndm);
        EGS_Vector x = center + EGS_Vector(px, py, pz)*half;
        int region = g->isWhere(x);
        if (region < 0) {
            continue;
        }
        ++points;
        EGS_Float shortest = 1e30;
        for (int j=0; j<500; ++j) {
            double w = uniform(rndm), phi = M_PI*uniform(rndm), s = sqrt(1 - w*w);
            EGS_Float t = 1e30;
            if (g->howfar(region, x, EGS_Vector(s*cos(phi), s*sin(phi), w), t) != region && t < shortest) {
                shortest = t;
            }
        }
        EGS_Float t = g->hownear(region, x);
        if (t < -1e-6 || t > shortest + 1e-6) {
            ++too_long;
        }
    }
    cout << name << ": hownear wrong at " << too_long << " of " << points << " points" << endl;
    check(points > 900 && !too_long, name + " hownear");
}

// The copies of a hexagonal lattice of the geometry shells are close-packed:
// each has 12 neighbors at the distance a. At the center of a copy, hownear is
// the radius of the inner shell, 0.2.
static void neighbors(const string &name, double a) {
    EGS_BaseGeometry *g = geometry(name);
    double row = a*sqrt(3.)/2, layer = a*sqrt(2./3), hollow = a/sqrt(3.);
    int wrong = 0;
    for (int side : {1, -1}) {
        // the copy at the origin, and one in the next layer
        EGS_Vector center = side > 0 ? EGS_Vector(0, 0, 0) : EGS_Vector(0, hollow, layer);
        const EGS_Vector offsets[12] = {
            EGS_Vector(a, 0, 0), EGS_Vector(-a, 0, 0),
            EGS_Vector(a/2, row, 0), EGS_Vector(-a/2, row, 0),
            EGS_Vector(a/2, -row, 0), EGS_Vector(-a/2, -row, 0),
            EGS_Vector(0, side*hollow, layer), EGS_Vector(0, side*hollow, -layer),
            EGS_Vector(a/2, -side*hollow/2, layer), EGS_Vector(-a/2, -side*hollow/2, layer),
            EGS_Vector(a/2, -side*hollow/2, -layer), EGS_Vector(-a/2, -side*hollow/2, -layer)
        };
        for (const EGS_Vector &offset : offsets) {
            EGS_Vector x = center + offset;
            int region = g->isWhere(x);
            if (region != g->isWhere(EGS_Vector(0, 0, 0)) || fabs(g->hownear(region, x) - 0.2) > 1e-6) {
                ++wrong;
            }
        }
    }
    cout << name << ": " << wrong << " of 24 neighbors missing" << endl;
    check(!wrong, name + " neighbors");
}

// Spheres that touch their neighbors fill pi/(3 sqrt(2)) = 74.05% of the space
// if they are close-packed, and less in any other arrangement. The positions
// repeat after a, sqrt(3) a and two layers.
static void packing(const string &name, double a) {
    EGS_BaseGeometry *g = geometry(name);
    mt19937 rndm(1);
    uniform_real_distribution<double> uniform(0, 1);
    const int points = 1000000;
    int in_copy = 0;
    for (int i=0; i<points; ++i) {
        double px = uniform(rndm), py = uniform(rndm), pz = uniform(rndm);
        in_copy += g->isWhere(EGS_Vector(px, py*sqrt(3.), pz*2*sqrt(2./3))*a) > 0;
    }
    double fraction = double(in_copy)/points;
    cout << name << ": the copies fill " << 100*fraction << "% of the space" << endl;
    check(fabs(fraction - M_PI/(3*sqrt(2.))) < 0.002, name + " packing");
}

// Follow rays through a hexagonal lattice of spheres with the radius r, in a
// box around the origin, to the edge of the box. The length inside the copies
// must be that of the chords through close-packed spheres: it is not if howfar
// misses a copy.
static void rays(const string &name, double a, double r, double half) {
    EGS_BaseGeometry *g = geometry(name);
    vector<EGS_Vector> centers;
    int n = int(half/a) + 3;
    for (int k=-2*n; k<=2*n; ++k) {
        for (int j=-2*n; j<=2*n; ++j) {
            for (int i=-n; i<=n; ++i) {
                centers.push_back(EGS_Vector(i + 0.5*(j&1), j*sqrt(3.)/2 + (k&1)/sqrt(3.), k*sqrt(2./3))*a);
            }
        }
    }
    mt19937 rndm(1);
    uniform_real_distribution<double> uniform(-1, 1);
    const int number = 2000;
    int wrong = 0;
    for (int i=0; i<number; ++i) {
        double px = uniform(rndm), py = uniform(rndm), pz = uniform(rndm);
        double w = uniform(rndm), phi = M_PI*uniform(rndm), s = sqrt(1 - w*w);
        EGS_Vector x(px*half, py*half, pz*half), u(s*cos(phi), s*sin(phi), w);
        double edge = min(min((half - fabs(x.x)*(x.x*u.x > 0 ? 1 : -1))/fabs(u.x),
                              (half - fabs(x.y)*(x.y*u.y > 0 ? 1 : -1))/fabs(u.y)),
                          (half - fabs(x.z)*(x.z*u.z > 0 ? 1 : -1))/fabs(u.z));
        double chords = 0;
        for (const EGS_Vector &center : centers) {
            EGS_Vector d = x - center;
            double b = d*u, square = b*b - d.length2() + r*r;
            if (square > 0) {
                chords += max(0., min(edge, sqrt(square) - b) - max(0., -sqrt(square) - b));
            }
        }
        double length = 0;
        int region = g->isWhere(x);
        for (int step=0; region >= 0 && step < 1000; ++step) {
            EGS_Float t = 1e30;
            int next = g->howfar(region, x, u, t);
            length += region > 0 ? t : 0;
            x += u*t;
            region = next;
        }
        if (region >= 0 || fabs(length - chords) > 1e-6) {
            ++wrong;
        }
    }
    cout << name << ": wrong length in the copies for " << wrong << " of " << number << " rays" << endl;
    check(!wrong, name + " rays");
}

// Densities from a file are read by finishInitialization. The voxels have the
// regions first and first+1. Their density relative to the medium is not known
// here, because the densities of the media are not, but it changes from 1.
static void voxels(const string &name, int first) {
    EGS_BaseGeometry *g = geometry(name);
    g->finishInitialization();
    check(g->hasRhoScaling(), name + " has density scaling");
    check(g->getRelativeRho(first) != 1 && g->getRelativeRho(first+1) != 1, name + " density");
}

int main() {
    EGS_Input input;
    if (input.setContentFromFile("repeated.egsinp") || !EGS_BaseGeometry::createGeometry(&input)) {
        return 1;
    }
    geometry("shells")->setBooleanProperty(1, 1, 1);

    properties("radial", EGS_Vector(0, 2, 0), EGS_Vector(0, 0, 0));
    properties("radial_moved_axis", EGS_Vector(10, 2, 0), EGS_Vector(10, 0, 0));
    properties("xyz", EGS_Vector(1, 0, -1), EGS_Vector(0.5, 0.5, 0.5));
    properties("cubic", EGS_Vector(1, 0, -1), EGS_Vector(0.5, 0.5, 0.5));
    properties("hexagonal", EGS_Vector(1, 0, 0), EGS_Vector(0.5, 0, 0));

    properties("cubic_in_shell", EGS_Vector(2, 0, 0), EGS_Vector(2.5, 0.5, 0.5));
    properties("hexagonal_in_shell", EGS_Vector(2, 0, 0), EGS_Vector(1.5, 0, 0));

    // the copies of a geometry with an unused region
    EGS_BaseGeometry *shells = geometry("sleeved_shells");
    int n = shells->regions();
    check(n == 6 && !shells->isRealRegion(5), "unused region of a CD geometry");
    for (const char *name : {"xyz_cd", "radial_cd"}) {
        EGS_BaseGeometry *g = geometry(name);
        int last = g->regions() - 1;
        for (int i=0; i<last; ++i) {
            check(g->isRealRegion(i) == shells->isRealRegion(i%n), string(name) + " real regions");
        }
        check(g->isRealRegion(last), string(name) + " region around the copies");
        check(!g->isRealRegion(last+1) && !g->isRealRegion(-1), string(name) + " no other regions");
    }

    // empty base regions of a repeated CD geometry
    geometry("xyz_empty")->finishInitialization();
    check(!geometry("xyz_empty")->hasRhoScaling(), "xyz_empty has no density scaling");

    // A CD geometry asks for hownear with region -1 when the particle is on
    // its surface.
    EGS_Vector surface(3, 0.5, 0.5);
    EGS_BaseGeometry *many = geometry("radial_many");
    check(many->hownear(-1, surface) == many->hownear(many->isWhere(surface), surface), "radial hownear from outside");
    geometry("radial_in_box")->hownear(-1, surface);

    voxels("xyz_voxels", 0);
    voxels("radial_voxels", 0);
    voxels("cubic_voxels", 1);
    voxels("hexagonal_voxels", 1);

    nearest("radial", EGS_Vector(0, 0, 0), 3);
    nearest("radial_moved_axis", EGS_Vector(10, 0, 0), 3);
    nearest("radial_off_center", EGS_Vector(0, 0, 0), 3);
    nearest("radial_other_side", EGS_Vector(0, 0, 0), 3);
    nearest("radial_cd", EGS_Vector(0, 0, 0), 3);
    nearest("radial_in_box", EGS_Vector(0, 0, 0), 3);
    nearest("xyz", EGS_Vector(0, 0, 0), 1.5);
    nearest("xyz_bars", EGS_Vector(0, 0, 0), 1.5);
    nearest("xyz_cd", EGS_Vector(0, 0, 0), 1.5);
    nearest("cubic", EGS_Vector(0, 0, 0), 3);
    nearest("hexagonal", EGS_Vector(0, 0, 0), 3);
    nearest("hexagonal_off_center", EGS_Vector(0, 0, 0), 3);
    nearest("hexagonal_touching", EGS_Vector(0, 0, 0), 3);

    neighbors("hexagonal", 1);
    packing("hexagonal_touching", 1);
    rays("hexagonal", 1, 0.4, 3);

    cout << "Repeated geometry failures: " << failures << endl;
    return failures ? 1 : 0;
}
