/*
###############################################################################
#
#  EGSnrc egs++ test: regions of an envelope with "inscribe in regions"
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

/*! \file fast_envelope_test.cpp
 *  \brief Check the region numbers of an envelope with `inscribe in regions`,
 *         with and without the new indexing style.
 *
 * With `new indexing style = 1`, the regions of the inscribed geometries are
 * numbered consecutively. The number of regions, isRealRegion(), the labels
 * and getGlobalRegionOffset() of EGS_FastEnvelope used that numbering, but
 * isWhere(), howfar(), medium() and the other functions still used the default
 * one, in which each inscribed geometry has as many region numbers as the
 * largest one.
 *
 * Three geometries with 1, 2 and 1 regions are inscribed in slabs. The third
 * one shares its lower face with the slabs. For both indexing styles, the
 * region numbers are compared with the expected ones, and the properties of a
 * region with those of the inscribed geometry.
 *
 * Exit status 0 if every check passes.
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace std;

static const char *geometry_input =
    ":start geometry definition:\n"
    "    :start geometry:\n"
    "        name = slabs\n"
    "        library = egs_planes\n"
    "        type = EGS_Zplanes\n"
    "        positions = -2 -1 0 1 2\n"
    "        :start media input:\n"
    "            media = BASE\n"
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
    "    :start geometry:\n"
    "        name = shells\n"
    "        library = egs_spheres\n"
    "        midpoint = 0 0 0.5\n"
    "        radii = 0.2 0.4\n"
    "        set label = both 0 1\n"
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
    "        name = plate\n"
    "        library = egs_planes\n"
    "        type = EGS_Zplanes\n"
    "        positions = -2 -1.9\n"
    "        :start media input:\n"
    "            media = PLATE\n"
    "            set relative density = 0 0.5\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = envelope\n"
    "        library = egs_genvelope\n"
    "        base geometry = slabs\n"
    "        inscribe in regions = small 0\n"
    "        inscribe in regions = shells 2\n"
    "        inscribe in regions = plate 0\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = compact_envelope\n"
    "        library = egs_genvelope\n"
    "        base geometry = slabs\n"
    "        new indexing style = 1\n"
    "        inscribe in regions = small 0\n"
    "        inscribe in regions = shells 2\n"
    "        inscribe in regions = plate 0\n"
    "    :stop geometry:\n"
    "    simulation geometry = compact_envelope\n"
    ":stop geometry definition:\n";

static int failures = 0;

static void check(bool ok, const string &what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what.c_str());
    fflush(stdout);  // keep the results if a later check crashes
    if (!ok) {
        ++failures;
    }
}

// The envelope `name` with `nreg` regions, in which the first regions of the
// inscribed geometries are `small`, `shells` and `plate`.
static void checkEnvelope(const string &name, int nreg, int small, int shells, int plate) {
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    check(g->regions() == nreg, name + ", number of regions");

    // a point in each region of the inscribed geometries
    struct {
        const char *part;
        int local;
        EGS_Float z;
        int region;
    } points[] = {
        {"small", 0, -1.5, small},
        {"shells", 0, 0.5, shells},
        {"shells", 1, 0.8, shells + 1},
        {"plate", 0, -1.95, plate}
    };
    for (const auto &p : points) {
        EGS_BaseGeometry *part = EGS_BaseGeometry::getGeometry(p.part);
        string where = name + ", region " + to_string(p.local) + " of " + p.part + ": ";
        EGS_Vector x(0, 0, p.z);
        check(g->isWhere(x) == p.region, where + "isWhere");
        check(g->getGlobalRegionOffset(p.part) == p.region - p.local, where + "first region by name");
        check(g->isRealRegion(p.region), where + "is a real region");
        check(g->medium(p.region) == part->medium(p.local), where + "medium");
        check(g->getRelativeRho(p.region) == part->getRelativeRho(p.local), where + "relative density");
        check(g->getBScaling(p.region) == part->getBScaling(p.local), where + "B scaling");
        check(g->hasBooleanProperty(p.region, 1) == part->hasBooleanProperty(p.local, 1), where + "boolean property");
        check(g->hownear(p.region, x) == part->hownear(p.local, x), where + "hownear");
    }
    vector<int> labeled;
    g->getLabelRegions("both", labeled);
    check(labeled == vector<int>({shells, shells + 1}), name + ", regions of a label");

    // a line through all regions, that enters the plate from outside
    const vector<int> expected = {plate, 0, small, 0, 1, 2, shells + 1, shells, shells + 1, 2, 3, -1};
    const EGS_Vector start(0, 0, -4), u(0, 0, 1);
    vector<int> steps;
    bool media = true;
    int region = -1;
    EGS_Vector x = start;
    while (steps.size() < 2*expected.size()) {
        EGS_Float t = veryFar;
        int medium = -1;
        int next = g->howfar(region, x, u, t, &medium);
        if (next == region) {
            break;
        }
        x += u*t;
        region = next;
        steps.push_back(region);
        if (region < 0 || region >= g->regions()) {
            break;
        }
        media = media && medium == g->medium(region);
    }
    check(steps == expected, name + ", howfar");
    check(media, name + ", media from howfar");

    vector<EGS_GeometryIntersections> sections(2*expected.size());
    int n = g->computeIntersections(-1, sections.size(), start, u, &sections[0]);
    bool same = n == (int)expected.size();  // the first section is outside, the last region is not a section
    for (int i=1; same && i<n; ++i) {
        same = sections[i].ireg == expected[i-1] && sections[i].imed == g->medium(expected[i-1]) &&
               sections[i].rhof == g->getRelativeRho(expected[i-1]);
    }
    check(same, name + ", computeIntersections");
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

    // The slabs have 4 regions. By default, each inscribed geometry has the
    // region numbers of the largest one, which has 2 regions.
    checkEnvelope("envelope", 10, 4, 6, 8);
    checkEnvelope("compact_envelope", 8, 4, 5, 7);

    return failures ? 1 : 0;
}
