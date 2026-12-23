/*
###############################################################################
#
#  EGSnrc egs++ test: hownear of a plane set asked from outside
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
 *  \brief Check that hownear of an egs_iplanes plane set can be called with
 *         ireg = -1, alone and inscribed in a CD geometry.
 *
 * EGS_CDGeometry::hownear(-1, x) asks the geometry inscribed in the base
 * region that holds x, again with ireg = -1. This happens in a simulation
 * when a charged particle has just left the CD geometry and still lies on
 * its surface (issue #1308). EGS_IPlanes::hownear used to end the program
 * for ireg < 0; it now answers for the sector that holds the point.
 *
 * The geometry is the one of the report in issue #1308: a rod of two
 * concentric cylinders whose outer ring is divided into 8 sectors by a plane
 * set inscribed by a CD geometry. The test checks that
 *  - the plane set gives the same hownear for ireg = -1 as for the sector
 *    that holds the point, at points in every sector;
 *  - the CD geometry gives the expected distance for ireg = -1 at a point in
 *    the ring that is nearest to a plane of the set.
 *
 * Exit status 0 if every check passes. Without the fix the program ends
 * with "EGS_IPlanes::hownear: ireg (-1) can not be negative".
 */

#include "egs_base_geometry.h"
#include "egs_input.h"
#include "egs_functions.h"
#include "egs_vector.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace std;

static const char *geometry_input =
    ":start geometry definition:\n"
    "    :start geometry:\n"
    "        name = rod_cylinders\n"
    "        library = egs_cylinders\n"
    "        type = EGS_ZCylinders\n"
    "        radii = 0.1 0.3\n"
    "        :start media input:\n"
    "            media = WATER\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = rod_planes\n"
    "        library = egs_planes\n"
    "        type = EGS_Zplanes\n"
    "        positions = -5 5\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = rod\n"
    "        library = egs_ndgeometry\n"
    "        dimensions = rod_cylinders rod_planes\n"
    "        :start media input:\n"
    "            media = WATER\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = sectors\n"
    "        library = egs_iplanes\n"
    "        axis = 0 0 0  0 0 1\n"
    "        angles = 0 45 90 135\n"
    "        :start media input:\n"
    "            media = WATER\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = core\n"
    "        library = egs_cylinders\n"
    "        type = EGS_ZCylinders\n"
    "        radii = 0.2\n"
    "        :start media input:\n"
    "            media = WATER\n"
    "        :stop media input:\n"
    "    :stop geometry:\n"
    "    :start geometry:\n"
    "        name = sectored_rod\n"
    "        library = egs_cdgeometry\n"
    "        base geometry = rod\n"
    "        new indexing style = 1\n"
    "        set geometry = 0 core\n"
    "        set geometry = 1 sectors\n"
    "    :stop geometry:\n"
    "    simulation geometry = sectored_rod\n"
    ":stop geometry definition:\n";

static bool nearlyEqual(EGS_Float a, EGS_Float b) {
    return fabs(a - b) < 1e-10;
}

int main() {
    EGS_Input input;
    string spec = geometry_input;
    input.setContentFromString(spec);
    EGS_BaseGeometry *cd = EGS_BaseGeometry::createGeometry(&input);
    EGS_BaseGeometry *planes = EGS_BaseGeometry::getGeometry("sectors");
    if (!cd || !planes) {
        printf("FAIL: could not create the geometry\n");
        return 1;
    }
    bool ok = true;

    // one point in the middle of each of the 8 sectors, and one on a plane
    int nsector = 0;
    for (int j = 0; j <= 8; j++) {
        EGS_Float phi = (j < 8 ? (j + 0.5) : 1.0) * M_PI / 4;
        EGS_Vector x(0.25 * cos(phi), 0.25 * sin(phi), 1.0);
        int ireg = planes->isWhere(x);
        EGS_Float t_in = planes->hownear(ireg, x);
        // without the fix the program ends here
        EGS_Float t_out = planes->hownear(-1, x);
        if (!nearlyEqual(t_in, t_out)) {
            printf("FAIL plane set: hownear(-1) = %g, hownear(%d) = %g at phi = %g\n",
                   t_out, ireg, t_in, phi);
            ok = false;
        }
        else {
            nsector++;
        }
    }
    printf("%s plane set: hownear(-1) equals hownear of the sector at %d of 9 points\n",
           nsector == 9 ? "PASS" : "FAIL", nsector);

    // in the ring, 0.01 cm from the plane at 0 degrees; the cylinders are
    // 0.150 and 0.0498 cm away and the ends 5 cm
    EGS_Vector x(0.25, 0.01, 0);
    EGS_Float t_cd = cd->hownear(-1, x);
    bool ok_cd = nearlyEqual(t_cd, 0.01);
    printf("%s CD geometry: hownear(-1) = %g, expected 0.01\n", ok_cd ? "PASS" : "FAIL", t_cd);

    return (ok && ok_cd) ? 0 : 1;
}
