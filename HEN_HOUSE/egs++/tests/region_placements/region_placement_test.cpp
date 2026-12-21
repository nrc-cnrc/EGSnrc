/*
###############################################################################
#
#  Test of child region placements and compact indexing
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
#include <iostream>
#include <utility>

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

static void placements(const string &name, const vector<pair<string, int> > &expected) {
    EGS_BaseGeometry *g = geometry(name);
    const auto children = g->getRegionPlacements();
    check(children.size() == expected.size(), name + " placement count");
    for (size_t i=0; i<children.size() && i<expected.size(); ++i) {
        const auto &child = children[i];
        check(child.geometry == geometry(expected[i].first) && child.offset == expected[i].second,
              name + " placement of " + expected[i].first);
        check(child.offset >= 0 && child.offset + child.geometry->regions() <= g->regions(),
              name + " bounds");
    }
}

// Query the parent at one point inside each shell. The marked properties
// differ between shells and from the preceding single-region geometry.
static void properties(const string &name, int first) {
    EGS_BaseGeometry *g = geometry(name);
    for (int i=0; i<2; ++i) {
        int region = g->isWhere(EGS_Vector(0, 0, i ? 0.8 : 0.5));
        check(region == first + i, name + " isWhere");
        if (region < 0 || region >= g->regions()) {
            continue;
        }
        check(g->medium(region) == geometry("shells")->medium(i), name + " medium");
        check(g->getRelativeRho(region) == (i ? 1.5 : 1.25), name + " density");
        check(g->getBScaling(region) == (i ? 2.5 : 1.75), name + " field scaling");
        check(g->hasBooleanProperty(region, 1) == (i == 1), name + " flag");
    }
    check(g->getRelativeRho(g->regions()) == 1, name + " past last region");
    check(g->getBScaling(-1) == 1, name + " negative index");
}

int main() {
    EGS_Input input;
    if (input.setContentFromFile("placements.egsinp") || !EGS_BaseGeometry::createGeometry(&input)) {
        return 1;
    }

    geometry("shells")->setBooleanProperty(1, 1, 1);
    placements("shells", {});
    placements("cd", {{"small", 0}, {"shells", 4}, {"small", 6}});
    placements("compact_cd", {{"small", 0}, {"shells", 2}, {"small", 4}});
    placements("envelope", {{"ball", 0}, {"small", 1}, {"shells", 3}});
    placements("compact_envelope", {{"ball", 0}, {"small", 1}, {"shells", 2}});
    placements("nested", {{"ball", 0}, {"compact_cd", 1}});
    placements("copy", {{"shells", 0}});
    placements("stack", {{"small", 0}, {"shells", 2}});
    placements("copies", {{"ball", 0}, {"shells", 1}, {"shells", 3}});
    check(geometry("copies")->isWhere(EGS_Vector(-1, 0, 0.5)) == 1, "first copy");
    check(geometry("copies")->isWhere(EGS_Vector(1, 0, 0.5)) == 3, "second copy");
    placements("smart", {{"slabs", 0}, {"shells", 4}, {"small", 6}});
    placements("priority", {{"shells", 0}, {"small", 2}, {"ball", 4}});
    check(geometry("priority")->isWhere(EGS_Vector(0, 0, 0.5)) == 0, "highest priority wins");

    properties("cd", 4);
    properties("compact_cd", 2);
    properties("envelope", 3);
    properties("compact_envelope", 2);
    properties("nested", 3);
    properties("smart", 4);
    EGS_BaseGeometry *cd = geometry("compact_cd");
    check(cd->getRelativeRho(1) == 0.75 && cd->getBScaling(1) == 0.5, "unassigned base region");
    check(cd->getGlobalRegionOffset("absent") == -1, "search past empty slot");

    cout << "Region placement failures: " << failures << endl;
    return failures ? 1 : 0;
}
