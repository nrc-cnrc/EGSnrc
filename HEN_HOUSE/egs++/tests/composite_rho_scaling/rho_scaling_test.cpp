/*
###############################################################################
#
#  EGSnrc egs++ test: the density scaling of composite geometries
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

/*! \file rho_scaling_test.cpp
 *  \brief Check when composite geometries ask their members for density scaling.
 *
 * The transport calls hasRhoScaling() at every step. A geometry made of other
 * geometries used to ask them each time if there was no density scaling, so a
 * step took longer with every member. After finishInitialization() it must
 * give the answer without asking them.
 *
 * Densities from an egsphant file are only read by finishInitialization(). A
 * geometry that was asked before that, as a composite geometry around it does
 * when it is created, must still find them.
 *
 * Both are checked for every geometry that asks its members.
 *
 * Exit status 0 if every check passes.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace std;

static bool ok = true;

static void check(bool passed, const string &what) {
    printf("%s %s\n", passed ? "PASS" : "FAIL", what.c_str());
    ok = ok && passed;
}

// A sphere around the origin that counts how often it is asked for density
// scaling. Nothing is transported in this test, so howfar finds no boundary.
class CountingSphere : public EGS_BaseGeometry {
public:
    int asked;
    CountingSphere(const string &name) : EGS_BaseGeometry(name), asked(0), type("CountingSphere") {
        nreg = 1;
    }
    bool hasRhoScaling() {
        ++asked;
        return false;
    }
    bool isInside(const EGS_Vector &x) {
        return x.length2() < 0.04;
    }
    int isWhere(const EGS_Vector &x) {
        return isInside(x) ? 0 : -1;
    }
    int inside(const EGS_Vector &x) {
        return isWhere(x);
    }
    int howfar(int ireg, const EGS_Vector &, const EGS_Vector &, EGS_Float &, int * = 0, EGS_Vector * = 0) {
        return ireg;
    }
    EGS_Float hownear(int, const EGS_Vector &x) {
        return fabs(0.2 - x.length());
    }
    const string &getType() const {
        return type;
    }
private:
    string type;
};

// A composite geometry. MEMBER in its input stands for the name of a member,
// and WATER for a box of water.
struct Composite {
    string name;
    string input;
};

static const string shift = ":start transformation:\n translation = 0.5 0.5 0.5\n:stop transformation:\n";

static string autoEnvelope(const string &type) {
    return " library = egs_autoenvelope\n type = " + type + "\n base geometry = WATER\n"
           ":start inscribed geometry:\n inscribed geometry name = MEMBER\n"
           ":start transformations:\n" + shift + ":stop transformations:\n"
           ":start region discovery:\n action = discover\n density of random points (cm^-3) = 100\n"
           ":start shape:\n type = sphere\n radius = 2.5\n:stop shape:\n:stop region discovery:\n"
           ":stop inscribed geometry:\n";
}

static vector<Composite> composites() {
    const string lattice = " base geometry = WATER\n subgeometry = MEMBER\n subgeometry index = 0\n spacing = 5\n";
    return {
        {"transformed", " library = egs_gtransformed\n my geometry = MEMBER\n" + shift},
        {"union", " library = egs_gunion\n geometries = WATER MEMBER\n"},
        {"stack", " library = egs_gstack\n geometries = WATER MEMBER\n"},
        {"nd", " library = egs_ndgeometry\n dimensions = WATER MEMBER\n"},
        {"lattice", " library = egs_lattice\n" + lattice},
        {"envelope", " library = egs_genvelope\n base geometry = WATER\n inscribed geometries = MEMBER\n"},
        {"envelope_base", " library = egs_genvelope\n base geometry = MEMBER\n inscribed geometries = WATER\n"},
        {"fast_envelope", " library = egs_genvelope\n base geometry = WATER\n inscribe in regions = MEMBER 0\n"},
        {"smart_envelope", " library = egs_smart_envelope\n base geometry = WATER\n inscribe geometry = MEMBER 0\n"},
        {"cd", " library = egs_cdgeometry\n base geometry = WATER\n set geometry = 0 MEMBER\n"},
        {"dynamic", " library = egs_dynamic_geometry\n my geometry = MEMBER\n:start motion:\n"
         " control point = 0 0 0 0 0 0 0\n control point = 1 1 0 0 0 0 0\n:stop motion:\n"},
        {"auto_envelope", autoEnvelope("EGS_AEnvelope")},
        {"switched_envelope", autoEnvelope("EGS_ASwitchedEnvelope")},
    };
}

static string replaced(string s, const string &from, const string &to) {
    for (size_t i = s.find(from); i != string::npos; i = s.find(from, i + to.size())) {
        s.replace(i, from.size(), to);
    }
    return s;
}

static string withMember(const Composite &c, const string &name, const string &member) {
    return ":start geometry:\n name = " + name + "\n" +
           replaced(replaced(c.input, "MEMBER", member), "WATER", "water") + ":stop geometry:\n";
}

// two voxels, x = 0 to 1, y and z = 0 to 1
static string voxels(const string &name) {
    return
        ":start geometry:\n name = " + name + "\n library = egs_ndgeometry\n type = EGS_XYZGeometry\n"
        " egsphant file = two_voxels.egsphant\n:stop geometry:\n";
}

static EGS_BaseGeometry *geometry(const string &name) {
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    if (!g) {
        egsFatal("Missing geometry %s\n", name.c_str());
    }
    return g;
}

static int timesAsked(EGS_BaseGeometry *g, CountingSphere *counter) {
    counter->asked = 0;
    for (int i = 0; i < 1000; i++) {
        g->hasRhoScaling();
    }
    return counter->asked;
}

int main() {
    const vector<Composite> all = composites();
    CountingSphere *counter = new CountingSphere("counter");

    // Each composite once with the counter, and once with voxels of its own:
    // the first one that is initialized reads the densities.
    string spec = ":start geometry definition:\n"
                  ":start geometry:\n name = water\n library = egs_ndgeometry\n type = EGS_XYZGeometry\n"
                  " x-planes = -3 3\n y-planes = -3 3\n z-planes = -3 3\n"
                  ":start media input:\n media = WATER\n:stop media input:\n:stop geometry:\n";
    for (const Composite &c : all) {
        spec += withMember(c, c.name + "_counter", "counter")
                + voxels("voxels_" + c.name)
                + withMember(c, c.name + "_voxels", "voxels_" + c.name);
    }
    spec += " simulation geometry = water\n:stop geometry definition:\n";
    EGS_Input input;
    input.setContentFromString(spec);
    if (!EGS_BaseGeometry::createGeometry(&input)) {
        printf("FAIL: could not create the geometries\n");
        return 1;
    }

    for (const Composite &c : all) {
        EGS_BaseGeometry *g = geometry(c.name + "_counter");
        check(timesAsked(g, counter) >= 1000, c.name + ": asks its member before the initialization");
        g->finishInitialization();
        check(!g->hasRhoScaling(), c.name + ": no density scaling");
        int asked = timesAsked(g, counter);
        check(asked == 0, c.name + ": 1000 calls ask the member " + to_string(asked) + " times, expected 0");

        g = geometry(c.name + "_voxels");
        check(!g->hasRhoScaling(), c.name + ": no density scaling before the file is read");
        g->finishInitialization();
        check(g->hasRhoScaling(), c.name + ": density scaling after the file is read");
        if (c.name == "nd") {
            continue; // has media and densities of its own, not those of its members
        }
        int scaled = 0;
        for (int i = 0; i < g->regions(); i++) {
            scaled += g->getRelativeRho(i) != 1;
        }
        check(scaled >= 2, c.name + ": " + to_string(scaled) + " regions have another density, expected 2 or more");
    }

    return ok ? 0 : 1;
}
