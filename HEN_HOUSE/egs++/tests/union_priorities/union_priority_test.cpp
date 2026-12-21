/*
###############################################################################
#
#  EGSnrc egs++ test: union geometry priorities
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

/*! \file union_priority_test.cpp
 *  \brief Check that the geometry with the highest priority wins in a union.
 *
 * Three concentric spheres A, B and C (radii 1, 2 and 3 cm, one medium each)
 * are united with different priorities. Where they overlap, the medium must
 * be that of the sphere with the highest priority, or of the first sphere in
 * the list when no priorities are given.
 *
 * The union constructor sorts the geometries by priority. It used to apply
 * the inverse of that permutation, which is the same permutation for two
 * geometries but not for every order of three: with priorities 1 3 2, C took
 * precedence instead of B.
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

static string sphere(const string &name, const string &radius, const string &medium) {
    return "    :start geometry:\n"
           "        name = " + name + "\n"
           "        library = egs_spheres\n"
           "        radii = " + radius + "\n"
           "        :start media input:\n"
           "            media = " + medium + "\n"
           "        :stop media input:\n"
           "    :stop geometry:\n";
}

static string unionGeometry(const string &name, const string &members, const string &priorities) {
    return "    :start geometry:\n"
           "        name = " + name + "\n"
           "        library = egs_gunion\n"
           "        geometries = " + members + "\n" +
           (priorities.empty() ? "" : "        priorities = " + priorities + "\n") +
           "    :stop geometry:\n";
}

static int failures = 0;

// Check the medium at distance r from the centre in union `name`.
static void check(const string &name, EGS_Float r, const char *expected) {
    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(name);
    int ireg = g ? g->isWhere(EGS_Vector(0, 0, r)) : -1;
    int med = ireg >= 0 ? g->medium(ireg) : -1;
    string got = med >= 0 ? EGS_BaseGeometry::getMediumName(med) : "(none)";
    bool ok = got == expected;
    printf("%s %s at r = %g: medium %s, expected %s\n", ok ? "PASS" : "FAIL", name.c_str(), r,
           got.c_str(), expected);
    if (!ok) {
        ++failures;
    }
}

int main() {
    string spec = ":start geometry definition:\n" +
                  sphere("a", "1", "A") + sphere("b", "2", "B") + sphere("c", "3", "C") +
                  unionGeometry("listed", "a b c", "") +
                  unionGeometry("two", "a b", "1 2") +
                  unionGeometry("p132", "a b c", "1 3 2") +
                  unionGeometry("p213", "a b c", "2 1 3") +
                  unionGeometry("p321", "a b c", "3 2 1") +
                  "    simulation geometry = listed\n"
                  ":stop geometry definition:\n";
    EGS_Input input;
    input.setContentFromString(spec);
    if (!EGS_BaseGeometry::createGeometry(&input)) {
        printf("FAIL: could not create the geometries\n");
        return 1;
    }

    // no priorities: the first geometry in the list wins
    check("listed", 0, "A");
    check("listed", 1.5, "B");
    // two geometries, reversed
    check("two", 0, "B");
    // three geometries in every order where the old code failed or not
    check("p132", 0, "B");
    check("p132", 1.5, "B");
    check("p132", 2.5, "C");
    check("p213", 0, "C");
    check("p213", 1.5, "C");
    check("p321", 0, "A");
    check("p321", 1.5, "B");

    return failures ? 1 : 0;
}
