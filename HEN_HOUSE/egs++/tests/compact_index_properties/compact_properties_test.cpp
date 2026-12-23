/*
###############################################################################
#
#  EGSnrc egs++ test: material properties with compact region indexing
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

/*! \file compact_properties_test.cpp
 *  \brief Check density, field scaling and boolean properties of CD and
 *         envelope geometries, with and without the new indexing style.
 *
 * With `new indexing style = 1`, a CD geometry or an envelope numbers the
 * regions of its children consecutively. medium(), isWhere() and transport
 * used that numbering, but getRelativeRho(), getBScaling() and
 * hasBooleanProperty() still divided the region number by the largest
 * number of regions of a child, as for the old style. They then answered for
 * the wrong child, or for the base geometry.
 *
 * A geometry of two concentric spheres with marked properties is placed in a
 * CD geometry and in an envelope, each with both indexing styles. At a point
 * in each sphere the parent must give the medium, density, field scaling and
 * boolean property of that sphere.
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

static const char *geometry_input =
    ":start geometry definition:\n"
    // four slabs, the second with its own density and field scaling
    "    :start geometry:\n"
    "        name = slabs\n"
    "        library = egs_planes\n"
    "        type = EGS_Zplanes\n"
    "        positions = -2 -1 0 1 2\n"
    "        :start media input:\n"
    "            media = BASE\n"
    "            set relative density = 1 0.75\n"
    "            set B scaling = 1 0.5\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = small\n"
    "        library = egs_spheres\n"
    "        midpoint = 0 0 -1.5\n"
    "        radii = 0.25\n"
    "        :start media input:\n"
    "            media = SMALL\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    // the geometry whose properties are checked
    "    :start geometry:\n"
    "        name = shells\n"
    "        library = egs_spheres\n"
    "        midpoint = 0 0 0.5\n"
    "        radii = 0.2 0.4\n"
    "        :start media input:\n"
    "            media = INNER OUTER\n"
    "            set medium = 1 1\n"
    "            set relative density = 0 1.25\n"
    "            set relative density = 1 1.5\n"
    "            set B scaling = 0 1.75\n"
    "            set B scaling = 1 2.5\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = ball\n"
    "        library = egs_spheres\n"
    "        radii = 3\n"
    "        :start media input:\n"
    "            media = BASE\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    // base regions 0 and 2 get a geometry, 1 and 3 stay empty
    "    :start geometry:\n"
    "        name = cd\n"
    "        library = egs_cdgeometry\n"
    "        base geometry = slabs\n"
    "        set geometry = 0 small\n"
    "        set geometry = 2 shells\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = compact_cd\n"
    "        library = egs_cdgeometry\n"
    "        base geometry = slabs\n"
    "        new indexing style = 1\n"
    "        set geometry = 0 small\n"
    "        set geometry = 2 shells\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = envelope\n"
    "        library = egs_genvelope\n"
    "        base geometry = ball\n"
    "        inscribed geometries = small shells\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = compact_envelope\n"
    "        library = egs_genvelope\n"
    "        base geometry = ball\n"
    "        new indexing style = 1\n"
    "        inscribed geometries = small shells\n"
    "    :stop geometry:\n"
    "    simulation geometry = compact_cd\n"
    ":stop geometry definition:\n";

static int failures = 0;

static void check(bool ok, const string &what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) {
        ++failures;
    }
}

// At a point in each sphere of `shells`, the parent must report the
// properties of that sphere.
static void checkShells(const string &name) {
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    EGS_BaseGeometry *shells = EGS_BaseGeometry::getGeometry("shells");
    const EGS_Float rho[2] = {1.25, 1.5}, bscaling[2] = {1.75, 2.5};
    for (int i=0; i<2; ++i) {
        string where = name + (i ? ", outer sphere: " : ", inner sphere: ");
        int ireg = g->isWhere(EGS_Vector(0, 0, i ? 0.8 : 0.5));
        if (ireg < 0) {
            check(false, where + "point is outside");
            continue;
        }
        check(g->medium(ireg) == shells->medium(i), where + "medium");
        check(g->getRelativeRho(ireg) == rho[i], where + "relative density");
        check(g->getBScaling(ireg) == bscaling[i], where + "B scaling");
        check(g->hasBooleanProperty(ireg, 1) == (i == 1), where + "boolean property");
    }
}

int main() {
    EGS_Input input;
    string spec = geometry_input;
    input.setContentFromString(spec);
    if (!EGS_BaseGeometry::createGeometry(&input)) {
        printf("FAIL: could not create the geometry\n");
        return 1;
    }
    // mark the outer sphere only
    EGS_BaseGeometry::getGeometry("shells")->setBooleanProperty(1, 1, 1);

    checkShells("cd");
    checkShells("compact_cd");
    checkShells("envelope");
    checkShells("compact_envelope");

    // the empty base region 1 keeps the properties of the base geometry
    EGS_BaseGeometry *cd = EGS_BaseGeometry::getGeometry("compact_cd");
    int ireg = cd->isWhere(EGS_Vector(0, 0, -0.5));
    check(ireg >= 0 && cd->getRelativeRho(ireg) == 0.75 && cd->getBScaling(ireg) == 0.5,
          "compact_cd, empty base region: relative density and B scaling of the base");

    return failures ? 1 : 0;
}
