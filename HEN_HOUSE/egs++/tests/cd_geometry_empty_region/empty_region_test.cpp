/*
###############################################################################
#
#  EGSnrc egs++ test: CD geometry with a base region that has no inscribed
#  geometry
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

/*! \file empty_region_test.cpp
 *  \brief Check that a CD geometry with an empty base region can be inscribed
 *         in an envelope and initialized.
 *
 * A CD geometry does not need an inscribed geometry in every base region.
 * EGS_CDGeometry::hasRhoScaling() and finishInitialization() used to call
 * every inscribed geometry without checking that there is one, so such a CD
 * geometry crashed as soon as it was inscribed in an envelope (which asks its
 * inscribed geometries whether they have density scaling) or initialized by an
 * application.
 *
 * Two cases: no density scaling anywhere, and density scaling in the geometry
 * inscribed in the first base region. In each, the CD geometry (two concentric
 * shells, a sphere inscribed in the inner one, nothing in the outer one) is
 * inscribed in an envelope; the test asks both for density scaling, finishes
 * their initialization, and checks the medium at a point in the inscribed
 * sphere, in the empty base region and in the envelope.
 *
 * Exit status 0 if every check passes.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"

#include <cstdio>
#include <string>

using namespace std;

static string geometryInput(const string &tag, bool rho_scaling) {
    return ":start geometry definition:\n"
           "    :start geometry:\n"
           "        name = phantom_" + tag + "\n"
           "        library = egs_spheres\n"
           "        radii = 5\n"
           "        :start media input:\n"
           "            media = WATER\n"
           "        :stop media input:\n"
           "    :stop geometry:\n"
           "    :start geometry:\n"
           "        name = base_" + tag + "\n"
           "        library = egs_spheres\n"
           "        radii = 0.5 1.0\n"
           "        :start media input:\n"
           "            media = SHELL\n"
           "        :stop media input:\n"
           "    :stop geometry:\n"
           "    :start geometry:\n"
           "        name = core_" + tag + "\n"
           "        library = egs_spheres\n"
           "        radii = 0.4\n"
           "        :start media input:\n"
           "            media = CORE\n" +
           (rho_scaling ? "            set relative density = 0 0 1.5\n" : "") +
           "        :stop media input:\n"
           "    :stop geometry:\n"
           "    :start geometry:\n"
           "        name = cd_" + tag + "\n"
           "        library = egs_cdgeometry\n"
           "        base geometry = base_" + tag + "\n"
           "        set geometry = 0 core_" + tag + "\n"
           "    :stop geometry:\n"
           "    :start geometry:\n"
           "        name = final_" + tag + "\n"
           "        library = egs_genvelope\n"
           "        base geometry = phantom_" + tag + "\n"
           "        inscribed geometries = cd_" + tag + "\n"
           "    :stop geometry:\n"
           "    simulation geometry = final_" + tag + "\n"
           ":stop geometry definition:\n";
}

static bool mediumIs(EGS_BaseGeometry *g, const EGS_Vector &x, const char *name) {
    int ireg = g->isWhere(x);
    if (ireg < 0) {
        return false;
    }
    int med = g->medium(ireg);
    return med >= 0 && string(EGS_BaseGeometry::getMediumName(med)) == name;
}

static bool runCase(const string &tag, bool rho_scaling) {
    EGS_Input input;
    string spec = geometryInput(tag, rho_scaling);
    input.setContentFromString(spec);
    // without the checks in EGS_CDGeometry the program crashes here
    EGS_BaseGeometry *g = EGS_BaseGeometry::createGeometry(&input);
    if (!g) {
        printf("FAIL %s: could not create the geometry\n", tag.c_str());
        return false;
    }
    EGS_BaseGeometry *cd = EGS_BaseGeometry::getGeometry("cd_" + tag);
    if (!cd) {
        printf("FAIL %s: no CD geometry\n", tag.c_str());
        return false;
    }

    bool ok_rho = cd->hasRhoScaling() == rho_scaling && g->hasRhoScaling() == rho_scaling;
    cd->finishInitialization();
    g->finishInitialization();
    bool ok_med = mediumIs(g, EGS_Vector(0, 0, 0.2), "CORE") &&
                  mediumIs(g, EGS_Vector(0, 0, 0.7), "SHELL") &&
                  mediumIs(g, EGS_Vector(0, 0, 2.0), "WATER");
    // the part of the first base region outside the inscribed sphere is not
    // part of the CD geometry: the envelope medium shows through
    bool ok_gap = mediumIs(g, EGS_Vector(0, 0, 0.45), "WATER");

    bool ok = ok_rho && ok_med && ok_gap;
    printf("%s %s: density scaling reported %s; media %s; gap %s\n", ok ? "PASS" : "FAIL", tag.c_str(),
           ok_rho ? "correctly" : "wrongly", ok_med ? "correct" : "wrong", ok_gap ? "correct" : "wrong");
    return ok;
}

int main() {
    bool ok = runCase("plain", false);
    ok = runCase("scaled", true) && ok;
    return ok ? 0 : 1;
}
