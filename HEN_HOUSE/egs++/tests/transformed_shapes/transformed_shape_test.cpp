/*
###############################################################################
#
#  EGSnrc egs++ test: transformations of shapes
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

/*! \file transformed_shape_test.cpp
 *  \brief Check that shapes apply the transformation in their definition.
 *
 * Each shape is defined with and without a transformation. With the same random
 * numbers, the points of the first must be the transformed points of the second.
 * If the shape can be the target of a collimated source, the directions must be
 * those of the second shape from the source position moved the opposite way.
 *
 * Shapes that take points from another shape are also checked with the
 * transformation in the definition of this other shape.
 *
 * Not included are spherical shells, dynamic shapes and voxelized shapes.
 *
 * Usage: transformed_shape_test
 * Exit status 0 if all cases pass.
 */

#include "egs_input.h"
#include "egs_rndm.h"
#include "egs_shapes.h"
#include "egs_transformations.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace std;

static const string shift = "translation = 1 -2 3\n";
static const string turn = "rotation = 0.3 -0.5 1.1\n";

static string block(const string &name, const string &content) {
    return ":start " + name + ":\n" + content + "\n:stop " + name + ":\n";
}

static EGS_BaseShape *create(string content) {
    content = block("shape", content);
    EGS_Input input;
    input.setContentFromString(content);
    EGS_Input *i = input.takeInputItem("shape");
    EGS_BaseShape *shape = EGS_BaseShape::createShape(i);
    delete i;
    return shape;
}

static EGS_AffineTransform *transformation(string content) {
    content = block("transformation", content);
    EGS_Input input;
    input.setContentFromString(content);
    return EGS_AffineTransform::getTransformation(&input);
}

static bool differ(const EGS_Vector &a, const EGS_Vector &b) {
    return (a - b).length() > 1000*epsilon;
}

int main() {

    struct Case {
        string name, input;
    };
    const string circle = "library = egs_circle\nradius = 0.5\nmidpoint = 1 0\n";
    const string extended = "library = egs_extended_shape\nextension = 1 2\n";
    const string gaussian = "library = egs_gaussian_shape\nsigma = 0.1 0.2 0.3\n";
    vector<Case> cases = {
        {"point", "type = point\nposition = 1 2 3\n"},
        {"box", "type = box\nbox size = 1 2 3\n"},
        {"sphere", "type = sphere\nradius = 2\nmidpoint = 1 0 0\n"},
        {"cylinder", "type = cylinder\nradius = 1\nheight = 3\n"},
        {"egs_point_shape", "library = egs_point_shape\nposition = 1 2 3\n"},
        {"egs_box_shape", "library = egs_box_shape\nbox size = 1 2 3\n"},
        {"egs_sphere_shape", "library = egs_sphere_shape\nradius = 2\nmidpoint = 1 0 0\n"},
        {"egs_cylinder_shape", "library = egs_cylinder_shape\nradius = 1\nheight = 3\n"},
        {"egs_circle", circle},
        {"egs_circle_perpendicular", "library = egs_circle_perpendicular\nradius = 0.5\n"},
        {"egs_ellipse", "library = egs_ellipse\nhalfaxis = 1 2\n"},
        {"egs_rectangle", "library = egs_rectangle\nrectangle = -1 -2 3 4\n"},
        {"egs_rectangle, with an inner rectangle", "library = egs_rectangle\nrectangle = -1 -2 3 4\ninner rectangle = 0 0 1 1\n"},
        {"egs_line_shape", "library = egs_line_shape\npoints = 0 0 1 0 1 2\n"},
        {"egs_polygon_shape", "library = egs_polygon_shape\npoints = 0 0 1 0 1 1 0 2\n"},
        {
            "egs_conical_shell", "library = egs_conical_shell\nmidpoint = 1 0 0\n"
            ":start layer:\nthickness = 1\ntop radii = 0.5 1\nbottom radii = 0.5 2\n:stop layer:\n"
        },
        {
            "egs_shape_collection", "library = egs_shape_collection\n" + block("shape", circle) +
            block("shape", "type = sphere\nradius = 1\n") + "probabilities = 1 2\n"
        },
        {"egs_extended_shape", extended + block("shape", circle)},
        {"egs_gaussian_shape", gaussian + block("shape", circle)}
    };

    int nfail = 0, ncase = 0;
    auto report = [&](const string &name, const string &result) {
        ncase++;
        nfail += !result.empty();
        printf("%-48s %s%s\n", name.c_str(), result.empty() ? "ok" : "FAILED:", result.c_str());
    };

    EGS_AffineTransform *t = transformation(shift + turn);
    EGS_RandomGenerator *rndm = EGS_RandomGenerator::defaultRNG(1);
    const int n = 1000;
    for (const Case &c : cases) {
        EGS_BaseShape *plain = create(c.input);
        EGS_BaseShape *moved = create(c.input + block("transformation", shift + turn));
        if (!plain || !moved) {
            report(c.name, " no shape");
            continue;
        }
        int npoint = 0, ndirection = 0;
        const EGS_Vector source(3, 4, 7);
        for (int i = 0; i < n; i++) {
            // the same random numbers for both shapes
            EGS_RandomGenerator *same = rndm->getCopy();
            EGS_Vector x = (*t)*plain->getRandomPoint(rndm);
            npoint += differ(x, moved->getRandomPoint(same));
            delete same;
            if (plain->supportsDirectionMethod()) {
                EGS_Vector u, um;
                EGS_Float wt, wtm;
                same = rndm->getCopy();
                plain->getPointSourceDirection(source, rndm, u, wt);
                moved->getPointSourceDirection((*t)*source, same, um, wtm);
                delete same;
                t->rotate(u);
                ndirection += differ(u, um) || fabs(wt - wtm) > 1000*epsilon;
            }
        }
        report(c.name, string(npoint ? " points" : "") + (ndirection ? " directions" : ""));
        EGS_Object::deleteObject(plain);
        EGS_Object::deleteObject(moved);
    }

    // The transformation of the circle that is extended along z or smeared. The
    // points of the circle have z = 0, which gives the distance along z.
    EGS_BaseShape *plain = create(extended + block("shape", circle));
    EGS_BaseShape *moved = create(extended + block("shape", circle + block("transformation", shift + turn)));
    int nwrong = 0;
    for (int i = 0; i < n; i++) {
        EGS_RandomGenerator *same = rndm->getCopy();
        EGS_Vector x = plain->getRandomPoint(rndm);
        EGS_Vector expected = (*t)*EGS_Vector(x.x, x.y, 0) + EGS_Vector(0, 0, x.z);
        nwrong += differ(expected, moved->getRandomPoint(same));
        delete same;
    }
    report("egs_extended_shape, transformed circle", nwrong ? " points" : "");
    EGS_Object::deleteObject(plain);
    EGS_Object::deleteObject(moved);

    // only a translation, which gives the same result before and after smearing
    EGS_AffineTransform *ts = transformation(shift);
    plain = create(gaussian + block("shape", circle));
    moved = create(gaussian + block("shape", circle + block("transformation", shift)));
    nwrong = 0;
    for (int i = 0; i < n; i++) {
        EGS_RandomGenerator *same = rndm->getCopy();
        EGS_Vector x = (*ts)*plain->getRandomPoint(rndm);
        nwrong += differ(x, moved->getRandomPoint(same));
        delete same;
    }
    report("egs_gaussian_shape, transformed circle", nwrong ? " points" : "");
    EGS_Object::deleteObject(plain);
    EGS_Object::deleteObject(moved);

    printf("%d of %d cases passed\n", ncase - nfail, ncase);
    delete t;
    delete ts;
    delete rndm;
    return nfail ? 1 : 0;
}
