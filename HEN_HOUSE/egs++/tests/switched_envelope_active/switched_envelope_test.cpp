/*
###############################################################################
#
#  EGSnrc egs++ test: the active geometries of a switched envelope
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
/*! \file switched_envelope_test.cpp
 *  \brief Check that EGS_ASwitchedEnvelope finds every active geometry, in
 *         whatever order the geometries were activated.
 *
 * The envelope used to look for the active geometries of a region with
 * set_intersection, which needs both of its lists sorted. They are lists of
 * pointers, and the active geometries are in the order in which they were
 * activated: when their addresses were not ascending, some of the active
 * geometries were skipped.
 *
 * The test inscribes the same sphere at several places and activates all of
 * them, once from the first to the last and once from the last to the first.
 * At most one of these orders has ascending addresses. In both, the centre of
 * every sphere must be in an inscribed geometry. With one geometry active,
 * only the centre of that sphere must be.
 *
 * It also activates two geometries by a list of their indexes and checks that
 * these two are active.
 *
 * Exit status 0 if every check passes.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"
#include "geometry/egs_autoenvelope/egs_autoenvelope.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace std;

static const int nplaces = 8;

static string geometryInput() {
    string places;
    for (int i = 0; i < nplaces; i++) {
        char place[200];
        snprintf(place, sizeof(place),
                 "                :start transformation:\n"
                 "                    translation = %d.5 0 0\n"
                 "                :stop transformation:\n", i);
        places += place;
    }
    return
        ":start geometry definition:\n"
        "    :start geometry:\n"
        "        name = phantom\n"
        "        library = egs_ndgeometry\n"
        "        type = EGS_XYZGeometry\n"
        "        x-slabs = 0 1 8\n"
        "        y-planes = -0.5 0.5\n"
        "        z-planes = -0.5 0.5\n"
        "        :start media input:\n"
        "            media = WATER\n"
        "        :stop media input:\n"
        "    :stop geometry:\n"
        "    :start geometry:\n"
        "        name = sphere\n"
        "        library = egs_spheres\n"
        "        radii = 0.2\n"
        "        :start media input:\n"
        "            media = AIR\n"
        "        :stop media input:\n"
        "    :stop geometry:\n"
        "    :start geometry:\n"
        "        name = envelope\n"
        "        library = egs_autoenvelope\n"
        "        type = EGS_ASwitchedEnvelope\n"
        "        base geometry = phantom\n"
        "        :start inscribed geometry:\n"
        "            inscribed geometry name = sphere\n"
        "            :start transformations:\n"
        + places +
        "            :stop transformations:\n"
        "            :start region discovery:\n"
        "                action = discover\n"
        "                density of random points (cm^-3) = 10000\n"
        "                :start shape:\n"
        "                    type = sphere\n"
        "                    radius = 0.21\n"
        "                :stop shape:\n"
        "            :stop region discovery:\n"
        "        :stop inscribed geometry:\n"
        "    :stop geometry:\n"
        "    simulation geometry = envelope\n"
        ":stop geometry definition:\n";
}

// number of places whose centre is in an inscribed geometry
static int found(EGS_BaseGeometry *envelope, int nbase) {
    int n = 0;
    for (int i = 0; i < nplaces; i++) {
        if (envelope->isWhere(EGS_Vector(i + 0.5, 0, 0)) >= nbase) {
            n++;
        }
    }
    return n;
}

static bool check(const char *what, int n, int expected) {
    printf("%s %s: %d of %d places found, expected %d\n",
           n == expected ? "PASS" : "FAIL", what, n, nplaces, expected);
    return n == expected;
}

int main() {
    EGS_Input input;
    string spec = geometryInput();
    input.setContentFromString(spec);
    EGS_BaseGeometry *g = EGS_BaseGeometry::createGeometry(&input);
    EGS_BaseGeometry *phantom = EGS_BaseGeometry::getGeometry("phantom");
    if (!g || !phantom || g->getType() != "EGS_ASwitchedEnvelope") {
        printf("FAIL: could not create the geometry\n");
        return 1;
    }
    // Checked by name: on macOS egs++ loads the .so of the library, and a
    // dynamic_cast to the class of the .dylib linked here gives 0.
    EGS_ASwitchedEnvelope *envelope = static_cast<EGS_ASwitchedEnvelope *>(g);
    int nbase = phantom->regions();
    bool ok = true;

    envelope->setActiveGeometries(vector<EGS_BaseGeometry *>());
    ok = check("none active", found(envelope, nbase), 0) && ok;
    for (int i = 0; i < nplaces; i++) {
        envelope->activateByIndex(i);
    }
    ok = check("all active, first to last", found(envelope, nbase), nplaces) && ok;

    envelope->setActiveGeometries(vector<EGS_BaseGeometry *>());
    for (int i = nplaces - 1; i >= 0; i--) {
        envelope->activateByIndex(i);
    }
    ok = check("all active, last to first", found(envelope, nbase), nplaces) && ok;

    int alone = 0;
    for (int i = 0; i < nplaces; i++) {
        envelope->setActiveByIndex(i);
        if (found(envelope, nbase) == 1 && envelope->isWhere(EGS_Vector(i + 0.5, 0, 0)) >= nbase) {
            alone++;
        }
    }
    ok = check("one active at a time", alone, nplaces) && ok;

    // the geometries of a list of indexes, not as many from the first one on
    vector<int> two;
    two.push_back(5);
    two.push_back(2);
    envelope->setActiveGeometries(two);
    bool listed = found(envelope, nbase) == 2;
    for (int i = 0; i < 2; i++) {
        listed = listed && envelope->isWhere(EGS_Vector(two[i] + 0.5, 0, 0)) >= nbase;
    }
    printf("%s active by a list of indexes: places 5 and 2 %s\n",
           listed ? "PASS" : "FAIL", listed ? "found" : "expected");
    ok = listed && ok;

    return ok ? 0 : 1;
}
